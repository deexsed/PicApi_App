#include "ImageManager.h"
#include "CacheManager.h"
#include "LockManager.h"
#include "ResourceManager.h"
#include "FavoriteManager.h"
#include "HistoryManager.h"
#include "ImageDownloader.h"
#include "ImageCollection.h"
#include "ImageCleanupStrategy.h"
#include "ImageVisibilityTracker.h"
#include "ImageMetadataPersistence.h"
#include "ImageQueueManager.h"
#include "../providers/ImageProvider.h"
#include "../core/Logger.h"
#include "../core/Profiler.h"
#include <QStandardPaths>
#include <QTimer>
#include <QDir>
#include <QFile>
#include <QCryptographicHash>
#include <QMutexLocker>
#include <QImageReader>
#include <QImageWriter>
#include <QBuffer>
#include <QSize>
#include <QSettings>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <algorithm>

ImageManager::ImageManager(QObject *parent)
    : IImageManager(parent)
    , m_collection(new ImageCollection(this))
    , m_cleanupStrategy(new ImageCleanupStrategy(this))
    , m_visibilityTracker(new ImageVisibilityTracker(this))
    , m_metadataPersistence(new ImageMetadataPersistence(this))
    , m_queueManager(new ImageQueueManager(this))
    , m_cleanupTimer(new QTimer(this))
{
    // Подключить сигналы компонентов
    connect(m_collection, &ImageCollection::countChanged, this, &ImageManager::totalCountChanged);
    connect(m_visibilityTracker, &ImageVisibilityTracker::imageShouldUnload, 
            this, [this](const QString &imageId) {
        // Обработка выгрузки изображения из ОЗУ (не из временного кэша БД)
        if (m_cacheManager) {
            m_cacheManager->removeFromMemoryCache(imageId);
        }
        if (m_imageProvider) {
            m_imageProvider->removeFromCache(imageId);
        }
    });
    
    // Настроить таймер для периодической очистки старых изображений
    m_cleanupTimer->setInterval(Constants::IMAGE_CLEANUP_INTERVAL_MS);
    m_cleanupTimer->setSingleShot(false);
    connect(m_cleanupTimer, &QTimer::timeout, this, [this]() {
        cleanupOldImages();
        performCleanupIfNeeded();
    });
    m_cleanupTimer->start();
    
    // loadCachedImages() будет вызван после установки CacheManager через setCacheManager
}

void ImageManager::addImage(const ImageInfo &info)
{
    if (!m_collection) {
        return;
    }
    
    // Добавить в коллекцию (проверка дубликатов внутри)
    ImageInfo infoWithHash = info;
    if (!m_collection->addImage(infoWithHash)) {
        return;  // Дубликат
    }
    
    // Ограничить количество изображений в памяти
    performCleanupIfNeeded();
    
    emit imageAdded(infoWithHash);
    
    // НЕ загружать автоматически во временный кэш - загрузка будет происходить только при видимости
    // Это оптимизирует использование памяти, загружая только видимые изображения
}

// isDuplicate удален - теперь используется через ImageCollection

void ImageManager::downloadImage(const QString &imageId)
{
    if (!m_imageDownloader || !m_collection) {
        LOG_WARNING(Logger::CATEGORY_IMAGE, "ImageDownloader or ImageCollection not set");
        return;
    }
    
    // Найти информацию об изображении
    const ImageInfo *info = m_collection->findImage(imageId);
    if (!info || info->url.isEmpty()) {
        return;
    }
    
    // Проверить, не закэшировано ли уже
    if (isImageCached(imageId)) {
        emit imageCached(imageId);
        return;
    }
    
    // Проверить, не в очереди ли уже
    if (m_queueManager && m_queueManager->contains(imageId)) {
        return;
    }
    
    // Проверить лимит одновременных загрузок
    if (m_imageDownloader->isDownloading() && 
        m_imageDownloader->downloadProgress() < 1.0) {
        // Добавить в очередь
        if (m_queueManager) {
            m_queueManager->enqueue(imageId);
        }
        return;
    }
    
    // Начать загрузку через ImageDownloader
    m_imageDownloader->downloadImage(imageId, info->url, info->isGif);
    
    // Обработать очередь, если есть место
    processDownloadQueue();
}

