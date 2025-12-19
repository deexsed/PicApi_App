#include "ImageProvider.h"
#include "ImageManager.h"
#include <QMutexLocker>

ImageProvider::ImageProvider(ImageManager *imageManager)
    : QQuickImageProvider(QQuickImageProvider::Image)
    , m_imageManager(imageManager)
    , m_imageCache(MAX_CACHED_IMAGES)
{
}

QImage ImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    // Создать ключ кэша с учетом запрошенного размера
    QString cacheKey = id;
    if (requestedSize.isValid()) {
        cacheKey += QString("_%1x%2").arg(requestedSize.width()).arg(requestedSize.height());
    }
    
    // Проверить кэш
    {
        QMutexLocker locker(&m_cacheMutex);
        QImage *cached = m_imageCache.object(cacheKey);
        if (cached) {
            if (size) {
                *size = cached->size();
            }
            return *cached;
        }
    }
    
    // Загрузить изображение
    QImage image;
    if (m_imageManager) {
        image = m_imageManager->getImage(id);
    }
    
    if (image.isNull()) {
        // Return a placeholder image
        image = QImage(requestedSize.isValid() ? requestedSize : QSize(200, 200), QImage::Format_ARGB32);
        image.fill(Qt::darkGray);
    }
    
    // Масштабировать только если нужно и размер отличается значительно
    if (requestedSize.isValid() && requestedSize != image.size()) {
        // Масштабировать только если разница значительная (более 20%)
        QSize scaledSize = image.size().scaled(requestedSize, Qt::KeepAspectRatio);
        if (qAbs(scaledSize.width() - image.width()) > image.width() * 0.2 ||
            qAbs(scaledSize.height() - image.height()) > image.height() * 0.2) {
            image = image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
    }
    
    if (size) {
        *size = image.size();
    }
    
    // Сохранить в кэш
    {
        QMutexLocker locker(&m_cacheMutex);
        QImage *cachedImage = new QImage(image);
        m_imageCache.insert(cacheKey, cachedImage);
    }
    
    return image;
}

