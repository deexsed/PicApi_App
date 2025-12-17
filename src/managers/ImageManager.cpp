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

ImageManager::ImageManager(QObject *parent)
    : QObject(parent)
    , m_networkManager(std::make_unique<QNetworkAccessManager>(this))
    , m_cachedImages(100)  // Cache up to 100 images in memory
{
    connect(m_networkManager.get(), &QNetworkAccessManager::finished,
            this, &ImageManager::onDownloadFinished);
    
    loadFavorites();
    loadHistory();
}

void ImageManager::addImage(const ImageInfo &info)
{
    // Check for duplicates
    if (isDuplicate(info.url)) {
        return;
    }
    
    QMutexLocker locker(&m_mutex);
    
    // Add URL hash for duplicate detection
    QByteArray hash = QCryptographicHash::hash(info.url.toUtf8(), QCryptographicHash::Sha256);
    m_urlHashes.insert(QString(hash.toHex()));
    
    m_images.append(info);
    emit totalCountChanged();
    emit imageAdded(info);
    
    // Start downloading the image
    locker.unlock();
    downloadImage(info.id);
}

bool ImageManager::isDuplicate(const QString &url) const
{
    QByteArray hash = QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha256);
    QMutexLocker locker(&m_mutex);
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
    
    QNetworkRequest request(info.url);
    request.setRawHeader("User-Agent", "PicAPI/1.0");
    
    QNetworkReply *reply = m_networkManager->get(request);
    m_pendingDownloads.insert(reply, imageId);
    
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
    for (const auto &img : m_images) {
        if (!isImageCached(img.id)) {
            ++m_totalDownloads;
        }
    }
    locker.unlock();
    
    if (m_totalDownloads == 0) return;
    
    setIsDownloading(true);
    
    locker.relock();
    for (const auto &img : m_images) {
        locker.unlock();
        downloadImage(img.id);
        locker.relock();
    }
}

void ImageManager::clearCache()
{
    QMutexLocker locker(&m_mutex);
    m_cachedImages.clear();
    
    // Also clear disk cache
    QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/images";
    QDir dir(cacheDir);
    if (dir.exists()) {
        dir.removeRecursively();
        dir.mkpath(".");
    }
    
    emit cachedCountChanged();
}

void ImageManager::clearAllImages()
{
    QMutexLocker locker(&m_mutex);
    m_images.clear();
    m_urlHashes.clear();
    m_cachedImages.clear();
    
    locker.unlock();
    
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
    if (m_cachedImages.contains(imageId)) {
        return *m_cachedImages.object(imageId);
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
                // Also keep in memory cache
                m_cachedImages.insert(imageId, new QByteArray(data));
                emit cachedCountChanged();
                emit imageCached(imageId);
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
    if (m_isDownloading != downloading) {
        m_isDownloading = downloading;
        emit isDownloadingChanged();
    }
}

void ImageManager::setDownloadProgress(double progress)
{
    if (qAbs(m_downloadProgress - progress) > 0.001) {
        m_downloadProgress = progress;
        emit downloadProgressChanged();
    }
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
}

void ImageManager::saveHistory()
{
    QSettings settings;
    settings.setValue("history", m_history);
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