void ImageManager::downloadAllPending()
{
    if (!m_imageDownloader || !m_collection || !m_queueManager) {
        LOG_WARNING(Logger::CATEGORY_IMAGE, "Required components not set");
        return;
    }
    
    // Очистить очередь
    m_queueManager->clear();
    
    // Добавить все некэшированные изображения в очередь
    QList<ImageInfo> allImages = m_collection->getAllImages();
    for (const auto &img : allImages) {
        if (!isImageCached(img.id)) {
            m_queueManager->enqueue(img.id);
        }
    }
    
    // Запустить загрузки до лимита
    processDownloadQueue();
}

void ImageManager::setCacheManager(CacheManager *cacheManager)
{
    m_cacheManager = cacheManager;
    
    if (m_visibilityTracker) {
        m_visibilityTracker->setCacheManager(cacheManager);
    }
    
    // Загрузить метаданные кэшированных изображений после установки CacheManager
    if (m_cacheManager && m_metadataPersistence) {
        loadCachedImages();
    }
}

void ImageManager::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
    
    // Установить LockManager во все компоненты
    if (m_collection) {
        m_collection->setLockManager(lockManager);
    }
    if (m_visibilityTracker) {
        m_visibilityTracker->setLockManager(lockManager);
    }
    if (m_queueManager) {
        m_queueManager->setLockManager(lockManager);
    }
}

void ImageManager::setResourceManager(ResourceManager *resourceManager)
{
    m_resourceManager = resourceManager;
    
    if (m_metadataPersistence) {
        m_metadataPersistence->setResourceManager(resourceManager);
    }
}

void ImageManager::setFavoriteManager(FavoriteManager *favoriteManager)
{
    m_favoriteManager = favoriteManager;
    
    if (m_cleanupStrategy) {
        m_cleanupStrategy->setFavoriteManager(favoriteManager);
    }
}

void ImageManager::setHistoryManager(HistoryManager *historyManager)
{
    m_historyManager = historyManager;
    
    if (m_cleanupStrategy) {
        m_cleanupStrategy->setHistoryManager(historyManager);
    }
}

void ImageManager::setImageProvider(ImageProvider *provider)
{
    m_imageProvider = provider;
    
    if (m_visibilityTracker) {
        m_visibilityTracker->setImageProvider(provider);
    }
}

void ImageManager::setImageDownloader(ImageDownloader *downloader)
{
    if (m_imageDownloader == downloader) {
        return;
    }
    
    // Отключить старые сигналы
    if (m_imageDownloader) {
        disconnect(m_imageDownloader, &ImageDownloader::imageDownloaded, this, nullptr);
        disconnect(m_imageDownloader, &ImageDownloader::downloadError, this, nullptr);
        disconnect(m_imageDownloader, &ImageDownloader::imageSaved, this, nullptr);
        disconnect(m_imageDownloader, &ImageDownloader::temporaryCacheDownloaded, this, nullptr);
        disconnect(m_imageDownloader, &ImageDownloader::isDownloadingChanged, this, nullptr);
        disconnect(m_imageDownloader, &ImageDownloader::downloadProgressChanged, this, nullptr);
    }
    
    m_imageDownloader = downloader;
    
    if (m_queueManager) {
        m_queueManager->setImageDownloader(downloader);
    }
    
    // Подключить новые сигналы
    if (m_imageDownloader) {
        connect(m_imageDownloader, &ImageDownloader::imageDownloaded,
                this, &ImageManager::onImageDownloaded, Qt::QueuedConnection);
        connect(m_imageDownloader, &ImageDownloader::downloadError,
                this, &ImageManager::onDownloadError, Qt::QueuedConnection);
        connect(m_imageDownloader, &ImageDownloader::imageSaved,
                this, &ImageManager::onImageSaved, Qt::QueuedConnection);
        connect(m_imageDownloader, &ImageDownloader::temporaryCacheDownloaded,
                this, &ImageManager::onTemporaryCacheDownloaded, Qt::QueuedConnection);
        connect(m_imageDownloader, &ImageDownloader::isDownloadingChanged,
                this, &ImageManager::isDownloadingChanged, Qt::QueuedConnection);
        connect(m_imageDownloader, &ImageDownloader::downloadProgressChanged,
                this, &ImageManager::downloadProgressChanged, Qt::QueuedConnection);
    }
}

