#include "ImageManager.h"
#include "CacheManager.h"
#include "LockManager.h"
#include "ResourceManager.h"
#include "FavoriteManager.h"
#include "HistoryManager.h"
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
    , m_networkManager(std::make_unique<QNetworkAccessManager>(this))
    , m_cleanupTimer(new QTimer(this))
{
    connect(m_networkManager.get(), &QNetworkAccessManager::finished,
            this, &ImageManager::onDownloadFinished);
    
    // Настроить единый таймер для периодической очистки старых изображений
    // Объединены две функции очистки в один таймер для оптимизации производительности
    // Интервал очистки - баланс между очисткой и производительностью
    m_cleanupTimer->setInterval(Constants::IMAGE_CLEANUP_INTERVAL_MS);
    m_cleanupTimer->setSingleShot(false);
    connect(m_cleanupTimer, &QTimer::timeout, this, [this]() {
        // Выполнить стандартную очистку старых изображений
        cleanupOldImages();
        
        // Дополнительная принудительная очистка памяти при превышении лимита
        QMutexLocker locker(getMutex());
        if (m_images.size() > static_cast<int>(Constants::MAX_IMAGES_IN_MEMORY * Constants::IMAGE_CLEANUP_THRESHOLD)) {
            int removeCount = m_images.size() - static_cast<int>(Constants::MAX_IMAGES_IN_MEMORY * Constants::IMAGE_CLEANUP_TARGET);
            if (removeCount > 0) {
                QList<int> indicesToRemove = findImagesToRemove(removeCount);
                removeImagesByIndices(indicesToRemove);
            }
        }
    });
    m_cleanupTimer->start();
    
    // Загрузить метаданные в фоновом потоке при старте
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this]() {
            // Загрузить историю метаданных
            QSettings settings;
            QByteArray historyMetaData = settings.value("historyMeta").toByteArray();
            
            // Вернуться в главный поток для обновления данных
            QTimer::singleShot(0, this, [this, historyMetaData]() {
                // Загрузить метаданные изображений из истории
                if (!historyMetaData.isEmpty() && m_historyManager) {
                    QStringList history = m_historyManager->getHistoryIds();
                    QJsonDocument doc = QJsonDocument::fromJson(historyMetaData);
                    if (doc.isArray()) {
                        QJsonArray array = doc.array();
                        
                        QMutexLocker locker(getMutex());
                        for (const auto &val : array) {
                            QJsonObject obj = val.toObject();
                            QString id = obj["id"].toString();
                            
                            if (m_imageIndexMap.contains(id)) {
                                continue;
                            }
                            
                            if (!history.contains(id)) continue;
                            
                            ImageInfo info;
                            info.id = id;
                            info.url = obj["url"].toString();
                            info.sourceApi = obj["sourceApi"].toString();
                            info.tag = obj["tag"].toString();
                            info.isGif = obj["isGif"].toBool();
                            info.isNsfw = obj["isNsfw"].toBool();
                            info.width = obj["width"].toInt();
                            info.height = obj["height"].toInt();
                            info.timestamp = obj["timestamp"].toVariant().toLongLong();
                            info.isFavorite = m_favoriteManager ? m_favoriteManager->isFavorite(id) : false;
                            
                            QJsonArray tagsArray = obj["tags"].toArray();
                            for (const auto &tagVal : tagsArray) {
                                info.tags.append(tagVal.toString());
                            }
                            
                            QByteArray hash = QCryptographicHash::hash(info.url.toUtf8(), QCryptographicHash::Sha256);
                            QString hashStr = QString(hash.toHex());
                            info.urlHash = hashStr;
                            m_urlHashes.insert(hashStr);
                            
                            int newIndex = m_images.size();
                            m_images.append(info);
                            m_imageIndexMap[info.id] = newIndex;
                            
                            locker.unlock();
                            LOG_DEBUG(Logger::CATEGORY_IMAGE, 
                                QString("Image added to collection: %1 from %2").arg(info.id, info.sourceApi));
                            emit imageAdded(info);
                            locker.relock();
                        }
                    }
                }
            });
        });
    }
    // loadCachedImages() будет вызван после установки CacheManager через setCacheManager
}

void ImageManager::addImage(const ImageInfo &info)
{
    QMutexLocker locker(getMutex());
    
    // Вычислить хэш URL один раз (кэшируем в структуре)
    QString hashStr;
    if (info.urlHash.isEmpty()) {
        QByteArray hash = QCryptographicHash::hash(info.url.toUtf8(), QCryptographicHash::Sha256);
        hashStr = QString(hash.toHex());
    } else {
        hashStr = info.urlHash;
    }
    
    // Check for duplicates (mutex already locked)
    if (m_urlHashes.contains(hashStr)) {
        return;
    }
    
    // Add URL hash for duplicate detection
    m_urlHashes.insert(hashStr);
    
    // Создать копию с кэшированным хэшем
    ImageInfo infoWithHash = info;
    infoWithHash.urlHash = hashStr;
    
    int newIndex = m_images.size();
    m_images.append(infoWithHash);
    
    // Добавить в индекс для быстрого поиска
    m_imageIndexMap[info.id] = newIndex;
    
    // Ограничить количество изображений в памяти (оптимизированная логика)
    // Начинаем очистку заранее, когда достигли порога, для более агрессивной экономии памяти
    int cleanupThreshold = static_cast<int>(Constants::MAX_IMAGES_IN_MEMORY * Constants::IMAGE_CLEANUP_THRESHOLD);
    if (m_images.size() > cleanupThreshold) {
        // Удалить самые старые изображения, которые не в избранном и не в истории
        // Удаляем до целевого размера для более агрессивной экономии памяти
        int targetSize = static_cast<int>(Constants::MAX_IMAGES_IN_MEMORY * Constants::IMAGE_CLEANUP_TARGET);
        int removeCount = m_images.size() - targetSize;
        QList<int> indicesToRemove = findImagesToRemove(removeCount);
        removeImagesByIndices(indicesToRemove);
    }
    
    locker.unlock();
    
    emit totalCountChanged();
    emit imageAdded(infoWithHash);
    
    // Автоматически запустить загрузку во временный кэш (асинхронно, не блокирует UI)
    // Это обеспечит быстрое отображение при повторном показе
    // Проверяем, что менеджер кэша установлен перед запуском
    if (m_cacheManager) {
        QTimer::singleShot(0, this, [this, imageId = infoWithHash.id]() {
            // QPointer автоматически становится nullptr при удалении объекта,
            // поэтому повторная проверка безопасна и корректна
            if (m_cacheManager) {
                ensureTemporaryCached(imageId);
            }
        });
    }
}

