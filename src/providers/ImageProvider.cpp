#include "ImageProvider.h"
#include "ImageManager.h"
#include "LockManager.h"
#include "../core/Profiler.h"

#include "../utils/ImagePreview.h"
#include <QMutexLocker>

namespace {
constexpr qsizetype maxHistoryPreviewCacheBytes = 8 * 1024 * 1024;
}

ImageProvider::ImageProvider(ImageManager *imageManager)
    : QQuickImageProvider(QQuickImageProvider::Image)
    , m_imageManager(imageManager)
    , m_imageCache(maxHistoryPreviewCacheBytes)
{
}

void ImageProvider::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
}

QMutex *ImageProvider::getCacheMutex() const
{
    return m_lockManager ? m_lockManager->getMutex("image_provider") : &m_cacheMutex;
}

QImage ImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const Profiler profile([&] { return QString("ImageProvider request: %1").arg(id); });

    const bool blurred = id.endsWith(QLatin1String("/thumbnail-blurred"));
    const QStringView thumbnailSuffix = blurred ? QStringView(u"/thumbnail-blurred") : QStringView(u"/thumbnail");
    if (id.endsWith(thumbnailSuffix)) {
        auto image = m_imageManager ? m_imageManager->galleryThumbnail(id.chopped(thumbnailSuffix.size())) : QImage{};
        if (blurred && !image.isNull()) {
            // Keep only broad colors before resampling so the concealed texture never contains details.
            const QImage colors = image.scaled(12, 12, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            image = colors.scaled(colors.size() * 8, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        }
        if (size) {
            *size = image.size();
        }
        return image;
    }

    const bool fullSize = id.endsWith(QLatin1String("/full"));
    const QString imageId = fullSize ? id.chopped(5) : id;
    QString cacheKey;
    if (!fullSize) {
        cacheKey = QStringLiteral("%1:%2x%3").arg(imageId).arg(requestedSize.width()).arg(requestedSize.height());
        QMutexLocker locker(getCacheMutex());
        if (const auto *cached = m_imageCache.object(cacheKey)) {
            if (size) {
                *size = cached->size();
            }
            return *cached;
        }
    }

    const QByteArray data = m_imageManager ? m_imageManager->getImageData(imageId) : QByteArray{};
    const QImage image = decodeImage(data, requestedSize, fullSize);
    if (size) {
        *size = image.size();
    }
    if (!fullSize && !image.isNull()) {
        QMutexLocker locker(getCacheMutex());
        m_imageCache.insert(cacheKey, new QImage(image), image.sizeInBytes());
    }
    return image;
}

void ImageProvider::clearCache()
{
    QMutexLocker locker(getCacheMutex());
    m_imageCache.clear();
}
