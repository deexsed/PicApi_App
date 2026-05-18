#include "ImageProvider.h"
#include "ImageManager.h"
#include "LockManager.h"
#include "../core/Logger.h"
#include "../core/Profiler.h"
#include <QMutexLocker>

ImageProvider::ImageProvider(ImageManager *imageManager)
    : QQuickImageProvider(QQuickImageProvider::Image)
    , m_imageManager(imageManager)
    , m_imageCache(Constants::MAX_CACHED_IMAGES)
{
}

void ImageProvider::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
}

QMutex* ImageProvider::getCacheMutex() const
{
    if (m_lockManager) {
        return m_lockManager->getMutex("image_provider");
    }
    return const_cast<QMutex*>(&m_cacheMutex);
}

QImage ImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    PROFILE_OPERATION(QString("ImageProvider request: %1").arg(id), Logger::CATEGORY_IMAGE);
    
    QString cacheKey = id;
    if (requestedSize.isValid()) {
        cacheKey += QString("_%1x%2").arg(requestedSize.width()).arg(requestedSize.height());
    }
    
    {
        QMutexLocker locker(getCacheMutex());
        QImage *cached = m_imageCache.object(cacheKey);
        if (cached) {
            if (size) {
                *size = cached->size();
            }
            QString imageId = id.split('_').first();
            m_imageIdToCacheKeys[imageId].insert(cacheKey);
            return *cached;
        }
    }
    
    QImage image;
    if (m_imageManager) {
        QByteArray imageData;
        {
            PROFILE_OPERATION(QString("Load image data: %1").arg(id), Logger::CATEGORY_CACHE);
            imageData = m_imageManager->getImageData(id);
        }
        if (!imageData.isEmpty()) {
            bool isGif = (imageData.size() > 6 &&
                (imageData.startsWith("GIF87a") || imageData.startsWith("GIF89a")));
            if (!isGif) {
                image.loadFromData(imageData);
            }
        }
    }
    
    if (image.isNull()) {
        return QImage();
    }
    
    if (requestedSize.isValid() && requestedSize != image.size()) {
        QSize scaledSize = image.size().scaled(requestedSize, Qt::KeepAspectRatio);
        if (qAbs(scaledSize.width() - image.width()) > image.width() * 0.2 ||
            qAbs(scaledSize.height() - image.height()) > image.height() * 0.2) {
            image = image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::FastTransformation);
        }
    }
    
    if (image.width() > Constants::MAX_PROVIDER_IMAGE_SIZE || image.height() > Constants::MAX_PROVIDER_IMAGE_SIZE) {
        image = image.scaled(Constants::MAX_PROVIDER_IMAGE_SIZE, Constants::MAX_PROVIDER_IMAGE_SIZE, 
                            Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    
    if (!image.hasAlphaChannel() && image.format() != QImage::Format_RGB32) {
        image = image.convertToFormat(QImage::Format_RGB32);
    }
    
    if (size) {
        *size = image.size();
    }
    
    {
        QMutexLocker locker(getCacheMutex());
        
        qint64 imageBytes = static_cast<qint64>(image.sizeInBytes());
        
        constexpr qint64 MAX_CACHE_BYTES = 50 * 1024 * 1024;
        
        while (m_cacheSize + imageBytes > MAX_CACHE_BYTES && m_imageCache.size() > 0) {
            auto keys = m_imageIdToCacheKeys.keys();
            if (!keys.isEmpty()) {
                QString oldestId = keys.first();
                removeFromCacheInternal(oldestId);
            } else {
                break;
            }
        }
        
        QImage *cachedImage = new QImage(image);
        m_imageCache.insert(cacheKey, cachedImage);
        m_cacheSize += imageBytes;
        
        QString imageId = id.split('_').first();
        m_imageIdToCacheKeys[imageId].insert(cacheKey);
    }
    
    return image;
}

void ImageProvider::removeFromCacheInternal(const QString &imageId)
{
    if (m_imageIdToCacheKeys.contains(imageId)) {
        QSet<QString> cacheKeys = m_imageIdToCacheKeys[imageId];
        for (const QString &cacheKey : cacheKeys) {
            QImage *img = m_imageCache.object(cacheKey);
            if (img) {
                m_cacheSize -= img->sizeInBytes();
            }
            m_imageCache.remove(cacheKey);
        }
        m_imageIdToCacheKeys.remove(imageId);
    }
}

void ImageProvider::removeFromCache(const QString &imageId)
{
    QMutexLocker locker(getCacheMutex());
    removeFromCacheInternal(imageId);
}

void ImageProvider::clearCache()
{
    QMutexLocker locker(getCacheMutex());
    m_imageCache.clear();
    m_imageIdToCacheKeys.clear();
    m_cacheSize = 0;
}