bool ImageManager::isDuplicate(const QString &url) const
{
    QMutexLocker locker(getMutex());
    
    // Оптимизация: сначала попытаться найти изображение по URL и использовать кэшированный хэш
    // Это избегает вычисления хэша, если изображение уже есть в списке
    QString hashStr;
    for (const ImageInfo &img : m_images) {
        if (img.url == url) {
            // Найдено изображение - использовать кэшированный хэш (если есть)
            if (!img.urlHash.isEmpty()) {
                hashStr = img.urlHash;
                // Хэш уже должен быть в m_urlHashes, но проверим для надежности
                return m_urlHashes.contains(hashStr);
            }
            // Если хэш не кэширован, выйдем из цикла и вычислим его
            break;
        }
    }
    
    // Если не нашли изображение или у него нет кэшированного хэша, вычислить хэш
    QByteArray hash = QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha256);
    hashStr = QString(hash.toHex());
    
    return m_urlHashes.contains(hashStr);
}

void ImageManager::downloadImage(const QString &imageId)
{
    // Find the image info using index for O(1) lookup
    ImageInfo info;
    {
        QMutexLocker locker(getMutex());
        auto it = m_imageIndexMap.find(imageId);
        if (it != m_imageIndexMap.end()) {
            int index = it.value();
            if (index >= 0 && index < m_images.size()) {
                info = m_images.at(index);
            }
        }
    }
    
    if (info.url.isEmpty()) return;
    
    // Check if already cached
    if (isImageCached(imageId)) {
        emit imageCached(imageId);
        return;
    }
    
    // Check if already downloading or in queue (with mutex protection)
    QMutexLocker locker(getMutex());
    
    // Check if already downloading
    for (const QString &id : m_pendingDownloads.values()) {
        if (id == imageId) {
            return;
        }
    }
    
    // Check if already in queue
    if (m_downloadQueue.contains(imageId)) {
        return;
    }
    
    // Если достигнут лимит одновременных загрузок, добавить в очередь
    if (m_pendingDownloads.size() >= Constants::MAX_CONCURRENT_DOWNLOADS) {
        m_downloadQueue.append(imageId);
        return;
    }
    locker.unlock();
    
    // Start download
    QNetworkRequest request(info.url);
    request.setRawHeader("User-Agent", "PicAPI/1.0");
    
    QNetworkReply *reply = m_networkManager->get(request);
    
    {
        QMutexLocker locker(getMutex());
        m_pendingDownloads.insert(reply, imageId);
    }
    
    connect(reply, &QNetworkReply::downloadProgress,
            this, &ImageManager::onDownloadProgress);
    
    {
        QMutexLocker stateLocker(getStateMutex());
        if (!m_isDownloading) {
            ++m_totalDownloads;
            stateLocker.unlock();
            setIsDownloading(true);
        }
    }
}

void ImageManager::downloadAllPending()
{
    {
        QMutexLocker stateLocker(getStateMutex());
        m_completedDownloads = 0;
        m_totalDownloads = 0;
    }
    
    QMutexLocker locker(getMutex());
    m_downloadQueue.clear();
    
    int totalCount = 0;
    for (const auto &img : m_images) {
        if (!isImageCached(img.id)) {
            // Добавить в очередь вместо немедленной загрузки
            if (!m_downloadQueue.contains(img.id)) {
                m_downloadQueue.append(img.id);
                ++totalCount;
            }
        }
    }
    locker.unlock();
    
    if (totalCount == 0) return;
    
    {
        QMutexLocker stateLocker(getStateMutex());
        m_totalDownloads = totalCount;
    }
    
    setIsDownloading(true);
    
    // Запустить загрузки до лимита
    int started = 0;
    locker.relock();
    while (started < Constants::MAX_CONCURRENT_DOWNLOADS && !m_downloadQueue.isEmpty()) {
        QString imageId = m_downloadQueue.takeFirst();
        locker.unlock();
        downloadImage(imageId);
        ++started;
        locker.relock();
    }
}

void ImageManager::setCacheManager(CacheManager *cacheManager)
{
    m_cacheManager = cacheManager;
    
    // Загрузить метаданные кэшированных изображений после установки CacheManager
    if (m_cacheManager) {
        if (m_resourceManager) {
            // Загрузить в фоновом потоке
            m_resourceManager->runInBackground([this]() {
                QSettings settings;
                QByteArray data = settings.value("cachedImagesMeta").toByteArray();
                if (data.isEmpty()) return;
                
                QJsonDocument doc = QJsonDocument::fromJson(data);
                if (!doc.isArray()) return;
                
                QJsonArray array = doc.array();
                QList<ImageInfo> imagesToAdd;
                
                QMutexLocker locker(getMutex());
                for (const auto &val : array) {
                    QJsonObject obj = val.toObject();
                    QString id = obj["id"].toString();
                    
                    if (!m_cacheManager || !m_cacheManager->isCached(id)) continue;
                    if (m_imageIndexMap.contains(id)) continue;
                    
                    ImageInfo info;
                    info.id = id;
                    info.url = obj["url"].toString();
                    info.sourceApi = obj["sourceApi"].toString();
                    info.tag = obj["tag"].toString();
                    info.isGif = obj["isGif"].toBool();
                    info.isNsfw = obj["isNsfw"].toBool();
                    info.width = obj["width"].toInt();
                    info.height = obj["height"].toInt();
                    info.timestamp = obj["timestamp"].toVariant().toLongLong();
                    info.isFavorite = m_favoriteManager ? m_favoriteManager->isFavorite(id) : false;
                    
                    QJsonArray tagsArray = obj["tags"].toArray();
                    for (const auto &tagVal : tagsArray) {
                        info.tags.append(tagVal.toString());
                    }
                    
                    QByteArray hash = QCryptographicHash::hash(info.url.toUtf8(), QCryptographicHash::Sha256);
                    QString hashStr = QString(hash.toHex());
                    info.urlHash = hashStr;
                    m_urlHashes.insert(hashStr);
                    
                    int newIndex = m_images.size();
                    m_images.append(info);
                    m_imageIndexMap[info.id] = newIndex;
                    imagesToAdd.append(info);
                }
                locker.unlock();
                
                // Вернуться в главный поток для эмиссии сигналов
                QTimer::singleShot(0, this, [this, imagesToAdd]() {
                    for (const ImageInfo &info : imagesToAdd) {
                        emit imageAdded(info);
                    }
                    
                    if (!imagesToAdd.isEmpty()) {
                        emit totalCountChanged();
                        emit cachedCountChanged();
                    }
                });
            });
        } else {
            loadCachedImages();
        }
    }
}