// getMutex и getStateMutex удалены - теперь используются через компоненты

void ImageManager::clearCache()
{
    if (m_cacheManager) {
        // Очистить постоянный кэш асинхронно (временный кэш очищается только при закрытии приложения)
        m_cacheManager->clearAllCacheAsync();
    }
    
    // Очистить метаданные кэшированных изображений
    QSettings settings;
    settings.remove("cachedImagesMeta");
    
    emit cachedCountChanged();
}

void ImageManager::clearMemoryCache()
{
    // Очистить только кэш в памяти асинхронно, не трогая диск
    if (m_cacheManager) {
        m_cacheManager->clearMemoryCacheAsync();
    }
    
    emit cachedCountChanged();
}

void ImageManager::clearTemporaryCache()
{
    // Очистить временный кэш галереи асинхронно
    if (m_cacheManager) {
        m_cacheManager->clearTemporaryCacheAsync();
    }
    
    emit cachedCountChanged();
}

void ImageManager::clearAllImages()
{
    if (m_collection) {
        m_collection->clear();
    }
    if (m_visibilityTracker) {
        m_visibilityTracker->clear();
    }
    if (m_queueManager) {
        m_queueManager->clear();
    }
    
    if (m_cacheManager) {
        m_cacheManager->clearAllCacheAsync();
    }
    
    // Очистить метаданные кэшированных изображений
    if (m_metadataPersistence) {
        m_metadataPersistence->clearMetadata();
    }
    
    emit totalCountChanged();
    emit cachedCountChanged();
    emit imagesCleared();
}

bool ImageManager::isImageCached(const QString &imageId) const
{
    if (!m_cacheManager) {
        return false;
    }
    return m_cacheManager->isCached(imageId);
}

double ImageManager::getCacheSizeMB() const
{
    if (!m_cacheManager) {
        return 0.0;
    }
    return m_cacheManager->diskCacheSizeMB();
}

qint64 ImageManager::getImageSize(const QString &imageId) const
{
    if (!m_cacheManager) {
        return 0;
    }
    return m_cacheManager->getImageSize(imageId);
}

double ImageManager::getImageSizeMB(const QString &imageId) const
{
    if (!m_cacheManager) {
        return 0.0;
    }
    return m_cacheManager->getImageSizeMB(imageId);
}

QString ImageManager::getLocalPath(const QString &imageId) const
{
    if (!m_cacheManager) {
        return QString();
    }
    return m_cacheManager->getCachePath(imageId);
}

QString ImageManager::getTemporaryLocalPath(const QString &imageId) const
{
    if (!m_cacheManager) {
        return QString();
    }
    
    // Получить информацию об изображении для определения типа
    bool isGif = false;
    if (m_collection) {
        const ImageInfo *info = m_collection->findImage(imageId);
        if (info) {
            isGif = info->isGif;
        }
    }
    
    // Для GIF нужно создать временный файл из данных БД, так как AnimatedImage не поддерживает провайдеры
    // Проверяем оба варианта (GIF и не-GIF) на случай если метаданные недоступны
    // Оптимизация: кэшируем путь к временной директории
    static QString cachedTempDir;
    if (cachedTempDir.isEmpty()) {
        cachedTempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    }
    QString tempDir = cachedTempDir;
    
    // Оптимизация: используем более эффективный способ создания безопасного ID
    QByteArray hashBytes = QCryptographicHash::hash(imageId.toUtf8(), QCryptographicHash::Md5);
    QString safeId = QString::fromLatin1(hashBytes.toHex());  // toHex() возвращает ASCII, можно использовать fromLatin1
    QString tempFile = QString("%1/picapi_%2.gif").arg(tempDir, safeId);
    
    // Проверить, существует ли уже файл
    QFile file(tempFile);
    if (file.exists() && file.size() > 0) {
        return tempFile;
    }
    
    // Попробовать загрузить из временного кэша (сначала по известному типу, потом альтернативный)
    QByteArray data = m_cacheManager->loadFromTemporaryCache(imageId, isGif);
    if (data.isEmpty()) {
        // Попробовать альтернативный вариант
        data = m_cacheManager->loadFromTemporaryCache(imageId, !isGif);
    }
    
    if (!data.isEmpty()) {
        // Создать или обновить временный файл
        if (file.open(QIODevice::WriteOnly)) {
            file.write(data);
            file.close();
            return tempFile;
        }
    }
    
    // Для не-GIF или если нет в кэше, вернуть пустую строку
    // (обычные изображения используют image:// провайдер)
    return QString();
}

