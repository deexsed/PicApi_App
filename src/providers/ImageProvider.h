#ifndef IMAGEPROVIDER_H
#define IMAGEPROVIDER_H

#include <QQuickImageProvider>
#include <QPointer>

class ImageManager;

class ImageProvider : public QQuickImageProvider
{
public:
    explicit ImageProvider(ImageManager *imageManager);
    
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
    
private:
    QPointer<ImageManager> m_imageManager;
};

#endif // IMAGEPROVIDER_H