void ImageManager::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
    // Сбросить кэш мьютексов при изменении LockManager
    m_cachedMutex = nullptr;
    m_cachedStateMutex = nullptr;
}

void ImageManager::setResourceManager(ResourceManager *resourceManager)
{
    m_resourceManager = resourceManager;
}

void ImageManager::setFavoriteManager(FavoriteManager *favoriteManager)
{
    m_favoriteManager = favoriteManager;
}

void ImageManager::setHistoryManager(HistoryManager *historyManager)
{
    m_historyManager = historyManager;
}

QMutex* ImageManager::getMutex() const
{
    // Кэшируем мьютекс для оптимизации (избегаем частых вызовов LockManager)
    if (m_cachedMutex) {
        return m_cachedMutex;
    }
    
    if (m_lockManager) {
        m_cachedMutex = m_lockManager->getMutex("image");
        return m_cachedMutex;
    }
    m_cachedMutex = const_cast<QMutex*>(&m_mutex);
    return m_cachedMutex;
}

QMutex* ImageManager::getStateMutex() const
{
    // Кэшируем мьютекс для оптимизации (избегаем частых вызовов LockManager)
    if (m_cachedStateMutex) {
        return m_cachedStateMutex;
    }
    
    if (m_lockManager) {
        m_cachedStateMutex = m_lockManager->getMutex("image_state");
        return m_cachedStateMutex;
    }
    m_cachedStateMutex = const_cast<QMutex*>(&m_stateMutex);
    return m_cachedStateMutex;
}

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
    QMutexLocker locker(getMutex());
    m_images.clear();
    m_urlHashes.clear();
    locker.unlock();
    
    if (m_cacheManager) {
        m_cacheManager->clearAllCacheAsync();
    }
    
    // Очистить метаданные кэшированных изображений в фоновом потоке
    if (m_resourceManager) {
        m_resourceManager->runInBackground([]() {
            QSettings settings;
            settings.remove("cachedImagesMeta");
        });
    } else {
        QSettings settings;
        settings.remove("cachedImagesMeta");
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
    {
        QMutexLocker locker(getMutex());
        auto it = m_imageIndexMap.find(imageId);
        if (it != m_imageIndexMap.end()) {
            int index = it.value();
            if (index >= 0 && index < m_images.size()) {
                isGif = m_images.at(index).isGif;
            }
        }
    }
    
    // Для GIF нужно создать временный файл из данных БД, так как AnimatedImage не поддерживает провайдеры
    if (isGif && m_cacheManager->isTemporaryCached(imageId, true)) {
        // Загрузить данные из БД
        QByteArray data = m_cacheManager->loadFromTemporaryCache(imageId, true);
        if (!data.isEmpty()) {
            // Создать временный файл
            QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
            // Использовать хэш imageId для безопасного имени файла
            QString safeId = QString::fromUtf8(QCryptographicHash::hash(imageId.toUtf8(), QCryptographicHash::Md5).toHex());
            QString tempFile = QString("%1/picapi_%2.gif").arg(tempDir).arg(safeId);
            
            // Проверить, существует ли уже файл
            QFile file(tempFile);
            if (file.exists()) {
                return tempFile;
    }
    
            // Создать новый файл
            if (file.open(QIODevice::WriteOnly)) {
                file.write(data);
                file.close();
                return tempFile;
            }
        }
    }
    
    // Для не-GIF или если нет в кэше, вернуть пустую строку
    // (обычные изображения используют image:// провайдер)
    return QString();
}

