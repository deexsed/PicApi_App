#include "ImageManager.h"
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QCryptographicHash>
#include <QMutexLocker>
#include <QImageReader>
#include <QBuffer>
#include <QSettings>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>

ImageManager::ImageManager(QObject *parent)
    : QObject(parent)
    , m_networkManager(std::make_unique<QNetworkAccessManager>(this))
    , m_cachedImages(100)  // Cache up to 100 images in memory (by count)
    , m_cleanupTimer(new QTimer(this))
{
    connect(m_networkManager.get(), &QNetworkAccessManager::finished,
            this, &ImageManager::onDownloadFinished);
    
    // Настроить таймер для периодической очистки старых изображений
    m_cleanupTimer->setInterval(5 * 60 * 1000);  // Каждые 5 минут
    m_cleanupTimer->setSingleShot(false);
    connect(m_cleanupTimer, &QTimer::timeout, this, &ImageManager::cleanupOldImages);
    m_cleanupTimer->start();
    
    loadFavorites();
    loadHistory();
    loadCachedImages();  // Загрузить метаданные кэшированных изображений при старте
}

void ImageManager::addImage(const ImageInfo &info)
{
    QMutexLocker locker(&m_mutex);
    
    // Check for duplicates (mutex already locked)
    QByteArray hash = QCryptographicHash::hash(info.url.toUtf8(), QCryptographicHash::Sha256);
    QString hashStr = QString(hash.toHex());
    if (m_urlHashes.contains(hashStr)) {
        return;
    }
    
    // Add URL hash for duplicate detection
    m_urlHashes.insert(hashStr);
    
    m_images.append(info);
    
    // Ограничить количество изображений в памяти
    if (m_images.size() > MAX_IMAGES_IN_MEMORY) {
        // Удалить самые старые изображения (первые в списке)
        int removeCount = m_images.size() - MAX_IMAGES_IN_MEMORY;
        for (int i = 0; i < removeCount; ++i) {
            const ImageInfo &oldInfo = m_images.at(i);
            // Удалить хэш URL
            QByteArray oldHash = QCryptographicHash::hash(oldInfo.url.toUtf8(), QCryptographicHash::Sha256);
            m_urlHashes.remove(QString(oldHash.toHex()));
        }
        m_images.remove(0, removeCount);
    }
    
    locker.unlock();
    
    emit totalCountChanged();
    emit imageAdded(info);
    
    // NOTE: Не кэшируем автоматически - изображения показываются по URL
    // Кэширование происходит только при добавлении в избранное или явном сохранении
}

bool ImageManager::isDuplicate(const QString &url) const
{
    QMutexLocker locker(&m_mutex);
    QByteArray hash = QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha256);
    return m_urlHashes.contains(QString(hash.toHex()));
}

void ImageManager::downloadImage(const QString &imageId)
{
    // Find the image info
    ImageInfo info;
    {
        QMutexLocker locker(&m_mutex);
        for (const auto &img : m_images) {
            if (img.id == imageId) {
                info = img;
                break;
            }
        }
    }
    
    if (info.url.isEmpty()) return;
    
    // Check if already cached
    if (isImageCached(imageId)) {
        emit imageCached(imageId);
        return;
    }
    
    // Check if already downloading
    for (const QString &id : m_pendingDownloads.values()) {
        if (id == imageId) return;
    }
    
    // Check if already in queue
    QMutexLocker locker(&m_mutex);
    if (m_downloadQueue.contains(imageId)) {
        return;
    }
    
    // Если достигнут лимит одновременных загрузок, добавить в очередь
    if (m_pendingDownloads.size() >= MAX_CONCURRENT_DOWNLOADS) {
        m_downloadQueue.append(imageId);
        locker.unlock();
        return;
    }
    locker.unlock();
    
    // Start download
    QNetworkRequest request(info.url);
    request.setRawHeader("User-Agent", "PicAPI/1.0");
    
    QNetworkReply *reply = m_networkManager->get(request);
    {
        QMutexLocker locker(&m_mutex);
        m_pendingDownloads.insert(reply, imageId);
    }
    
    connect(reply, &QNetworkReply::downloadProgress,
            this, &ImageManager::onDownloadProgress);
    
    if (!m_isDownloading) {
        ++m_totalDownloads;
        setIsDownloading(true);
    }
}

