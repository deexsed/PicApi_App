#include "ImageManager.h"
#include "CacheManager.h"
#include "LockManager.h"
#include <QStandardPaths>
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
#include <QTimer>
#include <algorithm>

ImageManager::ImageManager(QObject *parent)
    : QObject(parent)
    , m_networkManager(std::make_unique<QNetworkAccessManager>(this))
    , m_cleanupTimer(new QTimer(this))
{
    connect(m_networkManager.get(), &QNetworkAccessManager::finished,
            this, &ImageManager::onDownloadFinished);
    
    // Настроить таймер для периодической очистки старых изображений
    // Увеличено до 10 минут для баланса между очисткой и производительностью
    m_cleanupTimer->setInterval(10 * 60 * 1000);  // Каждые 10 минут
    m_cleanupTimer->setSingleShot(false);
    connect(m_cleanupTimer, &QTimer::timeout, this, &ImageManager::cleanupOldImages);
    m_cleanupTimer->start();
    
    // Принудительная очистка памяти каждые 5 минут
    QTimer *forceCleanupTimer = new QTimer(this);
    forceCleanupTimer->setInterval(5 * 60 * 1000);  // Каждые 5 минут
    forceCleanupTimer->setSingleShot(false);
    connect(forceCleanupTimer, &QTimer::timeout, this, [this]() {
        QMutexLocker locker(getMutex());
        // Очистить старые изображения из списка
        if (m_images.size() > MAX_IMAGES_IN_MEMORY * 0.8) {
            int removeCount = m_images.size() - static_cast<int>(MAX_IMAGES_IN_MEMORY * 0.7);
            if (removeCount > 0) {
                // Удалить самые старые (первые в списке), которые не в избранном
                QList<int> toRemove;
                for (int i = 0; i < m_images.size() && toRemove.size() < removeCount; ++i) {
                    const ImageInfo &img = m_images.at(i);
                    if (!m_favorites.contains(img.id) && !m_history.contains(img.id)) {
                        toRemove.append(i);
                    }
                }
                // Удалить в обратном порядке
                std::sort(toRemove.begin(), toRemove.end());
                std::reverse(toRemove.begin(), toRemove.end());
                for (int idx : toRemove) {
                    const ImageInfo &img = m_images.at(idx);
                    QString hashStr = img.urlHash.isEmpty() 
                        ? QString(QCryptographicHash::hash(img.url.toUtf8(), QCryptographicHash::Sha256).toHex())
                        : img.urlHash;
                    m_urlHashes.remove(hashStr);
                    m_imageIndexMap.remove(img.id);
                    m_images.removeAt(idx);
                }
                // Пересоздать индекс
                m_imageIndexMap.clear();
                for (int i = 0; i < m_images.size(); ++i) {
                    m_imageIndexMap[m_images.at(i).id] = i;
                }
            }
        }
    });
    forceCleanupTimer->start();
    
    loadFavorites();
    loadHistory();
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
    // Начинаем очистку заранее, когда достигли 80% лимита, для более агрессивной экономии памяти
    int cleanupThreshold = static_cast<int>(MAX_IMAGES_IN_MEMORY * 0.8);
    if (m_images.size() > cleanupThreshold) {
        // Удалить самые старые изображения, которые не в избранном и не в истории
        // Удаляем до 70% лимита для более агрессивной экономии памяти
        int targetSize = static_cast<int>(MAX_IMAGES_IN_MEMORY * 0.7);
        int removeCount = m_images.size() - targetSize;
        QList<int> indicesToRemove;
        QSet<int> indicesToRemoveSet;  // Для O(1) проверки вместо O(n) contains()
        
        // Сначала пытаемся удалить изображения, которые не важны (не в избранном, не в истории)
        for (int i = 0; i < m_images.size() && indicesToRemove.size() < removeCount; ++i) {
            const ImageInfo &oldInfo = m_images.at(i);
            // Пропустить избранные и недавно просмотренные
            if (m_favorites.contains(oldInfo.id) || m_history.contains(oldInfo.id)) {
                continue;
            }
            indicesToRemove.append(i);
            indicesToRemoveSet.insert(i);
        }
        
        // Если не набрали достаточно, удаляем самые старые (первые в списке)
        // Используем QSet для быстрой проверки O(1) вместо O(n)
        for (int i = 0; i < m_images.size() && indicesToRemove.size() < removeCount; ++i) {
            if (!indicesToRemoveSet.contains(i)) {
                indicesToRemove.append(i);
                indicesToRemoveSet.insert(i);
            }
        }
        
        // Удалить в обратном порядке, чтобы индексы не сдвигались
        // Сортируем по убыванию (от большего к меньшему)
        std::sort(indicesToRemove.begin(), indicesToRemove.end());
        std::reverse(indicesToRemove.begin(), indicesToRemove.end());
        
        // Обновить индексы инкрементально вместо полного пересоздания
        for (int idx : indicesToRemove) {
            const ImageInfo &oldInfo = m_images.at(idx);
            // Использовать кэшированный хэш вместо пересчета
            QString oldHashStr = oldInfo.urlHash.isEmpty() 
                ? QString(QCryptographicHash::hash(oldInfo.url.toUtf8(), QCryptographicHash::Sha256).toHex())
                : oldInfo.urlHash;
            m_urlHashes.remove(oldHashStr);
            m_imageIndexMap.remove(oldInfo.id);
        }
        
        // Удалить элементы из списка
        for (int idx : indicesToRemove) {
            m_images.removeAt(idx);
        }
        
        // Обновить индексы только для оставшихся элементов (инкрементально)
        // Сместить индексы для элементов после удаленных
        for (int i = 0; i < m_images.size(); ++i) {
            m_imageIndexMap[m_images.at(i).id] = i;
        }
    }
    
    locker.unlock();
    
    emit totalCountChanged();
    emit imageAdded(infoWithHash);
    
    // Автоматически запустить загрузку во временный кэш (асинхронно, не блокирует UI)
    // Это обеспечит быстрое отображение при повторном показе
    // Проверяем, что менеджер кэша установлен перед запуском
    if (m_cacheManager) {
        QTimer::singleShot(0, this, [this, imageId = infoWithHash.id]() {
            if (m_cacheManager) {  // Дополнительная проверка на случай удаления
                ensureTemporaryCached(imageId);
            }
        });
    }
}

