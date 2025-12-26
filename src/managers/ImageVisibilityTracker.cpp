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
    // Таймер для периодической выгрузки невидимых изображений из памяти
    m_cleanupTimer->setInterval(3000);  // 3 секунды - проверка невидимых изображений
    m_cleanupTimer->setSingleShot(false);
    connect(m_cleanupTimer, &QTimer::timeout, this, &ImageVisibilityTracker::unloadInvisibleImages);
    m_cleanupTimer->start();
    
    // Таймер для отложенной выгрузки (чтобы не выгружать при быстром скролле)
    m_unloadTimer->setInterval(1000);  // 1 секунда задержка перед выгрузкой
    m_unloadTimer->setSingleShot(true);
}

void ImageVisibilityTracker::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
    m_cachedMutex = nullptr;  // Сбросить кэш при изменении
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
    m_recentlyVisible.insert(imageId);  // Добавить в недавно видимые
    locker.unlock();
    
    // Отменить отложенную выгрузку для этого изображения
    // (если оно было помечено как невидимое, но стало видимым до выгрузки)
}

void ImageVisibilityTracker::markInvisible(const QString &imageId)
{
    if (imageId.isEmpty()) {
        return;
    }
    
    QMutexLocker locker(getMutex());
    m_visibleImages.remove(imageId);
    locker.unlock();
    
    // Отложенная выгрузка (чтобы не выгружать при быстром скролле)
    // Выгрузим через 1 секунду, если изображение не станет видимым снова
    QTimer::singleShot(1000, this, [this, imageId]() {
        QMutexLocker locker(getMutex());
        // Проверить, не стало ли изображение снова видимым
        if (!m_visibleImages.contains(imageId)) {
            locker.unlock();
            // Выгрузить изображение только из ОЗУ (не из временного кэша БД)
            // Временный кэш БД остается для быстрой загрузки при возврате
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
    // Периодическая очистка невидимых изображений из недавно видимых
    // (удаляем старые записи из m_recentlyVisible)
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
    
    // Если слишком много невидимых изображений, выгрузить их агрессивно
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
    
    // Выгрузить из кэша в памяти (CacheManager)
    m_cacheManager->removeFromMemoryCache(imageId);
    
    // Выгрузить из кэша ImageProvider (если есть доступ)
    // ImageProvider - обычный класс, не QObject, поэтому используем прямой вызов
    if (m_imageProvider) {
        m_imageProvider->removeFromCache(imageId);
    }
    
    emit imageShouldUnload(imageId);
}

void ImageVisibilityTracker::unloadTemporaryCache(const QString &imageId)
{
    // НЕ удаляем файлы временного кэша БД при выходе из видимости
    // Файлы остаются в БД для быстрой загрузки при возврате к изображению
    // Выгружаем только из ОЗУ (что уже делается в unloadImageFromMemory)
    // Это позволяет быстро показывать изображения при возврате к ним
}

