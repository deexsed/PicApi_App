#ifndef IMAGEPROVIDER_H
#define IMAGEPROVIDER_H

#include <QQuickImageProvider>
#include <QPointer>
#include <QCache>
#include <QMutex>

class ImageManager;

class ImageProvider : public QQuickImageProvider
{
public:
    explicit ImageProvider(ImageManager *imageManager);
    ~ImageProvider() override = default;
    
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
    
private:
    QPointer<ImageManager> m_imageManager;
    mutable QCache<QString, QImage> m_imageCache;  // Кэш QImage объектов
    mutable QMutex m_cacheMutex;
    
    static constexpr int MAX_CACHED_IMAGES = 50;  // Максимум кэшированных изображений
};

#endif // IMAGEPROVIDER_H