void ImageManager::downloadAllPending()
{
    m_completedDownloads = 0;
    m_totalDownloads = 0;
    
    QMutexLocker locker(&m_mutex);
    m_downloadQueue.clear();
    
    for (const auto &img : m_images) {
        if (!isImageCached(img.id)) {
            ++m_totalDownloads;
            // Добавить в очередь вместо немедленной загрузки
            if (!m_downloadQueue.contains(img.id)) {
                m_downloadQueue.append(img.id);
            }
        }
    }
    locker.unlock();
    
    if (m_totalDownloads == 0) return;
    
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

void ImageManager::clearCache()
{
    QMutexLocker locker(&m_mutex);
    m_cachedImages.clear();
    m_imageSizes.clear();
    m_memoryCacheSize = 0;
    locker.unlock();
    
    // Also clear disk cache
    QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/images";
    QDir dir(cacheDir);
    if (dir.exists()) {
        dir.removeRecursively();
        dir.mkpath(".");
    }
    
    // Очистить метаданные кэшированных изображений
    QSettings settings;
    settings.remove("cachedImagesMeta");
    
    emit cachedCountChanged();
}

void ImageManager::clearAllImages()
{
    QMutexLocker locker(&m_mutex);
    m_images.clear();
    m_urlHashes.clear();
    m_cachedImages.clear();
    
    locker.unlock();
    
    // Очистить метаданные кэшированных изображений
    QSettings settings;
    settings.remove("cachedImagesMeta");
    
    emit totalCountChanged();
    emit cachedCountChanged();
    emit imagesCleared();
}

bool ImageManager::isImageCached(const QString &imageId) const
{
    // Check memory cache
    if (m_cachedImages.contains(imageId)) {
        return true;
    }
    
    // Check disk cache
    QString path = getCachePath(imageId);
    return QFile::exists(path);
}

double ImageManager::getCacheSizeMB() const
{
    QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/images";
    QDir dir(cacheDir);
    
    if (!dir.exists()) {
        return 0.0;
    }
    
    qint64 totalSize = 0;
    QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
    
    for (const QFileInfo &fileInfo : files) {
        totalSize += fileInfo.size();
    }
    
    // Convert bytes to megabytes
    return static_cast<double>(totalSize) / (1024.0 * 1024.0);
}

QString ImageManager::getLocalPath(const QString &imageId) const
{
    return getCachePath(imageId);
}

QVariantMap ImageManager::getImageInfo(const QString &imageId) const
{
    QVariantMap result;
    QMutexLocker locker(&m_mutex);
    
    for (const auto &img : m_images) {
        if (img.id == imageId) {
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
            break;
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
    // Check memory cache first
    QByteArray *cached = m_cachedImages.object(imageId);
    if (cached) {
        return *cached;
    }
    
    // Load from disk cache
    return loadFromCache(imageId);
}

void ImageManager::onDownloadFinished(QNetworkReply *reply)
{
    reply->deleteLater();
    
    auto it = m_pendingDownloads.find(reply);
    if (it == m_pendingDownloads.end()) return;
    
    QString imageId = it.value();
    m_pendingDownloads.erase(it);
    
    ++m_completedDownloads;
    
    if (reply->error() != QNetworkReply::NoError) {
        emit downloadError(imageId, reply->errorString());
    } else {
        QByteArray data = reply->readAll();
        
        // Validate image data
        QBuffer buffer(&data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer);
        
        if (reader.canRead()) {
            // Save to cache
            if (saveToCache(imageId, data)) {
                // Track size before adding
                QMutexLocker locker(&m_mutex);
                
                // Enforce memory limits before adding (mutex already locked)
                qint64 dataSize = data.size();
                
                // Проверить, не превысит ли добавление лимит
                if (m_memoryCacheSize + dataSize > MAX_MEMORY_CACHE_SIZE) {
                    // Удалить старые изображения до освобождения места
                    while (m_memoryCacheSize + dataSize > MAX_MEMORY_CACHE_SIZE && !m_imageSizes.isEmpty()) {
                        QString oldestId = m_imageSizes.firstKey();
                        qint64 oldSize = m_imageSizes.value(oldestId, 0);
                        m_cachedImages.remove(oldestId);
                        m_imageSizes.remove(oldestId);
                        m_memoryCacheSize -= oldSize;
                    }
                }
                
                // Enforce memory limits (mutex already locked)
                enforceMemoryLimits();
                
                // Also keep in memory cache
                QByteArray *imageData = new QByteArray(data);
                m_cachedImages.insert(imageId, imageData);
                
                // Track size
                m_imageSizes[imageId] = dataSize;
                m_memoryCacheSize += dataSize;
                locker.unlock();
                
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
    if (m_totalDownloads > 0) {
        setDownloadProgress(static_cast<double>(m_completedDownloads) / m_totalDownloads);
    }
    
    // Check if all downloads complete
    if (m_pendingDownloads.isEmpty()) {
        setIsDownloading(false);
        setDownloadProgress(1.0);
        
        // Запустить следующую загрузку из очереди
        QMutexLocker locker(&m_mutex);
        if (!m_downloadQueue.isEmpty()) {
            QString nextId = m_downloadQueue.takeFirst();
            locker.unlock();
            downloadImage(nextId);
        }
    } else {
        // Запустить следующую загрузку из очереди, если есть место
        QMutexLocker locker(&m_mutex);
        if (m_pendingDownloads.size() < MAX_CONCURRENT_DOWNLOADS && !m_downloadQueue.isEmpty()) {
            QString nextId = m_downloadQueue.takeFirst();
            locker.unlock();
            downloadImage(nextId);
        }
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
    QMutexLocker locker(&m_stateMutex);
    if (m_isDownloading != downloading) {
        m_isDownloading = downloading;
        locker.unlock();
        emit isDownloadingChanged();
    }
}

void ImageManager::setDownloadProgress(double progress)
{
    QMutexLocker locker(&m_stateMutex);
    if (qAbs(m_downloadProgress - progress) > 0.001) {
        m_downloadProgress = progress;
        locker.unlock();
        emit downloadProgressChanged();
    }
}

int ImageManager::cachedCount() const
{
    QMutexLocker locker(&m_mutex);
    return m_cachedImages.count();
}

int ImageManager::totalCount() const
{
    QMutexLocker locker(&m_mutex);
    return m_images.size();
}

bool ImageManager::isDownloading() const
{
    QMutexLocker locker(&m_stateMutex);
    return m_isDownloading;
}

double ImageManager::downloadProgress() const
{
    QMutexLocker locker(&m_stateMutex);
    return m_downloadProgress;
}

bool ImageManager::saveToCache(const QString &imageId, const QByteArray &data)
{
    QString path = getCachePath(imageId);
    QDir().mkpath(QFileInfo(path).absolutePath());
    
    QFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(data);
        file.close();
        return true;
    }
    return false;
}

QByteArray ImageManager::loadFromCache(const QString &imageId) const
{
    QString path = getCachePath(imageId);
    QFile file(path);
    
    if (file.open(QIODevice::ReadOnly)) {
        return file.readAll();
    }
    
    return QByteArray();
}

QString ImageManager::getCachePath(const QString &imageId) const
{
    QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    return QString("%1/images/%2").arg(cacheDir, imageId);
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
    
    // Update the image info
    QMutexLocker locker(&m_mutex);
    for (auto &img : m_images) {
        if (img.id == imageId) {
            img.isFavorite = nowFavorite;
            break;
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
    
    // Update timestamp
    QMutexLocker locker(&m_mutex);
    for (auto &img : m_images) {
        if (img.id == imageId) {
            img.timestamp = QDateTime::currentMSecsSinceEpoch();
            break;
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
    
    QMutexLocker locker(&m_mutex);
    for (const auto &val : array) {
        QJsonObject obj = val.toObject();
        QString id = obj["id"].toString();
        
        // Пропускаем если уже есть в списке (например, из кэша избранных)
        bool exists = false;
        for (const auto &img : m_images) {
            if (img.id == id) {
                exists = true;
                break;
            }
        }
        if (exists) continue;
        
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
        
        // Добавляем хэш URL
        QByteArray hash = QCryptographicHash::hash(info.url.toUtf8(), QCryptographicHash::Sha256);
        m_urlHashes.insert(QString(hash.toHex()));
        
        m_images.append(info);
        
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
    
    QMutexLocker locker(&m_mutex);
    for (const QString &id : m_history) {
        for (const auto &img : m_images) {
            if (img.id == id) {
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
                break;
            }
        }
    }
    locker.unlock();
    
    settings.setValue("historyMeta", QJsonDocument(array).toJson(QJsonDocument::Compact));
}

// Save image to file
void ImageManager::saveImageToFile(const QString &imageId, const QString &filePath)
{
    QByteArray data = getImageData(imageId);
    
    if (data.isEmpty()) {
        emit downloadError(imageId, "Image not cached");
        return;
    }
    
    QFile file(filePath);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(data);
        file.close();
        emit imageSaved(imageId, filePath);
    } else {
        emit downloadError(imageId, "Cannot write to file: " + file.errorString());
    }
}

// Cached images metadata persistence
void ImageManager::saveCachedImagesMeta()
{
    QSettings settings;
    QJsonArray array;
    
    QMutexLocker locker(&m_mutex);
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
    
    QMutexLocker locker(&m_mutex);
    for (const auto &val : array) {
        QJsonObject obj = val.toObject();
        
        QString id = obj["id"].toString();
        
        // Проверяем что файл кэша существует
        if (!QFile::exists(getCachePath(id))) continue;
        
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
        
        // Добавляем хэш URL для предотвращения дубликатов
        QByteArray hash = QCryptographicHash::hash(info.url.toUtf8(), QCryptographicHash::Sha256);
        m_urlHashes.insert(QString(hash.toHex()));
        
        m_images.append(info);
        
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

void ImageManager::enforceMemoryLimits()
{
    // NOTE: This method assumes m_mutex is already locked by the caller
    // Если размер кэша превышает лимит, удаляем самые старые изображения
    while (m_memoryCacheSize > MAX_MEMORY_CACHE_SIZE && !m_imageSizes.isEmpty()) {
        // Найти самое старое изображение (первое в списке, которое есть в кэше)
        QString oldestId;
        for (const ImageInfo &img : m_images) {
            if (m_imageSizes.contains(img.id)) {
                oldestId = img.id;
                break;
            }
        }
        
        if (oldestId.isEmpty()) {
            // Если не нашли в списке, удалить первое из m_imageSizes
            oldestId = m_imageSizes.firstKey();
        }
        
        if (!oldestId.isEmpty()) {
            qint64 size = m_imageSizes.value(oldestId, 0);
            m_cachedImages.remove(oldestId);
            m_imageSizes.remove(oldestId);
            m_memoryCacheSize -= size;
        } else {
            break;  // Нечего удалять
        }
    }
}

void ImageManager::cleanupOldImages()
{
    QMutexLocker locker(&m_mutex);
    
    // Удалить изображения, которые не в избранном и не в истории
    // и которые старше определенного времени (например, 24 часа)
    qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
    qint64 maxAge = 24 * 60 * 60 * 1000;  // 24 часа в миллисекундах
    
    QList<QString> toRemove;
    for (auto it = m_imageSizes.begin(); it != m_imageSizes.end(); ++it) {
        const QString &imageId = it.key();
        
        // Не удалять избранные
        if (m_favorites.contains(imageId)) {
            continue;
        }
        
        // Не удалять из истории
        if (m_history.contains(imageId)) {
            continue;
        }
        
        // Проверить возраст изображения
        bool isOld = false;
        for (const ImageInfo &img : m_images) {
            if (img.id == imageId) {
                if (currentTime - img.timestamp > maxAge) {
                    isOld = true;
                }
                break;
            }
        }
        
        if (isOld) {
            toRemove.append(imageId);
        }
    }
    
    // Удалить старые изображения
    for (const QString &imageId : toRemove) {
        qint64 size = m_imageSizes.value(imageId, 0);
        m_cachedImages.remove(imageId);
        m_imageSizes.remove(imageId);
        m_memoryCacheSize -= size;
    }
}

