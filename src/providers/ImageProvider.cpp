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
            // Обновить маппинг (на случай если он был удален)
            QString imageId = id.split('_').first();
            m_imageIdToCacheKeys[imageId].insert(cacheKey);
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
    // Используем THUMBNAIL_SIZE для галереи (512x512 максимум)
    // Это значительно уменьшает потребление памяти: 512x512 RGBA = 1 МБ vs 1920x1920 = 15 МБ
    if (image.width() > Constants::MAX_PROVIDER_IMAGE_SIZE || image.height() > Constants::MAX_PROVIDER_IMAGE_SIZE) {
        image = image.scaled(Constants::MAX_PROVIDER_IMAGE_SIZE, Constants::MAX_PROVIDER_IMAGE_SIZE, 
                            Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    
    // Преобразовать в RGB32 если нет альфа-канала (экономия памяти: 3 байта vs 4 байта на пиксель)
    if (!image.hasAlphaChannel() && image.format() != QImage::Format_RGB32) {
        image = image.convertToFormat(QImage::Format_RGB32);
    }
    
    if (size) {
        *size = image.size();
    }
    
    // Сохранить в кэш (после ограничения размера, все изображения подходят)
    {
        QMutexLocker locker(getCacheMutex());
        
        // Оценить размер нового изображения в байтах
        qint64 imageBytes = static_cast<qint64>(image.sizeInBytes());
        
        // Ограничить общий размер кэша (~50 МБ максимум)
        // 512x512 RGB32 = ~1 МБ, так что ~50 изображений
        constexpr qint64 MAX_CACHE_BYTES = 50 * 1024 * 1024;
        
        // Удалить старые изображения если кэш переполнен
        while (m_cacheSize + imageBytes > MAX_CACHE_BYTES && m_imageCache.size() > 0) {
            // QCache автоматически удаляет самые старые элементы
            // Но нам нужно обновить счётчик размера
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
        
        // Сохранить маппинг imageId -> cacheKey для эффективного удаления
        QString imageId = id.split('_').first();
        m_imageIdToCacheKeys[imageId].insert(cacheKey);
    }
    
    return image;
}

void ImageProvider::removeFromCacheInternal(const QString &imageId)
{
    // Внутренний метод - предполагается, что мьютекс уже захвачен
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