QVariantMap ImageManager::getImageInfo(const QString &imageId) const
{
    QVariantMap result;
    
    if (!m_collection) {
        return result;
    }
    
    const ImageInfo *img = m_collection->findImage(imageId);
    if (img) {
        result["id"] = img->id;
        result["url"] = img->url;
        result["sourceApi"] = img->sourceApi;
        result["tag"] = img->tag;
        result["isGif"] = img->isGif;
        result["isNsfw"] = img->isNsfw;
        result["width"] = img->width;
        result["height"] = img->height;
        result["localPath"] = getLocalPath(imageId);
        result["isCached"] = isImageCached(imageId);
    }
    
    return result;
}

QImage ImageManager::getImage(const QString &imageId) const
{
    QByteArray data = getImageData(imageId);
    if (data.isEmpty()) return QImage();
    
    QImage image;
    image.loadFromData(data);
    return image;
}

QByteArray ImageManager::getImageData(const QString &imageId) const
{
    PROFILE_OPERATION(QString("Get image data: %1").arg(imageId), Logger::CATEGORY_CACHE);
    
    if (!m_cacheManager) {
        return QByteArray();
    }
    
    // Получить информацию об изображении для определения типа
    bool isGif = false;
    if (m_collection) {
        const ImageInfo *info = m_collection->findImage(imageId);
        if (info) {
            isGif = info->isGif;
        }
    }
    
    // Приоритет 1: временный кэш (для галереи)
    // Сначала проверяем по известному типу, потом альтернативный вариант
    QByteArray tempCached = m_cacheManager->loadFromTemporaryCache(imageId, isGif);
    if (!tempCached.isEmpty()) {
        return tempCached;
    }
    // Если не нашли - проверить альтернативный тип (на случай если метаданные недоступны)
    tempCached = m_cacheManager->loadFromTemporaryCache(imageId, !isGif);
    if (!tempCached.isEmpty()) {
        return tempCached;
    }
    
    // Приоритет 2: кэш в памяти
    QByteArray cached = m_cacheManager->loadFromMemoryCache(imageId);
    if (!cached.isEmpty()) {
        return cached;
    }
    
    // Приоритет 3: полное изображение на диске (fallback)
    return m_cacheManager->loadFromCache(imageId);
}

QList<ImageInfo> ImageManager::getAllImages() const
{
    if (!m_collection) {
        return QList<ImageInfo>();
    }
    return m_collection->getAllImages();
}

const ImageInfo* ImageManager::getImageInfoById(const QString &imageId) const
{
    if (!m_collection) {
        return nullptr;
    }
    return m_collection->findImage(imageId);
}

void ImageManager::updateImageTimestamp(const QString &imageId)
{
    if (!m_collection) {
        return;
    }
    qint64 timestamp = QDateTime::currentMSecsSinceEpoch();
    m_collection->updateTimestamp(imageId, timestamp);
}

// validateImageData и getImageSize удалены - теперь используются в ImageDownloader

// Обработчики сигналов от ImageDownloader

