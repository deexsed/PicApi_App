#include "ImageManager.h"
#include "CacheManager.h"
#include "LockManager.h"
#include "ResourceManager.h"
#include "FavoriteManager.h"
#include "HistoryManager.h"
#include "ImageDownloader.h"
#include "ImageCollection.h"
#include "ImageCleanupStrategy.h"
#include "ImageMetadataPersistence.h"
#include "ImageQueueManager.h"
#include "../core/Logger.h"
#include "../core/Profiler.h"
#include <QFileInfo>
#include <QTimer>
#include <QSettings>
#include <QDateTime>
#include <algorithm>
#include <optional>

ImageManager::ImageManager(QObject *parent)
    : IImageManager(parent)
    , m_collection(new ImageCollection(this))
    , m_cleanupStrategy(new ImageCleanupStrategy(this))
    , m_metadataPersistence(new ImageMetadataPersistence(this))
    , m_queueManager(new ImageQueueManager(this))
    , m_cleanupTimer(new QTimer(this))
{
    connect(m_collection, &ImageCollection::countChanged, this, &ImageManager::totalCountChanged);
    m_cleanupTimer->setInterval(Constants::IMAGE_CLEANUP_INTERVAL_MS);
    m_cleanupTimer->setSingleShot(false);
    connect(m_cleanupTimer, &QTimer::timeout, this, [this]() {
        cleanupOldImages();
        performCleanupIfNeeded();
    });
    m_cleanupTimer->start();
    
}

void ImageManager::addImage(const ImageInfo &info)
{
    if (rememberImageMetadata(info)) {
        emit imageAdded(info);
    }
}

bool ImageManager::rememberImageMetadata(const ImageInfo &info)
{
    if (!m_collection || !m_collection->addImage(info)) {
        return false;
    }
    performCleanupIfNeeded();
    return true;
}


void ImageManager::downloadImage(const QString &imageId)
{
    if (!m_imageDownloader || !m_collection) {
        qCWarning(logImage) << "ImageDownloader or ImageCollection not set";
        return;
    }
    
    const ImageInfo *info = m_collection->findImage(imageId);
    if (!info || info->url.isEmpty()) {
        return;
    }
    
    if (isImageCached(imageId)) {
        emit imageCached(imageId);
        return;
    }
    
    if (m_queueManager && m_queueManager->contains(imageId)) {
        return;
    }
    
    if (m_imageDownloader->isDownloading() && 
        m_imageDownloader->downloadProgress() < 1.0) {
        if (m_queueManager) {
            m_queueManager->enqueue(imageId);
        }
        return;
    }
    
    m_imageDownloader->downloadImage(imageId, info->url, info->isGif);
    
    processDownloadQueue();
}

void ImageManager::downloadAllPending()
{
    if (!m_imageDownloader || !m_collection || !m_queueManager) {
        qCWarning(logImage) << "Required components not set";
        return;
    }
    
    m_queueManager->clear();
    
    QList<ImageInfo> allImages = m_collection->getAllImages();
    for (const auto &img : allImages) {
        if (!isImageCached(img.id)) {
            m_queueManager->enqueue(img.id);
        }
    }
    
    processDownloadQueue();
}

void ImageManager::setCacheManager(CacheManager *cacheManager)
{
    if (m_cacheManager) {
        disconnect(m_cacheManager, &CacheManager::cacheCleared, this, nullptr);
        disconnect(m_cacheManager, &CacheManager::temporaryGifCacheAboutToBeCleared, this, nullptr);
        disconnect(m_cacheManager, &CacheManager::temporaryGifCacheCleared, this, nullptr);
        m_pendingGifCacheCleanups = 0;
    }
    m_cacheManager = cacheManager;
    if (m_cacheManager) {
        connect(m_cacheManager, &CacheManager::cacheCleared, this, [this] {
            QMutexLocker locker(&m_previewMutex);
            m_recentPreviews.clear();
        });
        connect(m_cacheManager, &CacheManager::temporaryGifCacheCleared, this, [this] {
            if (m_pendingGifCacheCleanups > 0)
                --m_pendingGifCacheCleanups;
        });
        connect(m_cacheManager, &CacheManager::temporaryGifCacheAboutToBeCleared, this, [this] {
            ++m_pendingGifCacheCleanups;
            QStringList invalidated;
            {
                QMutexLocker locker(&m_previewMutex);
                m_recentPreviews.clear();
                for (auto it = m_previews.begin(); it != m_previews.end(); ++it) {
                    const auto &preview = it->result;
                    if (preview.animated && preview.source.isLocalFile()) {
                        it->result = {};
                        it->finished = false;
                        invalidated.append(it.key());
                    }
                }
            }
            for (const auto &id : invalidated)
                emit previewFinished(id, {}, false, false);
        });
    }
}

