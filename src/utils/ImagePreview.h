#pragma once

#include "../core/Constants.h"

#include <QBuffer>
#include <QImage>
#include <QImageReader>
#include <QUrl>

struct ImagePreview {
    QImage thumbnail;
    QUrl source;
    bool animated = false;
    bool presented = false;
};

inline QImage decodeImage(const QByteArray &data, const QSize &requestedSize, bool fullSize = false)
{
    if (data.isEmpty()) {
        return {};
    }
    QBuffer buffer;
    buffer.setData(data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    const QSize original = reader.size();
    if (!fullSize && original.isValid()) {
        const QSize bound(Constants::MAX_PROVIDER_IMAGE_SIZE, Constants::MAX_PROVIDER_IMAGE_SIZE);
        const QSize desired = requestedSize.isValid()
            ? original.scaled(requestedSize, Qt::KeepAspectRatioByExpanding) : original;
        const QSize target = desired.width() <= bound.width() && desired.height() <= bound.height()
            ? desired : desired.scaled(bound, Qt::KeepAspectRatio);
        if (target.width() < original.width() || target.height() < original.height()) {
            reader.setScaledSize(target);
        }
    }
    return reader.read();
}