void ImageManager::onImageDownloaded(const QString &imageId, const QByteArray &data, int width, int height)
{
    Q_UNUSED(data)
    // Обновить размеры в ImageInfo
    if (width > 0 && height > 0 && m_collection) {
        m_collection->updateDimensions(imageId, width, height);
        m_collection->updateTimestamp(imageId, QDateTime::currentMSecsSinceEpoch());
    }
    
    // Эмитировать сигналы
    LOG_INFO(Logger::CATEGORY_IMAGE, 
        QString("Image successfully cached: %1 (%2x%3, %4 bytes)").arg(imageId).arg(width).arg(height).arg(data.size()));
    emit cachedCountChanged();
    emit imageCached(imageId);
    
    // Сохраняем метаданные после успешного кэширования в фоновом потоке
    // Оптимизация: сериализуем данные ДО передачи в фоновый поток (избегаем копирования ImageInfo)
    if (m_resourceManager && m_collection) {
        QJsonArray array;
        
        // Итерируем по ссылке, не создавая копию
        const QList<ImageInfo>& allImages = m_collection->getAllImagesRef();
        for (const auto &img : allImages) {
            if (isImageCached(img.id)) {
                QJsonObject obj;
                obj["id"] = img.id;
                obj["url"] = img.url;
                obj["sourceApi"] = img.sourceApi;
                obj["tag"] = img.tag;
                obj["tags"] = QJsonArray::fromStringList(img.tags);
                obj["isGif"] = img.isGif;
                obj["isNsfw"] = img.isNsfw;
                obj["width"] = img.width;
                obj["height"] = img.height;
                obj["timestamp"] = img.timestamp;
                array.append(obj);
            }
        }
        
        // Передаём только сериализованную строку (~КБ вместо ~сотен КБ)
        QByteArray serializedData = QJsonDocument(array).toJson(QJsonDocument::Compact);
        
        m_resourceManager->runInBackground([serializedData]() {
            QSettings settings;
            settings.setValue("cachedImagesMeta", serializedData);
        });
    } else {
        saveCachedImagesMeta();
    }
    
    // Обработать очередь загрузок
    processDownloadQueue();
}

void ImageManager::onDownloadError(const QString &imageId, const QString &error)
{
    LOG_ERROR(Logger::CATEGORY_IMAGE, QString("Download error for image %1: %2").arg(imageId, error));
    emit downloadError(imageId, error);
    
    // Обработать очередь загрузок
    processDownloadQueue();
}

void ImageManager::onImageSaved(const QString &imageId, const QString &filePath)
{
    LOG_INFO(Logger::CATEGORY_IMAGE, 
        QString("Image successfully saved to file: %1 -> %2").arg(imageId, filePath));
    emit imageSaved(imageId, filePath);
}

void ImageManager::onTemporaryCacheDownloaded(const QString &imageId, const QByteArray &data)
{
    Q_UNUSED(data)
    // Временный кэш загружен - эмитируем сигнал для обновления UI
    // Это позволит переключиться с оригинального URL на кэш
    LOG_DEBUG(Logger::CATEGORY_CACHE, QString("Temporary cache downloaded for image %1").arg(imageId));
    emit imageCached(imageId);  // Эмитируем сигнал для обновления UI
}

void ImageManager::processDownloadQueue()
{
    if (!m_queueManager || !m_collection || !m_imageDownloader) {
        return;
    }
    
    // Обработать очередь через ImageQueueManager
    m_queueManager->processQueue([this](const QString &imageId, const QString &url, bool isGif) {
        Q_UNUSED(url)
        Q_UNUSED(isGif)
        // Получить информацию об изображении из коллекции
        const ImageInfo *info = m_collection->findImage(imageId);
        if (info && m_imageDownloader) {
            m_imageDownloader->downloadImage(imageId, info->url, info->isGif);
        }
    });
}

int ImageManager::cachedCount() const
{
    if (!m_cacheManager) {
        return 0;
    }
    // Возвращаем количество изображений в постоянном кэше (БД)
    return m_cacheManager->diskCacheCount();
}

int ImageManager::totalCount() const
{
    if (!m_collection) {
        return 0;
    }
    return m_collection->count();
}

bool ImageManager::isDownloading() const
{
    if (!m_imageDownloader) {
        return false;
    }
    return m_imageDownloader->isDownloading();
}

double ImageManager::downloadProgress() const
{
    if (!m_imageDownloader) {
        return 0.0;
    }
    return m_imageDownloader->downloadProgress();
}

// Методы избранного и истории удалены - теперь используются FavoriteManager и HistoryManager
// Старые методы удалены для соблюдения принципа Single Responsibility