void ImageManager::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
    
    if (m_collection) {
        m_collection->setLockManager(lockManager);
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

void ImageManager::setImageDownloader(ImageDownloader *downloader)
{
    if (m_imageDownloader == downloader) {
        return;
    }
    
    if (m_imageDownloader) {
        disconnect(m_imageDownloader, &ImageDownloader::imageDownloaded, this, nullptr);
        disconnect(m_imageDownloader, &ImageDownloader::downloadError, this, nullptr);
        disconnect(m_imageDownloader, &ImageDownloader::imageSaved, this, nullptr);
        disconnect(m_imageDownloader, &ImageDownloader::exportFailed, this, nullptr);
        disconnect(m_imageDownloader, &ImageDownloader::previewFinished, this, nullptr);
        disconnect(m_imageDownloader, &ImageDownloader::isDownloadingChanged, this, nullptr);
        disconnect(m_imageDownloader, &ImageDownloader::downloadProgressChanged, this, nullptr);
    }
    
    m_imageDownloader = downloader;
    
    if (m_queueManager) {
        m_queueManager->setImageDownloader(downloader);
    }
    
    if (m_imageDownloader) {
        connect(m_imageDownloader, &ImageDownloader::imageDownloaded,
                this, &ImageManager::onImageDownloaded, Qt::QueuedConnection);
        connect(m_imageDownloader, &ImageDownloader::downloadError,
                this, &ImageManager::onDownloadError, Qt::QueuedConnection);
        connect(m_imageDownloader, &ImageDownloader::imageSaved,
                this, &ImageManager::onImageSaved, Qt::QueuedConnection);
        connect(m_imageDownloader, &ImageDownloader::exportFailed,
                this, &ImageManager::exportFailed);
        connect(m_imageDownloader, &ImageDownloader::previewFinished,
                this, &ImageManager::onPreviewFinished);
        connect(m_imageDownloader, &ImageDownloader::isDownloadingChanged,
                this, &ImageManager::isDownloadingChanged, Qt::QueuedConnection);
        connect(m_imageDownloader, &ImageDownloader::downloadProgressChanged,
                this, &ImageManager::downloadProgressChanged, Qt::QueuedConnection);
    }
}

void ImageManager::clearCache()
{
    if (m_cacheManager) {
        m_cacheManager->clearAllCacheAsync();
    }
    
    QSettings settings;
    settings.remove("cachedImagesMeta");
    
    emit cachedCountChanged();
}

void ImageManager::clearMemoryCache()
{
    if (m_cacheManager) {
        m_cacheManager->clearMemoryCacheAsync();
    }
    
    emit cachedCountChanged();
}

void ImageManager::clearTemporaryCache()
{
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
    if (m_queueManager) {
        m_queueManager->clear();
    }
    
    if (m_metadataPersistence) {
        m_metadataPersistence->clearMetadata();
    }
    
    emit totalCountChanged();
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
    const auto path = CacheManager::temporaryGifUrl(imageId).toLocalFile();
    return QFileInfo(path).size() > 0 ? path : QString{};
}

QVariantMap ImageManager::getImageMetadata(const QString &imageId) const
{
    const auto *image = m_collection ? m_collection->findImage(imageId) : nullptr;
    if (!image)
        return {};

    auto metadata = image->toVariantMap();
    metadata[QStringLiteral("isFavorite")] = m_favoriteManager && m_favoriteManager->isFavorite(imageId);
    return metadata;
}

QVariantMap ImageManager::getImageInfo(const QString &imageId) const
{
    auto result = getImageMetadata(imageId);
    if (!result.isEmpty()) {
        result[QStringLiteral("localPath")] = getLocalPath(imageId);
        result[QStringLiteral("isCached")] = isImageCached(imageId);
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
    const Profiler profile([&] { return QString("Get image data: %1").arg(imageId); });
    
    if (!m_cacheManager) {
        return QByteArray();
    }
    
    return m_cacheManager->loadPreviewData(imageId);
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


void ImageManager::onImageDownloaded(const QString &imageId, const QByteArray &data, int width, int height)
{
    Q_UNUSED(data)
    if (width > 0 && height > 0 && m_collection) {
        m_collection->updateDimensions(imageId, width, height);
        m_collection->updateTimestamp(imageId, QDateTime::currentMSecsSinceEpoch());
    }
    
    qCDebug(logImage).noquote() << QString("Image successfully cached: %1 (%2x%3, %4 bytes)").arg(imageId).arg(width).arg(height).arg(data.size());
    emit cachedCountChanged();
    emit imageCached(imageId);
    
    processDownloadQueue();
}

void ImageManager::onDownloadError(const QString &imageId, const QString &error)
{
    emit downloadError(imageId, error);
    
    processDownloadQueue();
}

void ImageManager::onImageSaved(const QString &imageId, const QString &filePath)
{
    emit imageSaved(imageId, filePath);
}

void ImageManager::onPreviewFinished(const QString &imageId, const ImagePreview &preview)
{
    const bool unavailable = preview.animated && preview.source.isLocalFile()
        && (m_pendingGifCacheCleanups > 0 || !QFileInfo::exists(preview.source.toLocalFile()));
    const ImagePreview result = unavailable ? ImagePreview{} : preview;
    {
        QMutexLocker locker(&m_previewMutex);
        if (!result.source.isEmpty()) {
            m_recentPreviews.insert(imageId, new ImagePreview(result), result.thumbnail.sizeInBytes());
        }
        auto active = m_previews.find(imageId);
        if (active == m_previews.end())
            return;
        active->finished = !unavailable;
        active->result = result;
    }
    emit previewFinished(imageId, result.source, result.animated, false);
}

void ImageManager::processDownloadQueue()
{
    if (!m_queueManager || !m_collection || !m_imageDownloader) {
        return;
    }
    
    m_queueManager->processQueue([this](const QString &imageId, const QString &url, bool isGif) {
        Q_UNUSED(url)
        Q_UNUSED(isGif)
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

void ImageManager::saveImageToFile(const QString &imageId, const QString &filePath)
{
    if (!m_imageDownloader) {
        qCWarning(logImage) << "ImageDownloader not set";
        emit downloadError(imageId, "ImageDownloader not set");
        return;
    }
    
    if (!m_collection) {
        qCCritical(logImage).noquote() << QString("ImageCollection not set");
        emit downloadError(imageId, "ImageCollection not set");
        return;
    }
    
    const ImageInfo *info = m_collection->findImage(imageId);
    if (!info || info->url.isEmpty()) {
        qCCritical(logImage).noquote() << QString("Image info not found for %1").arg(imageId);
        emit downloadError(imageId, "Image info not found");
        return;
    }
    
    m_imageDownloader->saveImageToFile(imageId, info->url, filePath);
}

void ImageManager::saveImageToFolder(const QString &imageId, const QUrl &folder)
{
    const QString directory = folder.toLocalFile();
    if (directory.isEmpty()) {
        emit exportFailed(imageId, tr("Invalid export folder"));
        return;
    }

    const bool unsafeName = std::any_of(imageId.cbegin(), imageId.cend(), [](QChar character) {
        return character.unicode() < 32 || QStringView(uR"(<>:"/\|?*)").contains(character);
    });
    if (imageId.isEmpty() || imageId == "." || imageId == ".." || unsafeName) {
        emit exportFailed(imageId, tr("Invalid image filename"));
        return;
    }

    const ImageInfo *info = m_collection ? m_collection->findImage(imageId) : nullptr;
    if (!info || !m_imageDownloader) {
        emit exportFailed(imageId, tr("Image is unavailable"));
        return;
    }
    m_imageDownloader->saveImageToFolder(imageId, QUrl(info->url), directory);
}

void ImageManager::saveCachedGallery()
{
    if (!m_metadataPersistence || !m_collection || !m_cacheManager)
        return;

    const auto ids = m_cacheManager->cachedGalleryIds();
    QList<ImageInfo> cached;
    for (const auto &image : m_collection->getAllImages()) {
        if (ids.contains(image.id) || (!image.previewUrl.isEmpty()
            && ids.contains(image.id + QStringLiteral("-preview")))) {
            cached.append(image);
        }
    }
    m_metadataPersistence->saveMetadata(cached, false);
}

void ImageManager::restoreCachedGallery(const QStringList &enabledSources)
{
    if (!m_metadataPersistence || !m_collection || !m_cacheManager || enabledSources.isEmpty())
        return;

    const auto images = m_metadataPersistence->loadMetadata();
    if (images.isEmpty())
        return;

    const auto ids = m_cacheManager->cachedGalleryIds();
    for (auto image : images) {
        if (!enabledSources.contains(image.sourceApi))
            continue;
        const bool hasVariant = !image.previewUrl.isEmpty() && ids.contains(image.id + QStringLiteral("-preview"));
        if (!hasVariant) {
            if (!ids.contains(image.id))
                continue;
            image.previewUrl.clear();
        }
        image.isFavorite = m_favoriteManager && m_favoriteManager->isFavorite(image.id);
        m_collection->addImage(image);
        emit imageAdded(image);
    }
    if (m_collection->count() > 0) {
        emit totalCountChanged();
        emit cachedCountChanged();
    }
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
    
    qint64 maxAge = Constants::MAX_IMAGE_AGE_MS;
    QList<int> indicesToRemove = m_cleanupStrategy->findImagesToRemove(
        allImages,
        allImages.size(),
        true,  // checkAge
        maxAge,
        Constants::MAX_CHECK_PER_CLEANUP
    );
    
    if (m_cacheManager && !indicesToRemove.isEmpty()) {
        for (int idx : indicesToRemove) {
            if (idx >= 0 && idx < allImages.size()) {
                QString imageId = allImages.at(idx).id;
                m_cacheManager->removeFromMemoryCache(imageId);
                m_collection->removeImage(imageId);
            }
        }
    }
    
    if (!indicesToRemove.isEmpty()) {
        emit totalCountChanged();
    }
}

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
            
            for (int idx : indicesToRemove) {
                if (idx >= 0 && idx < allImages.size()) {
                    QString imageId = allImages.at(idx).id;
                    m_collection->removeImage(imageId);
                    if (m_cacheManager) {
                        m_cacheManager->removeFromMemoryCache(imageId);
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

void ImageManager::retainPreview(const QString &imageId, const QUrl &imageUrl, bool highPriority)
{
    std::optional<ImagePreview> ready;
    {
        QMutexLocker locker(&m_previewMutex);
        auto &preview = m_previews[imageId];
        ++preview.consumers;
        if (!preview.finished) {
            if (const auto *cached = m_recentPreviews.object(imageId)) {
                preview.result = *cached;
                preview.finished = true;
            }
        }
        if (preview.finished) {
            ready = preview.result;
        }
    }
    if (ready.has_value()) {
        emit previewFinished(imageId, ready->source, ready->animated, ready->presented);
        return;
    }

    if (!m_imageDownloader) {
        onPreviewFinished(imageId, {});
        return;
    }
    QUrl url = imageUrl;
    if (url.isEmpty()) {
        if (const auto *image = m_collection->findImage(imageId)) {
            url = QUrl(image->url);
        }
    }
    m_imageDownloader->requestPreview(imageId, url, highPriority);
}

void ImageManager::markPreviewShown(const QString &imageId)
{
    QMutexLocker locker(&m_previewMutex);
    const auto preview = m_previews.find(imageId);
    if (preview != m_previews.end()) {
        preview->result.presented = true;
    }
    if (auto *cached = m_recentPreviews.object(imageId)) {
        cached->presented = true;
    }
}

QImage ImageManager::galleryThumbnail(const QString &imageId) const
{
    QMutexLocker locker(&m_previewMutex);
    const auto preview = m_previews.constFind(imageId);
    if (preview != m_previews.cend()) {
        return preview->result.thumbnail;
    }
    return {};
}

void ImageManager::prioritizePreview(const QString &imageId)
{
    if (m_imageDownloader) {
        m_imageDownloader->prioritizePreview(imageId);
    }
}

void ImageManager::releasePreview(const QString &imageId)
{
    {
        QMutexLocker locker(&m_previewMutex);
        const auto preview = m_previews.find(imageId);
        if (preview == m_previews.end() || --preview->consumers > 0) {
            return;
        }
        m_previews.erase(preview);
    }
    if (m_imageDownloader) {
        m_imageDownloader->releasePreview(imageId);
    }
}
