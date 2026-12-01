#include "ImageProvider.h"
#include "ImageManager.h"
#include "LockManager.h"
#include "../core/Profiler.h"

#include <QBuffer>
#include <QImageReader>
#include <QMutexLocker>

namespace {
constexpr qsizetype maxPreviewCacheBytes = 50 * 1024 * 1024;
}

ImageProvider::ImageProvider(ImageManager *imageManager)
    : QQuickImageProvider(QQuickImageProvider::Image)
    , m_imageManager(imageManager)
    , m_imageCache(maxPreviewCacheBytes)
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
    PROFILE_OPERATION(QString("ImageProvider request: %1").arg(id), Logger::CATEGORY_IMAGE);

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

    QByteArray data = m_imageManager ? m_imageManager->getImageData(imageId) : QByteArray{};
    if (data.isEmpty()) {
        return {};
    }

    QBuffer buffer(&data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    const QSize original = reader.size();
    if (!fullSize && original.isValid()) {
        const QSize bound(Constants::MAX_PROVIDER_IMAGE_SIZE, Constants::MAX_PROVIDER_IMAGE_SIZE);
        const QSize desired = requestedSize.isValid()
            ? original.scaled(requestedSize, Qt::KeepAspectRatioByExpanding) : original;
        const QSize target = desired.scaled(bound, Qt::KeepAspectRatio);
        const QSize decodeSize = desired.width() <= bound.width() && desired.height() <= bound.height()
            ? desired : target;
        if (decodeSize.width() < original.width() || decodeSize.height() < original.height()) {
            reader.setScaledSize(decodeSize);
        }
    }

    const QImage image = reader.read();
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