// Save image to file
void ImageManager::saveImageToFile(const QString &imageId, const QString &filePath)
{
    if (!m_imageDownloader) {
        LOG_WARNING(Logger::CATEGORY_IMAGE, "ImageDownloader not set");
        emit downloadError(imageId, "ImageDownloader not set");
        return;
    }
    
    // Для сохранения используем исходный URL для получения полноразмерного изображения
    if (!m_collection) {
        LOG_ERROR(Logger::CATEGORY_IMAGE, QString("ImageCollection not set"));
        emit downloadError(imageId, "ImageCollection not set");
        return;
    }
    
    const ImageInfo *info = m_collection->findImage(imageId);
    if (!info || info->url.isEmpty()) {
        LOG_ERROR(Logger::CATEGORY_IMAGE, QString("Image info not found for %1").arg(imageId));
        emit downloadError(imageId, "Image info not found");
        return;
    }
    
    // Делегировать сохранение ImageDownloader
    m_imageDownloader->saveImageToFile(imageId, info->url, filePath);
}

// Cached images metadata persistence
void ImageManager::saveCachedImagesMeta()
{
    if (!m_metadataPersistence || !m_collection) {
        return;
    }
    
    // Получить все изображения и отфильтровать только кэшированные
    QList<ImageInfo> allImages = m_collection->getAllImages();
    QList<ImageInfo> cachedImages;
    for (const auto &img : allImages) {
        if (isImageCached(img.id)) {
            cachedImages.append(img);
        }
    }
    
    m_metadataPersistence->saveMetadata(cachedImages);
}

void ImageManager::loadCachedImages()
{
    if (!m_metadataPersistence || !m_collection || !m_cacheManager) {
        return;
    }
    
    // Загрузить метаданные
    QList<ImageInfo> images = m_metadataPersistence->loadMetadata();
    
    // Добавить только те изображения, которые есть в кэше
    for (const auto &info : images) {
        if (m_cacheManager->isCached(info.id)) {
            // Установить isFavorite из FavoriteManager
            ImageInfo infoWithFavorite = info;
            infoWithFavorite.isFavorite = m_favoriteManager ? m_favoriteManager->isFavorite(info.id) : false;
            
            if (m_collection->addImage(infoWithFavorite)) {
                emit imageAdded(infoWithFavorite);
            }
        }
    }
    
    if (m_collection->count() > 0) {
        emit totalCountChanged();
        emit cachedCountChanged();
    }
}


void ImageManager::ensureTemporaryCached(const QString &imageId)
{
    if (!m_cacheManager || !m_imageDownloader) {
        return;
    }
    
    // Получить информацию об изображении
    if (!m_collection) {
        return;
    }
    
    const ImageInfo *info = m_collection->findImage(imageId);
    if (!info) {
        return;  // Изображение не найдено
    }
    
    // Проверить, есть ли уже во временном кэше (проверяем оба варианта)
    if (m_cacheManager && (m_cacheManager->isTemporaryCached(imageId, info->isGif) || 
                           m_cacheManager->isTemporaryCached(imageId, !info->isGif))) {
        return;
    }
    
    // Проверить, не загружается ли уже
    if (m_queueManager && m_queueManager->contains(imageId)) {
        return;  // Уже в очереди
    }
    
    // Запустить загрузку во временный кэш
    downloadToTemporaryCache(imageId);
}

void ImageManager::downloadToTemporaryCache(const QString &imageId)
{
    if (!m_imageDownloader || !m_collection) {
        return;
    }
    
    // Найти информацию об изображении
    const ImageInfo *info = m_collection->findImage(imageId);
    if (!info || info->url.isEmpty()) {
        return;
    }
    
    // Если уже есть в постоянном кэше (не во временном), скопировать во временный
    // Проверяем напрямую постоянный кэш, а не isCached (который включает временный)
    if (!m_cacheManager) {
        return;
    }
    
    QByteArray cachedData;
    // Проверить полное изображение в постоянном кэше
    if (m_cacheManager->isCached(imageId)) {
        cachedData = m_cacheManager->loadFromCache(imageId);
    }
    if (!cachedData.isEmpty()) {
        // Сохранить во временный кэш асинхронно с учетом типа изображения
        m_cacheManager->saveToTemporaryCacheAsync(imageId, cachedData, info->isGif);
        return;
    }
    
    // Делегировать загрузку ImageDownloader
    m_imageDownloader->downloadToTemporaryCache(imageId, info->url, info->isGif);
}