QVariantMap ImageManager::getImageInfo(const QString &imageId) const
{
    QVariantMap result;
    QMutexLocker locker(getMutex());
    
    // Использовать индекс для O(1) поиска вместо O(n)
    auto it = m_imageIndexMap.find(imageId);
    if (it != m_imageIndexMap.end()) {
        int index = it.value();
        if (index >= 0 && index < m_images.size()) {
            const ImageInfo &img = m_images.at(index);
            result["id"] = img.id;
            result["url"] = img.url;
            result["sourceApi"] = img.sourceApi;
            result["tag"] = img.tag;
            result["isGif"] = img.isGif;
            result["isNsfw"] = img.isNsfw;
            result["width"] = img.width;
            result["height"] = img.height;
            result["localPath"] = getLocalPath(imageId);
            result["isCached"] = isImageCached(imageId);
        }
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
    {
        QMutexLocker locker(getMutex());
        auto it = m_imageIndexMap.find(imageId);
        if (it != m_imageIndexMap.end()) {
            int index = it.value();
            if (index >= 0 && index < m_images.size()) {
                isGif = m_images.at(index).isGif;
            }
        }
    }
    
    // Приоритет 1: временный кэш (для галереи)
    // Проверяем правильный вариант в зависимости от типа
    QByteArray tempCached = m_cacheManager->loadFromTemporaryCache(imageId, isGif);
    if (!tempCached.isEmpty()) {
        return tempCached;
    }
    
    // Приоритет 2: кэш в памяти (миниатюры)
    QByteArray cached = m_cacheManager->loadFromMemoryCache(imageId);
    if (!cached.isEmpty()) {
        return cached;
    }
    
    // Приоритет 3: миниатюра на диске
    QByteArray thumbnail = m_cacheManager->loadThumbnailFromCache(imageId);
    if (!thumbnail.isEmpty()) {
        return thumbnail;
    }
    
    // Приоритет 4: полное изображение на диске (fallback)
    if (m_cacheManager) {
        return m_cacheManager->loadFromCache(imageId);
    }
    return QByteArray();
}

QList<ImageInfo> ImageManager::getAllImages() const
{
    QMutexLocker locker(getMutex());
    return m_images;
}

void ImageManager::updateImageTimestamp(const QString &imageId)
{
    QMutexLocker locker(getMutex());
    auto it = m_imageIndexMap.find(imageId);
    if (it != m_imageIndexMap.end()) {
        int index = it.value();
        if (index >= 0 && index < m_images.size()) {
            m_images[index].timestamp = QDateTime::currentMSecsSinceEpoch();
        }
    }
}

bool ImageManager::validateImageData(const QByteArray &data, bool isGif) const
{
    if (data.isEmpty()) {
        return false;
    }
    
    if (isGif) {
        // Для GIF проверяем заголовок файла
        return (data.size() > Constants::GIF_HEADER_SIZE && (data.startsWith("GIF87a") || data.startsWith("GIF89a")));
    } else {
        // Валидация обычного изображения через QImageReader
        QBuffer buffer;
        buffer.setData(data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer);
        return reader.canRead();
    }
}

QSize ImageManager::getImageSize(const QByteArray &data) const
{
    QBuffer buffer;
    buffer.setData(data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    return reader.size();
}

void ImageManager::onDownloadFinished(QNetworkReply *reply)
{
    if (!reply) {
        return;
    }
    
    // Проверить, не является ли это временной загрузкой
    {
        QMutexLocker locker(getMutex());
        if (m_temporaryDownloads.contains(reply)) {
            // Это временная загрузка, она обрабатывается в своей лямбде
            // Не вызываем deleteLater здесь, это сделает лямбда
            return;
        }
    }
    
    auto it = m_pendingDownloads.find(reply);
    if (it == m_pendingDownloads.end()) {
        // Сохранить данные и ошибку до deleteLater для безопасности
        QNetworkReply::NetworkError error = reply->error();
        QString errorString = reply->errorString();
        Q_UNUSED(error);
        Q_UNUSED(errorString);
        reply->deleteLater();
        return;
    }
    
    // Сохранить данные и ошибку до deleteLater (критично для безопасности)
    QNetworkReply::NetworkError error = reply->error();
    QString errorString = reply->errorString();
    QByteArray data;
    if (error == QNetworkReply::NoError) {
        data = reply->readAll();
    }
    
    // Удалить reply после сохранения всех необходимых данных
    reply->deleteLater();
    
    QString imageId = it.value();
    m_pendingDownloads.erase(it);
    
    {
        QMutexLocker stateLocker(getStateMutex());
        ++m_completedDownloads;
    }
    
    if (error != QNetworkReply::NoError) {
        LOG_ERROR(Logger::CATEGORY_IMAGE, QString("Download error for image %1: %2").arg(imageId, errorString));
        emit downloadError(imageId, errorString);
        return;
    }
    
    if (data.isEmpty()) {
        LOG_WARNING(Logger::CATEGORY_IMAGE, QString("Empty response for image %1").arg(imageId));
        emit downloadError(imageId, "Empty response");
        return;
    }
        
        // Обработка изображения в фоновом потоке
        if (m_resourceManager) {
            QByteArray dataCopy = data;  // Создать копию для использования в лямбде
            m_resourceManager->runInBackground([this, imageId, dataCopy]() mutable {
                PROFILE_OPERATION_INFO(QString("Image processing: %1").arg(imageId), Logger::CATEGORY_IMAGE);
                
                // Validate image data
                if (!validateImageData(dataCopy)) {
                    // Вернуться в главный поток для эмиссии ошибки
                    QTimer::singleShot(0, this, [this, imageId]() {
                        LOG_WARNING(Logger::CATEGORY_IMAGE, QString("Invalid image data for %1").arg(imageId));
                        emit downloadError(imageId, "Invalid image data");
                    });
                    return;
                }
                
                // Извлечь размеры изображения
                QSize imageSize = getImageSize(dataCopy);
                int width = 0;
                int height = 0;
                if (imageSize.isValid() && imageSize.width() > 0 && imageSize.height() > 0) {
                    width = imageSize.width();
                    height = imageSize.height();
                }
                
                // Save to cache асинхронно (уже в фоновом потоке)
                if (m_cacheManager) {
                    {
                        PROFILE_OPERATION(QString("Save image to cache: %1").arg(imageId), Logger::CATEGORY_CACHE);
                        // Сохранить основное изображение
                        m_cacheManager->saveToCache(imageId, dataCopy);
                    }
                    
                    {
                        PROFILE_OPERATION(QString("Save thumbnail to cache: %1").arg(imageId), Logger::CATEGORY_CACHE);
                        // Сохранить миниатюру
                        m_cacheManager->saveThumbnailToCache(imageId, dataCopy);
                    }
                }
                
                // Вернуться в главный поток для обновления UI
                int dataSize = dataCopy.size();
                QTimer::singleShot(0, this, [this, imageId, width, height, dataSize]() {
                    // Обновить размеры в ImageInfo
                    if (width > 0 && height > 0) {
                        QMutexLocker locker(getMutex());
                        auto it = m_imageIndexMap.find(imageId);
                        if (it != m_imageIndexMap.end()) {
                            int index = it.value();
                            if (index >= 0 && index < m_images.size()) {
                                m_images[index].width = width;
                                m_images[index].height = height;
                                // Обновить timestamp при загрузке
                                m_images[index].timestamp = QDateTime::currentMSecsSinceEpoch();
                            }
                        }
                    }
                    
                    // Эмитировать сигналы
                    LOG_INFO(Logger::CATEGORY_IMAGE, 
                        QString("Image successfully cached: %1 (%2x%3, %4 bytes)").arg(imageId).arg(width).arg(height).arg(dataSize));
                    emit cachedCountChanged();
                    emit imageCached(imageId);
                    
                    // Сохраняем метаданные после успешного кэширования в фоновом потоке
                    if (m_resourceManager) {
                        QList<ImageInfo> imagesCopy;
                        {
                            QMutexLocker locker(getMutex());
                            for (const auto &img : m_images) {
                                if (isImageCached(img.id)) {
                                    imagesCopy.append(img);
                                }
                            }
                        }
                        m_resourceManager->runInBackground([imagesCopy]() {
                            QSettings settings;
                            QJsonArray array;
                            
                            for (const auto &img : imagesCopy) {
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
                            
                            settings.setValue("cachedImagesMeta", QJsonDocument(array).toJson(QJsonDocument::Compact));
                        });
                    } else {
                        saveCachedImagesMeta();
                    }
                });
            });
        } else {
            // Fallback на синхронную обработку (если ResourceManager не установлен)
            QBuffer buffer(&data);
            buffer.open(QIODevice::ReadOnly);
            QImageReader reader(&buffer);
            
            if (reader.canRead()) {
                // Извлечь размеры изображения
                QSize imageSize = reader.size();
                if (imageSize.isValid() && imageSize.width() > 0 && imageSize.height() > 0) {
                    // Обновить размеры в ImageInfo
                    QMutexLocker locker(getMutex());
                    auto it = m_imageIndexMap.find(imageId);
                    if (it != m_imageIndexMap.end()) {
                        int index = it.value();
                        if (index >= 0 && index < m_images.size()) {
                            m_images[index].width = imageSize.width();
                            m_images[index].height = imageSize.height();
                            // Обновить timestamp при загрузке
                            m_images[index].timestamp = QDateTime::currentMSecsSinceEpoch();
                        }
                    }
                }
                
                // Save to cache асинхронно, чтобы не блокировать UI
                if (m_cacheManager) {
                    // Сохранить основное изображение асинхронно
                    m_cacheManager->saveToCacheAsync(imageId, data);
                    
                    // Сохранить миниатюру асинхронно
                    m_cacheManager->saveThumbnailToCacheAsync(imageId, data);
                    
                    // Эмитировать сигналы сразу (кэш будет сохранен в фоне)
                    emit cachedCountChanged();
                    emit imageCached(imageId);
                    
                    // Сохраняем метаданные после успешного кэширования в фоновом потоке
                    if (m_resourceManager) {
                        QList<ImageInfo> imagesCopy;
                        {
                            QMutexLocker locker(getMutex());
                            for (const auto &img : m_images) {
                                if (isImageCached(img.id)) {
                                    imagesCopy.append(img);
                                }
                            }
                        }
                        m_resourceManager->runInBackground([imagesCopy]() {
                            QSettings settings;
                            QJsonArray array;
                            
                            for (const auto &img : imagesCopy) {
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
                            
                            settings.setValue("cachedImagesMeta", QJsonDocument(array).toJson(QJsonDocument::Compact));
                        });
                    } else {
                        saveCachedImagesMeta();
                    }
                }
            } else {
                emit downloadError(imageId, "Invalid image data");
        }
    }
    
    // Update progress
    {
        QMutexLocker stateLocker(getStateMutex());
        if (m_totalDownloads > 0) {
            setDownloadProgress(static_cast<double>(m_completedDownloads) / m_totalDownloads);
        }
    }
    
    // Check if all downloads complete and process queue
    QStringList nextIds;
    {
        QMutexLocker locker(getMutex());
        bool allComplete = m_pendingDownloads.isEmpty();
        bool hasQueueItems = !m_downloadQueue.isEmpty();
        bool canStartMore = m_pendingDownloads.size() < Constants::MAX_CONCURRENT_DOWNLOADS;
        
        if (allComplete) {
            {
                QMutexLocker stateLocker(getStateMutex());
                setIsDownloading(false);
                setDownloadProgress(1.0);
            }
            
            // Запустить все доступные загрузки из очереди
            while (hasQueueItems && m_pendingDownloads.size() < Constants::MAX_CONCURRENT_DOWNLOADS) {
                nextIds.append(m_downloadQueue.takeFirst());
                hasQueueItems = !m_downloadQueue.isEmpty();
            }
        } else if (canStartMore && hasQueueItems) {
            // Запустить следующую загрузку из очереди, если есть место
            while (canStartMore && hasQueueItems && m_pendingDownloads.size() < Constants::MAX_CONCURRENT_DOWNLOADS) {
                nextIds.append(m_downloadQueue.takeFirst());
                hasQueueItems = !m_downloadQueue.isEmpty();
                canStartMore = m_pendingDownloads.size() < Constants::MAX_CONCURRENT_DOWNLOADS;
            }
        }
    }
    
    // Запустить загрузки вне мьютекса (используем Qt::QueuedConnection для асинхронности)
    for (const QString &nextId : nextIds) {
        QTimer::singleShot(0, this, [this, nextId]() {
            downloadImage(nextId);
        });
    }
}

void ImageManager::onDownloadProgress(qint64 bytesReceived, qint64 bytesTotal)
{
    Q_UNUSED(bytesReceived)
    Q_UNUSED(bytesTotal)
    // Could implement per-image progress tracking here
}

void ImageManager::setIsDownloading(bool downloading)
{
    QMutexLocker locker(getStateMutex());
    if (m_isDownloading != downloading) {
        m_isDownloading = downloading;
        locker.unlock();
        emit isDownloadingChanged();
    }
}

void ImageManager::setDownloadProgress(double progress)
{
    QMutexLocker locker(getStateMutex());
    if (qAbs(m_downloadProgress - progress) > 0.001) {
        m_downloadProgress = progress;
        locker.unlock();
        emit downloadProgressChanged();
    }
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
    QMutexLocker locker(getMutex());
    return m_images.size();
}

bool ImageManager::isDownloading() const
{
    QMutexLocker locker(getStateMutex());
    return m_isDownloading;
}

double ImageManager::downloadProgress() const
{
    QMutexLocker locker(getStateMutex());
    return m_downloadProgress;
}

// Методы избранного и истории удалены - теперь используются FavoriteManager и HistoryManager
// Старые методы удалены для соблюдения принципа Single Responsibility

// Save image to file
void ImageManager::saveImageToFile(const QString &imageId, const QString &filePath)
{
    PROFILE_OPERATION_INFO(QString("Save image to file: %1").arg(imageId), Logger::CATEGORY_IMAGE);
    
    // Для сохранения используем исходный URL для получения полноразмерного изображения
    ImageInfo info;
    {
        QMutexLocker locker(getMutex());
        auto it = m_imageIndexMap.find(imageId);
        if (it != m_imageIndexMap.end()) {
            int index = it.value();
            if (index >= 0 && index < m_images.size()) {
                info = m_images.at(index);
            }
        }
    }
    
    if (info.url.isEmpty()) {
        LOG_ERROR(Logger::CATEGORY_IMAGE, QString("Image info not found for %1").arg(imageId));
        emit downloadError(imageId, "Image info not found");
        return;
    }
    
    // Загрузить полноразмерное изображение из сети
    QNetworkRequest request(info.url);
    request.setRawHeader("User-Agent", "PicAPI/1.0");
    
    QNetworkReply *reply = m_networkManager->get(request);
    
    connect(reply, &QNetworkReply::finished, this, [this, imageId, filePath, reply]() {
        if (!reply) {
            return;
        }
        
        // Сохранить данные и ошибку до deleteLater (критично для безопасности)
        QNetworkReply::NetworkError error = reply->error();
        QString errorString = reply->errorString();
        QByteArray data;
        if (error == QNetworkReply::NoError) {
            data = reply->readAll();
        }
        reply->deleteLater();
        
        if (error != QNetworkReply::NoError) {
            LOG_ERROR(Logger::CATEGORY_IMAGE, QString("Save error for image %1: %2").arg(imageId, errorString));
            emit downloadError(imageId, errorString);
            return;
        }
        
        if (data.isEmpty()) {
            LOG_WARNING(Logger::CATEGORY_IMAGE, QString("Empty response when saving image %1").arg(imageId));
            emit downloadError(imageId, "Empty response");
            return;
        }
        
        // Валидация изображения
        if (!validateImageData(data)) {
            LOG_WARNING(Logger::CATEGORY_IMAGE, QString("Invalid image data when saving %1").arg(imageId));
            emit downloadError(imageId, "Invalid image data");
            return;
        }
        
        // Сохранить файл в фоновом потоке
        if (m_resourceManager) {
            m_resourceManager->runInBackground([this, imageId, filePath, data]() {
                PROFILE_OPERATION(QString("Write file: %1").arg(filePath), Logger::CATEGORY_IMAGE);
                
                QFile file(filePath);
                bool success = false;
                QString errorString;
                
                if (file.open(QIODevice::WriteOnly)) {
                    if (file.write(data) == data.size()) {
                        file.close();
                        success = true;
                    } else {
                        errorString = "Failed to write all data";
                    }
                } else {
                    errorString = file.errorString();
                }
                
                // Вернуться в главный поток для эмиссии сигналов
                QTimer::singleShot(0, this, [this, imageId, filePath, success, errorString]() {
                    if (success) {
                        LOG_INFO(Logger::CATEGORY_IMAGE, 
                            QString("Image successfully saved to file: %1 -> %2").arg(imageId, filePath));
                        emit imageSaved(imageId, filePath);
                    } else {
                        LOG_ERROR(Logger::CATEGORY_IMAGE, QString("Cannot write to file for %1: %2").arg(imageId, errorString));
                        emit downloadError(imageId, "Cannot write to file: " + errorString);
                    }
                });
            });
        } else {
            // Fallback на синхронное сохранение
            QFile file(filePath);
            if (file.open(QIODevice::WriteOnly)) {
                file.write(data);
                file.close();
                LOG_INFO(Logger::CATEGORY_IMAGE, 
                    QString("Image successfully saved to file: %1 -> %2").arg(imageId, filePath));
                emit imageSaved(imageId, filePath);
            } else {
                LOG_ERROR(Logger::CATEGORY_IMAGE, QString("Cannot write to file for %1: %2").arg(imageId, file.errorString()));
                emit downloadError(imageId, "Cannot write to file: " + file.errorString());
            }
        }
    });
}

// Cached images metadata persistence
void ImageManager::saveCachedImagesMeta()
{
    QSettings settings;
    QJsonArray array;
    
    QMutexLocker locker(getMutex());
    for (const auto &img : m_images) {
        // Сохраняем только метаданные кэшированных изображений (избранные)
        if (!isImageCached(img.id)) continue;
        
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
    locker.unlock();
    
    settings.setValue("cachedImagesMeta", QJsonDocument(array).toJson(QJsonDocument::Compact));
}

void ImageManager::loadCachedImages()
{
    QSettings settings;
    QByteArray data = settings.value("cachedImagesMeta").toByteArray();
    if (data.isEmpty()) return;
    
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isArray()) return;
    
    QJsonArray array = doc.array();
    
    QMutexLocker locker(getMutex());
    for (const auto &val : array) {
        QJsonObject obj = val.toObject();
        
        QString id = obj["id"].toString();
        
        // Проверяем что файл кэша существует
        if (!m_cacheManager || !m_cacheManager->isCached(id)) continue;
        
        ImageInfo info;
        info.id = id;
        info.url = obj["url"].toString();
        info.sourceApi = obj["sourceApi"].toString();
        info.tag = obj["tag"].toString();
        info.isGif = obj["isGif"].toBool();
        info.isNsfw = obj["isNsfw"].toBool();
        info.width = obj["width"].toInt();
        info.height = obj["height"].toInt();
        info.timestamp = obj["timestamp"].toVariant().toLongLong();
        info.isFavorite = m_favoriteManager ? m_favoriteManager->isFavorite(id) : false;
        
        // Восстанавливаем теги
        QJsonArray tagsArray = obj["tags"].toArray();
        for (const auto &tagVal : tagsArray) {
            info.tags.append(tagVal.toString());
        }
        
        // Вычисляем и кэшируем хэш URL
        QByteArray hash = QCryptographicHash::hash(info.url.toUtf8(), QCryptographicHash::Sha256);
        QString hashStr = QString(hash.toHex());
        info.urlHash = hashStr;
        m_urlHashes.insert(hashStr);
        
        int newIndex = m_images.size();
        m_images.append(info);
        m_imageIndexMap[info.id] = newIndex;
        
        // Разблокируем мьютекс для эмиссии сигнала
        locker.unlock();
        emit imageAdded(info);
        locker.relock();
    }
    locker.unlock();
    
    if (!m_images.isEmpty()) {
        emit totalCountChanged();
        emit cachedCountChanged();
    }
}


void ImageManager::ensureTemporaryCached(const QString &imageId)
{
    if (!m_cacheManager) {
        return;
    }
    
    // Получить информацию об изображении для проверки типа
    ImageInfo info;
    {
        QMutexLocker locker(getMutex());
        auto it = m_imageIndexMap.find(imageId);
        if (it != m_imageIndexMap.end()) {
            int index = it.value();
            if (index >= 0 && index < m_images.size()) {
                info = m_images.at(index);
            }
        }
    }
    
    // Проверить, есть ли уже во временном кэше (проверяем оба варианта)
    if (m_cacheManager && (m_cacheManager->isTemporaryCached(imageId, info.isGif) || 
                           m_cacheManager->isTemporaryCached(imageId, !info.isGif))) {
        return;
    }
    
    // Проверить, не загружается ли уже
    {
        QMutexLocker locker(getMutex());
        // Проверить основные загрузки
        for (const QString &id : m_pendingDownloads.values()) {
            if (id == imageId) {
                return;  // Уже загружается
            }
        }
        // Проверить временные загрузки - они не в m_pendingDownloads, но могут быть активны
        // Просто проверяем, не загружается ли уже этот imageId где-то
        // (детальная проверка временных загрузок сложна, так как у нас нет обратного маппинга)
        if (m_downloadQueue.contains(imageId)) {
            return;  // Уже в очереди
        }
    }
    
    // Запустить загрузку во временный кэш
    downloadToTemporaryCache(imageId);
}

void ImageManager::downloadToTemporaryCache(const QString &imageId)
{
    // Найти информацию об изображении
    ImageInfo info;
    {
        QMutexLocker locker(getMutex());
        auto it = m_imageIndexMap.find(imageId);
        if (it != m_imageIndexMap.end()) {
            int index = it.value();
            if (index >= 0 && index < m_images.size()) {
                info = m_images.at(index);
            }
        }
    }
    
    if (info.url.isEmpty()) {
        return;
    }
    
    // Если уже есть в постоянном кэше (не во временном), скопировать во временный
    // Проверяем напрямую постоянный кэш, а не isCached (который включает временный)
    if (!m_cacheManager) {
        return;
    }
    
    QByteArray cachedData;
    // Сначала проверить миниатюру
    if (m_cacheManager->isThumbnailCached(imageId)) {
        cachedData = m_cacheManager->loadThumbnailFromCache(imageId);
    }
    // Если миниатюры нет, проверить полное изображение
    if (cachedData.isEmpty()) {
        if (m_cacheManager->isCached(imageId)) {
            cachedData = m_cacheManager->loadFromCache(imageId);
        }
    }
    if (!cachedData.isEmpty()) {
        // Сохранить во временный кэш асинхронно с учетом типа изображения
        m_cacheManager->saveToTemporaryCacheAsync(imageId, cachedData, info.isGif);
        // Постоянный кэш уже есть (мы его только что загрузили), не нужно сохранять снова
        return;
    }
    
    // Загрузить из сети
    QNetworkRequest request(info.url);
    request.setRawHeader("User-Agent", "PicAPI/1.0");
    
    // Сохранить isGif для использования в лямбде
    bool isGif = info.isGif;
    
    QNetworkReply *reply = m_networkManager->get(request);
    
    {
        QMutexLocker locker(getMutex());
        // Добавить во временные загрузки (отдельно от основных)
        m_temporaryDownloads.insert(reply);
    }
    
    // Обработчик завершения загрузки для временного кэша
    // Используем прямой connect, чтобы не попасть в onDownloadFinished
    connect(reply, &QNetworkReply::finished, this, [this, imageId, reply, isGif]() {
        if (!reply) {
            return;
        }
        
        // Проверить, что это временная загрузка
        bool isTemporary = false;
        {
            QMutexLocker locker(getMutex());
            isTemporary = m_temporaryDownloads.contains(reply);
            if (isTemporary) {
                m_temporaryDownloads.remove(reply);
            }
        }
        
        if (!isTemporary) {
            // Это не временная загрузка, пусть обработает onDownloadFinished
            // Но все равно нужно удалить reply
            reply->deleteLater();
            return;
        }
        
        // Сохранить данные и ошибку до deleteLater (критично для безопасности)
        QNetworkReply::NetworkError error = reply->error();
        QByteArray data;
        if (error == QNetworkReply::NoError) {
            data = reply->readAll();
        }
        reply->deleteLater();
        
        if (error != QNetworkReply::NoError) {
            // Ошибка загрузки - не критично для временного кэша
            return;
        }
        
        if (data.isEmpty()) {
            return;
        }
        
        // Валидация и сохранение в фоновом потоке
        if (m_resourceManager) {
            QByteArray dataCopy = data;  // Создать копию для использования в лямбде
            m_resourceManager->runInBackground([this, imageId, dataCopy, isGif]() mutable {
                // Валидация изображения (для GIF и обычных изображений)
                bool isValid = validateImageData(dataCopy, isGif);
                
                if (isValid && m_cacheManager) {
                    // Сохранить во временный кэш с учетом типа изображения
                    // Временный кэш используется только для предпросмотра в галерее
                    m_cacheManager->saveToTemporaryCache(imageId, dataCopy, isGif);
                    // НЕ сохраняем в постоянный кэш автоматически - только для избранного или явного запроса
                }
            });
        } else {
            // Fallback на синхронную валидацию
            bool isValid = false;
            if (isGif) {
                isValid = (data.size() > Constants::GIF_HEADER_SIZE && (data.startsWith("GIF87a") || data.startsWith("GIF89a")));
            } else {
                QBuffer buffer(&data);
                buffer.open(QIODevice::ReadOnly);
                QImageReader reader(&buffer);
                isValid = reader.canRead();
            }
            
            if (isValid && m_cacheManager) {
                m_cacheManager->saveToTemporaryCacheAsync(imageId, data, isGif);
            }
        }
    }, Qt::QueuedConnection);
}

void ImageManager::cleanupOldImages()
{
    QMutexLocker locker(getMutex());
    
    // Удалить изображения, которые не в избранном и не в истории
    // и которые старше определенного времени
    qint64 maxAge = Constants::MAX_IMAGE_AGE_MS;
    
    // Найти изображения для удаления (с проверкой возраста)
    // Ограничиваем количество проверяемых элементов за один вызов для снижения нагрузки
    QList<int> indicesToRemove = findImagesToRemove(
        m_images.size(),  // Удалить все подходящие (но ограничено maxCheck)
        true,  // checkAge
        maxAge,
        Constants::MAX_CHECK_PER_CLEANUP
    );
    
    // Удалить старые изображения из кэша
    if (m_cacheManager && !indicesToRemove.isEmpty()) {
        for (int idx : indicesToRemove) {
            if (idx >= 0 && idx < m_images.size()) {
                m_cacheManager->removeFromMemoryCache(m_images.at(idx).id);
            }
        }
    }
    
    // Удалить элементы и обновить индексы
    removeImagesByIndices(indicesToRemove);
    
    if (!indicesToRemove.isEmpty()) {
        emit totalCountChanged();
    }
}

// Вспомогательные методы для очистки памяти (устранение дублирования кода)

bool ImageManager::shouldRemoveImage(const ImageInfo &img, bool checkAge, qint64 maxAge, qint64 currentTime) const
{
        // Не удалять избранные
    if (m_favoriteManager && m_favoriteManager->isFavorite(img.id)) {
        return false;
        }
        
        // Не удалять из истории
    if (m_historyManager && m_historyManager->getHistoryIds().contains(img.id)) {
        return false;
    }
    
    // Проверить возраст изображения, если требуется
    if (checkAge && maxAge > 0 && currentTime > 0) {
        if (currentTime - img.timestamp <= maxAge) {
            return false;
        }
    }
    
    return true;
}

QList<int> ImageManager::findImagesToRemove(int removeCount, bool checkAge, qint64 maxAge, int maxCheck) const
{
    QList<int> indicesToRemove;
    QSet<int> indicesToRemoveSet;  // Для O(1) проверки вместо O(n) contains()
    
    qint64 currentTime = checkAge ? QDateTime::currentMSecsSinceEpoch() : 0;
    int checked = 0;
    int checkLimit = (maxCheck > 0) ? maxCheck : m_images.size();
    
    // Сначала пытаемся удалить изображения, которые не важны (не в избранном, не в истории)
    for (int i = 0; i < m_images.size() && indicesToRemove.size() < removeCount && checked < checkLimit; ++i) {
        const ImageInfo &img = m_images.at(i);
        
        // Пропустить, если требуется проверка кэша и изображение не в кэше
        if (checkAge && m_cacheManager && !m_cacheManager->isCached(img.id)) {
            continue;
        }
        
        ++checked;
        
        // Проверить, нужно ли удалять это изображение
        if (shouldRemoveImage(img, checkAge, maxAge, currentTime)) {
            indicesToRemove.append(i);
            indicesToRemoveSet.insert(i);
        }
    }
    
    // Если не набрали достаточно и не проверяем возраст, удаляем самые старые (первые в списке)
    if (!checkAge && indicesToRemove.size() < removeCount) {
        for (int i = 0; i < m_images.size() && indicesToRemove.size() < removeCount; ++i) {
            if (!indicesToRemoveSet.contains(i)) {
                indicesToRemove.append(i);
                indicesToRemoveSet.insert(i);
            }
        }
    }
    
    // Удалить в обратном порядке, чтобы индексы не сдвигались
    std::sort(indicesToRemove.begin(), indicesToRemove.end());
    std::reverse(indicesToRemove.begin(), indicesToRemove.end());
    
    return indicesToRemove;
}

void ImageManager::removeImagesByIndices(const QList<int> &indicesToRemove)
{
    if (indicesToRemove.isEmpty()) {
        return;
    }
    
    // Удалить элементы и обновить индексы инкрементально
    for (int idx : indicesToRemove) {
        if (idx >= 0 && idx < m_images.size()) {
            const ImageInfo &img = m_images.at(idx);
            // Использовать кэшированный хэш вместо пересчета
                QString oldHashStr = img.urlHash.isEmpty() 
                    ? QString(QCryptographicHash::hash(img.url.toUtf8(), QCryptographicHash::Sha256).toHex())
                    : img.urlHash;
                m_urlHashes.remove(oldHashStr);
            m_imageIndexMap.remove(img.id);
            m_images.removeAt(idx);
        }
    }
    
    // Обновить индексы инкрементально только для элементов после удаленных позиций
    // Найти минимальный удаленный индекс
    int minRemovedIndex = indicesToRemove.last();  // Последний в отсортированном списке = минимальный
    
    // Обновить индексы только для элементов, начиная с минимального удаленного индекса
    for (int i = minRemovedIndex; i < m_images.size(); ++i) {
            m_imageIndexMap[m_images.at(i).id] = i;
    }
}

