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
    
    // Создать ключ кэша с учетом запрошенного размера
    QString cacheKey = id;
    if (requestedSize.isValid()) {
        cacheKey += QString("_%1x%2").arg(requestedSize.width()).arg(requestedSize.height());
    }
    
    // Проверить кэш QImage объектов
    {
        QMutexLocker locker(getCacheMutex());
        QImage *cached = m_imageCache.object(cacheKey);
        if (cached) {
            if (size) {
                *size = cached->size();
            }
            return *cached;
        }
    }
    
    // Загрузить изображение из кэша
    QImage image;
    if (m_imageManager) {
        // Оптимизация: загрузить данные напрямую, избегая множественных проверок кэша
        // getImageData() уже проверяет кэш внутри, поэтому не нужно вызывать isImageCached() отдельно
        QByteArray imageData;
        {
            PROFILE_OPERATION(QString("Load image data: %1").arg(id), Logger::CATEGORY_CACHE);
            imageData = m_imageManager->getImageData(id);
        }
            if (!imageData.isEmpty()) {
                // Проверить, не является ли это GIF
                bool isGif = (imageData.size() > 6 && 
                            (imageData.startsWith("GIF87a") || imageData.startsWith("GIF89a")));
                
                if (!isGif) {
                // Для обычных изображений загружаем из уже полученных данных
                // Избегаем повторного вызова getImageData() через getImage()
                image.loadFromData(imageData);
                }
                // Для GIF возвращаем пустое изображение - QML должен использовать оригинальный URL
        }
    }
    
    if (image.isNull()) {
        // Если изображение не найдено в кэше, возвращаем пустое изображение
        // QML должен использовать fallback на оригинальный URL
        return QImage();
    }
    
    // Масштабировать только если нужно и размер отличается значительно
    if (requestedSize.isValid() && requestedSize != image.size()) {
        // Масштабировать только если разница значительная (более 20%)
        QSize scaledSize = image.size().scaled(requestedSize, Qt::KeepAspectRatio);
        if (qAbs(scaledSize.width() - image.width()) > image.width() * 0.2 ||
            qAbs(scaledSize.height() - image.height()) > image.height() * 0.2) {
            // Использовать FastTransformation вместо SmoothTransformation для экономии CPU
            image = image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::FastTransformation);
        }
    }
    
    // Ограничить размер кэшируемого изображения для экономии памяти
    const int MAX_CACHE_IMAGE_SIZE = 1024;  // Максимум 1024x1024 для кэша
    if (image.width() > MAX_CACHE_IMAGE_SIZE || image.height() > MAX_CACHE_IMAGE_SIZE) {
        image = image.scaled(MAX_CACHE_IMAGE_SIZE, MAX_CACHE_IMAGE_SIZE, 
                            Qt::KeepAspectRatio, Qt::FastTransformation);
    }
    
    if (size) {
        *size = image.size();
    }
    
    // Сохранить в кэш только если размер разумный
    if (image.width() * image.height() < 2 * 1024 * 1024) {  // Меньше 2 МП
        QMutexLocker locker(getCacheMutex());
        QImage *cachedImage = new QImage(image);
        m_imageCache.insert(cacheKey, cachedImage);
    }
    
    return image;
}