void ImageManager::cleanupOldImages()
{
    if (!m_collection || !m_cleanupStrategy) {
        return;
    }
    
    QList<ImageInfo> allImages = m_collection->getAllImages();
    if (allImages.isEmpty()) {
        return;
    }
    
    // Найти изображения для удаления (с проверкой возраста)
    qint64 maxAge = Constants::MAX_IMAGE_AGE_MS;
    QList<int> indicesToRemove = m_cleanupStrategy->findImagesToRemove(
        allImages,
        allImages.size(),  // Удалить все подходящие (но ограничено maxCheck)
        true,  // checkAge
        maxAge,
        Constants::MAX_CHECK_PER_CLEANUP
    );
    
    // Удалить старые изображения из кэша и коллекции
    if (m_cacheManager && !indicesToRemove.isEmpty()) {
        for (int idx : indicesToRemove) {
            if (idx >= 0 && idx < allImages.size()) {
                QString imageId = allImages.at(idx).id;
                m_cacheManager->removeFromMemoryCache(imageId);
                m_collection->removeImage(imageId);
                if (m_visibilityTracker) {
                    m_visibilityTracker->removeImage(imageId);
                }
            }
        }
    }
    
    if (!indicesToRemove.isEmpty()) {
        emit totalCountChanged();
    }
}

// Вспомогательные методы удалены - теперь используются через компоненты
// shouldRemoveImage, findImagesToRemove, removeImagesByIndices - в ImageCleanupStrategy

void ImageManager::performCleanupIfNeeded()
{
    if (!m_collection || !m_cleanupStrategy) {
        return;
    }
    
    int cleanupThreshold = static_cast<int>(Constants::MAX_IMAGES_IN_MEMORY * Constants::IMAGE_CLEANUP_THRESHOLD);
    int currentCount = m_collection->count();
    
    if (currentCount > cleanupThreshold) {
        int targetSize = static_cast<int>(Constants::MAX_IMAGES_IN_MEMORY * Constants::IMAGE_CLEANUP_TARGET);
        int removeCount = currentCount - targetSize;
        
        if (removeCount > 0) {
            QList<ImageInfo> allImages = m_collection->getAllImages();
            QList<int> indicesToRemove = m_cleanupStrategy->findImagesToRemove(allImages, removeCount);
            
            // Удалить изображения из коллекции и кэша
            for (int idx : indicesToRemove) {
                if (idx >= 0 && idx < allImages.size()) {
                    QString imageId = allImages.at(idx).id;
                    m_collection->removeImage(imageId);
                    if (m_cacheManager) {
                        m_cacheManager->removeFromMemoryCache(imageId);
                    }
                    if (m_visibilityTracker) {
                        m_visibilityTracker->removeImage(imageId);
                    }
                }
            }
            
            if (!indicesToRemove.isEmpty()) {
                emit totalCountChanged();
            }
        }
    }
}

void ImageManager::requestMemoryCleanup()
{
    performCleanupIfNeeded();
}

void ImageManager::markImageVisible(const QString &imageId)
{
    if (m_visibilityTracker) {
        m_visibilityTracker->markVisible(imageId);
    }
    
    // Приоритезировать загрузку видимого изображения (переместить в начало очереди)
    if (m_imageDownloader) {
        m_imageDownloader->prioritizeDownload(imageId);
    }
    
    // Автоматически обеспечить наличие во временном кэше для видимых изображений
    if (m_cacheManager) {
        ensureTemporaryCached(imageId);
    }
}

void ImageManager::markImageInvisible(const QString &imageId)
{
    if (m_visibilityTracker) {
        m_visibilityTracker->markInvisible(imageId);
    }
    
    // Отменить загрузку во временный кэш для невидимых изображений
    // (если загрузка еще не началась или находится в очереди)
    if (m_queueManager && m_queueManager->contains(imageId)) {
        m_queueManager->remove(imageId);
    }
    
    // Отменить активную загрузку через ImageDownloader
    // (ImageDownloader сам проверит видимость через m_activeDownloads)
}

// Вспомогательные методы удалены - теперь используются через компоненты
// calculateUrlHash - в ImageCollection
// canUnloadImage - логика в ImageVisibilityTracker
// findImageInfo - в ImageCollection

