#include "ImageVisibilityTracker.h"
#include "LockManager.h"
#include "CacheManager.h"
#include "../providers/ImageProvider.h"
#include "../core/Logger.h"

ImageVisibilityTracker::ImageVisibilityTracker(QObject *parent)
    : QObject(parent)
    , m_cleanupTimer(new QTimer(this))
    , m_unloadTimer(new QTimer(this))
{
    m_cleanupTimer->setInterval(3000);
    m_cleanupTimer->setSingleShot(false);
    connect(m_cleanupTimer, &QTimer::timeout, this, &ImageVisibilityTracker::unloadInvisibleImages);
    m_cleanupTimer->start();
    
    m_unloadTimer->setInterval(1000);
    m_unloadTimer->setSingleShot(true);
}

void ImageVisibilityTracker::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
    m_cachedMutex = nullptr;
}

void ImageVisibilityTracker::setCacheManager(CacheManager *cacheManager)
{
    m_cacheManager = cacheManager;
}

void ImageVisibilityTracker::setImageProvider(ImageProvider *provider)
{
    m_imageProvider = provider;
}

QMutex* ImageVisibilityTracker::getMutex() const
{
    if (m_cachedMutex) {
        return m_cachedMutex;
    }
    
    if (m_lockManager) {
        m_cachedMutex = m_lockManager->getMutex("image_visibility");
        return m_cachedMutex;
    }
    m_cachedMutex = const_cast<QMutex*>(&m_mutex);
    return m_cachedMutex;
}

void ImageVisibilityTracker::markVisible(const QString &imageId)
{
    if (imageId.isEmpty()) {
        return;
    }
    
    QMutexLocker locker(getMutex());
    m_visibleImages.insert(imageId);
    m_recentlyVisible.insert(imageId);
}

void ImageVisibilityTracker::markInvisible(const QString &imageId)
{
    if (imageId.isEmpty()) {
        return;
    }
    
    QMutexLocker locker(getMutex());
    m_visibleImages.remove(imageId);
    locker.unlock();
    
    QTimer::singleShot(1000, this, [this, imageId]() {
        QMutexLocker locker(getMutex());
        if (!m_visibleImages.contains(imageId)) {
            locker.unlock();
            unloadImageFromMemory(imageId);
        }
    });
}

bool ImageVisibilityTracker::isVisible(const QString &imageId) const
{
    QMutexLocker locker(getMutex());
    return m_visibleImages.contains(imageId);
}

void ImageVisibilityTracker::removeImage(const QString &imageId)
{
    QMutexLocker locker(getMutex());
    m_visibleImages.remove(imageId);
}

void ImageVisibilityTracker::clear()
{
    QMutexLocker locker(getMutex());
    m_visibleImages.clear();
    m_recentlyVisible.clear();
}

void ImageVisibilityTracker::unloadInvisibleImages()
{
    QMutexLocker locker(getMutex());
    QSet<QString> toRemove;
    for (const QString &imageId : m_recentlyVisible) {
        if (!m_visibleImages.contains(imageId)) {
            toRemove.insert(imageId);
        }
    }
    for (const QString &imageId : toRemove) {
        m_recentlyVisible.remove(imageId);
    }
    locker.unlock();
    
    if (toRemove.size() > 10) {
        for (const QString &imageId : toRemove) {
            unloadImageFromMemory(imageId);
            unloadTemporaryCache(imageId);
        }
    }
}

void ImageVisibilityTracker::unloadImageFromMemory(const QString &imageId)
{
    if (!m_cacheManager) {
        return;
    }
    
    m_cacheManager->removeFromMemoryCache(imageId);
    
    if (m_imageProvider) {
        m_imageProvider->removeFromCache(imageId);
    }
    
    emit imageShouldUnload(imageId);
}

void ImageVisibilityTracker::unloadTemporaryCache(const QString &imageId)
{
    Q_UNUSED(imageId)
}