bool ImageManager::isDuplicate(const QString &url) const
{
    QMutexLocker locker(getMutex());
    // Вычисляем хэш только один раз
    QByteArray hash = QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha256);
    QString hashStr = QString(hash.toHex());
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
    if (m_pendingDownloads.size() >= MAX_CONCURRENT_DOWNLOADS) {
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
    while (started < MAX_CONCURRENT_DOWNLOADS && !m_downloadQueue.isEmpty()) {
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
        loadCachedImages();
    }
}

void ImageManager::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
    // Сбросить кэш мьютексов при изменении LockManager
    m_cachedMutex = nullptr;
    m_cachedStateMutex = nullptr;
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
    
    // Очистить метаданные кэшированных изображений
    QSettings settings;
    settings.remove("cachedImagesMeta");
    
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

void ImageManager::onDownloadFinished(QNetworkReply *reply)
{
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
        reply->deleteLater();
        return;
    }
    
    reply->deleteLater();
    
    QString imageId = it.value();
    m_pendingDownloads.erase(it);
    
    {
        QMutexLocker stateLocker(getStateMutex());
        ++m_completedDownloads;
    }
    
    if (reply->error() != QNetworkReply::NoError) {
        emit downloadError(imageId, reply->errorString());
    } else {
        QByteArray data = reply->readAll();
        
        // Validate image data
        QBuffer buffer(&data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer);
        
        if (reader.canRead()) {
            // Извлечь размеры изображения
            QSize imageSize = reader.size();
            if (imageSize.isValid() && imageSize.width() > 0 && imageSize.height() > 0) {
                // Обновить размеры в ImageInfo (не const метод, можно изменять)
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
                
                // Сохраняем метаданные после успешного кэширования
                saveCachedImagesMeta();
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
        bool canStartMore = m_pendingDownloads.size() < MAX_CONCURRENT_DOWNLOADS;
        
        if (allComplete) {
            {
                QMutexLocker stateLocker(getStateMutex());
                setIsDownloading(false);
                setDownloadProgress(1.0);
            }
            
            // Запустить все доступные загрузки из очереди
            while (hasQueueItems && m_pendingDownloads.size() < MAX_CONCURRENT_DOWNLOADS) {
                nextIds.append(m_downloadQueue.takeFirst());
                hasQueueItems = !m_downloadQueue.isEmpty();
            }
        } else if (canStartMore && hasQueueItems) {
            // Запустить следующую загрузку из очереди, если есть место
            while (canStartMore && hasQueueItems && m_pendingDownloads.size() < MAX_CONCURRENT_DOWNLOADS) {
                nextIds.append(m_downloadQueue.takeFirst());
                hasQueueItems = !m_downloadQueue.isEmpty();
                canStartMore = m_pendingDownloads.size() < MAX_CONCURRENT_DOWNLOADS;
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

// Favorites implementation
void ImageManager::toggleFavorite(const QString &imageId)
{
    bool nowFavorite = false;
    
    if (m_favorites.contains(imageId)) {
        m_favorites.remove(imageId);
        nowFavorite = false;
    } else {
        m_favorites.insert(imageId);
        nowFavorite = true;
        
        // Кэшировать изображение при добавлении в избранное
        if (!isImageCached(imageId)) {
            downloadImage(imageId);
        }
    }
    
    // Update the image info using index for O(1) lookup
    QMutexLocker locker(getMutex());
    auto it = m_imageIndexMap.find(imageId);
    if (it != m_imageIndexMap.end()) {
        int index = it.value();
        if (index >= 0 && index < m_images.size()) {
            m_images[index].isFavorite = nowFavorite;
        }
    }
    locker.unlock();
    
    saveFavorites();
    saveCachedImagesMeta();  // Сохранить метаданные кэшированных изображений
    emit favoriteToggled(imageId, nowFavorite);
}

bool ImageManager::isFavorite(const QString &imageId) const
{
    return m_favorites.contains(imageId);
}

QStringList ImageManager::getFavoriteIds() const
{
    return m_favorites.values();
}

void ImageManager::loadFavorites()
{
    QSettings settings;
    QStringList favList = settings.value("favorites").toStringList();
    m_favorites = QSet<QString>(favList.begin(), favList.end());
}

void ImageManager::saveFavorites()
{
    QSettings settings;
    settings.setValue("favorites", QStringList(m_favorites.begin(), m_favorites.end()));
}

// History implementation
void ImageManager::addToHistory(const QString &imageId)
{
    // Remove if already exists (to move to front)
    m_history.removeAll(imageId);
    
    // Add to front
    m_history.prepend(imageId);
    
    // Limit history size
    while (m_history.size() > MAX_HISTORY_SIZE) {
        m_history.removeLast();
    }
    
    // Update timestamp using index for O(1) lookup
    QMutexLocker locker(getMutex());
    auto it = m_imageIndexMap.find(imageId);
    if (it != m_imageIndexMap.end()) {
        int index = it.value();
        if (index >= 0 && index < m_images.size()) {
            m_images[index].timestamp = QDateTime::currentMSecsSinceEpoch();
        }
    }
    locker.unlock();
    
    saveHistory();
    emit historyChanged();
}

QStringList ImageManager::getHistoryIds() const
{
    return m_history;
}

void ImageManager::clearHistory()
{
    m_history.clear();
    saveHistory();
    emit historyChanged();
}

void ImageManager::loadHistory()
{
    QSettings settings;
    m_history = settings.value("history").toStringList();
    
    // Загружаем метаданные изображений из истории
    QByteArray data = settings.value("historyMeta").toByteArray();
    if (data.isEmpty()) return;
    
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isArray()) return;
    
    QJsonArray array = doc.array();
    
    QMutexLocker locker(getMutex());
    for (const auto &val : array) {
        QJsonObject obj = val.toObject();
        QString id = obj["id"].toString();
        
        // Пропускаем если уже есть в списке (используем индекс для O(1) проверки)
        if (m_imageIndexMap.contains(id)) {
            continue;
        }
        
        // Пропускаем если нет в истории
        if (!m_history.contains(id)) continue;
        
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
        info.isFavorite = m_favorites.contains(id);
        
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
        
        locker.unlock();
        emit imageAdded(info);
        locker.relock();
    }
}

void ImageManager::saveHistory()
{
    QSettings settings;
    settings.setValue("history", m_history);
    
    // Сохраняем метаданные изображений из истории
    QJsonArray array;
    
    QMutexLocker locker(getMutex());
    for (const QString &id : m_history) {
        // Используем индекс для O(1) поиска вместо O(n)
        auto it = m_imageIndexMap.find(id);
        if (it != m_imageIndexMap.end()) {
            int index = it.value();
            if (index >= 0 && index < m_images.size()) {
                const ImageInfo &img = m_images.at(index);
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
    }
    locker.unlock();
    
    settings.setValue("historyMeta", QJsonDocument(array).toJson(QJsonDocument::Compact));
}

// Save image to file
void ImageManager::saveImageToFile(const QString &imageId, const QString &filePath)
{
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
        emit downloadError(imageId, "Image info not found");
        return;
    }
    
    // Загрузить полноразмерное изображение из сети
    QNetworkRequest request(info.url);
    request.setRawHeader("User-Agent", "PicAPI/1.0");
    
    QNetworkReply *reply = m_networkManager->get(request);
    
    connect(reply, &QNetworkReply::finished, this, [this, imageId, filePath, reply]() {
        // Сохранить данные и ошибку до deleteLater
        QNetworkReply::NetworkError error = reply->error();
        QString errorString = reply->errorString();
        QByteArray data;
        if (error == QNetworkReply::NoError) {
            data = reply->readAll();
        }
        reply->deleteLater();
        
        if (error != QNetworkReply::NoError) {
            emit downloadError(imageId, errorString);
            return;
        }
        
        if (data.isEmpty()) {
            emit downloadError(imageId, "Empty response");
            return;
        }
        
        // Валидация изображения
        QBuffer buffer(&data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer);
        
        if (!reader.canRead()) {
            emit downloadError(imageId, "Invalid image data");
            return;
        }
        
        // Сохранить файл
        QFile file(filePath);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(data);
            file.close();
            emit imageSaved(imageId, filePath);
        } else {
            emit downloadError(imageId, "Cannot write to file: " + file.errorString());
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
        info.isFavorite = m_favorites.contains(id);
        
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
            return;
        }
        
        // Сохранить данные и ошибку до deleteLater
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
        
        // Для GIF сохраняем как есть, для обычных изображений валидируем
        bool isValid = false;
        if (isGif) {
            // Для GIF проверяем заголовок файла
            isValid = (data.size() > 6 && (data.startsWith("GIF87a") || data.startsWith("GIF89a")));
        } else {
            // Валидация обычного изображения
            QBuffer buffer(&data);
            buffer.open(QIODevice::ReadOnly);
            QImageReader reader(&buffer);
            isValid = reader.canRead();
        }
        
        if (isValid && m_cacheManager) {
            // Сохранить во временный кэш асинхронно с учетом типа изображения
            // Временный кэш используется только для предпросмотра в галерее
            m_cacheManager->saveToTemporaryCacheAsync(imageId, data, isGif);
            // НЕ сохраняем в постоянный кэш автоматически - только для избранного или явного запроса
        }
    }, Qt::QueuedConnection);
}

void ImageManager::cleanupOldImages()
{
    QMutexLocker locker(getMutex());
    
    // Удалить изображения, которые не в избранном и не в истории
    // и которые старше определенного времени (например, 24 часа)
    qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
    qint64 maxAge = 24 * 60 * 60 * 1000;  // 24 часа в миллисекундах
    
    QList<QString> toRemove;
    // Ограничиваем количество проверяемых элементов за один вызов для снижения нагрузки
    const int MAX_CHECK_PER_CLEANUP = 300;  // Максимум проверок за один вызов (уменьшено с 500 для экономии ОЗУ)
    int checked = 0;
    
    for (int i = 0; i < m_images.size() && checked < MAX_CHECK_PER_CLEANUP; ++i) {
        const ImageInfo &img = m_images.at(i);
        const QString &imageId = img.id;
        
        // Пропустить, если нет в кэше (не загружено)
        if (!m_cacheManager || !m_cacheManager->isCached(imageId)) {
            continue;
        }
        
        ++checked;
        
        // Не удалять избранные
        if (m_favorites.contains(imageId)) {
            continue;
        }
        
        // Не удалять из истории
        if (m_history.contains(imageId)) {
            continue;
        }
        
        // Проверить возраст изображения
        if (currentTime - img.timestamp > maxAge) {
            toRemove.append(imageId);
        }
    }
    
    // Удалить старые изображения из кэша
    if (m_cacheManager) {
        for (const QString &imageId : toRemove) {
            m_cacheManager->removeFromMemoryCache(imageId);
        }
    }
    
    // Также удалить из m_images и обновить индекс
    for (const QString &imageId : toRemove) {
        auto indexIt = m_imageIndexMap.find(imageId);
        if (indexIt != m_imageIndexMap.end()) {
            int index = indexIt.value();
            if (index >= 0 && index < m_images.size()) {
                const ImageInfo &img = m_images.at(index);
                QString oldHashStr = img.urlHash.isEmpty() 
                    ? QString(QCryptographicHash::hash(img.url.toUtf8(), QCryptographicHash::Sha256).toHex())
                    : img.urlHash;
                m_urlHashes.remove(oldHashStr);
                m_images.removeAt(index);
            }
        }
    }
    
    // Пересоздать индекс после удаления элементов
    if (!toRemove.isEmpty()) {
        m_imageIndexMap.clear();
        for (int i = 0; i < m_images.size(); ++i) {
            m_imageIndexMap[m_images.at(i).id] = i;
        }
        emit totalCountChanged();
    }
}

