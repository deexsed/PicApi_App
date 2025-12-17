#include "ImageProvider.h"
#include "ImageManager.h"

ImageProvider::ImageProvider(ImageManager *imageManager)
    : QQuickImageProvider(QQuickImageProvider::Image)
    , m_imageManager(imageManager)
{
}

QImage ImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    QImage image;
    
    if (m_imageManager) {
        image = m_imageManager->getImage(id);
    }
    
    if (image.isNull()) {
        // Return a placeholder image
        image = QImage(requestedSize.isValid() ? requestedSize : QSize(200, 200), QImage::Format_ARGB32);
        image.fill(Qt::darkGray);
    }
    
    if (size) {
        *size = image.size();
    }
    
    if (requestedSize.isValid() && requestedSize != image.size()) {
        return image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    
    return image;
}

