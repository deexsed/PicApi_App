#include "IconProvider.h"

#include <QColor>
#include <QImageReader>
#include <QPainter>
#include <QRegularExpression>

IconProvider::IconProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage IconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    static const QRegularExpression path(QStringLiteral(
        R"(^([0-9a-fA-F]{6}|[0-9a-fA-F]{8})/resources/icons/([a-z0-9-]+)\.svg$)"));
    const auto match = path.match(id);
    if (!match.hasMatch())
        return {};

    QImageReader reader(QStringLiteral(":/qt/qml/picapiApp/resources/icons/%1.svg").arg(match.captured(2)));
    constexpr int maxRasterSize = 512;
    if (requestedSize.isValid())
        reader.setScaledSize(requestedSize.boundedTo(QSize(maxRasterSize, maxRasterSize)));

    QImage image = reader.read().convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return {};

    {
        QPainter painter(&image);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(image.rect(), QColor(QLatin1Char('#') + match.captured(1)));
    }
    if (size)
        *size = image.size();
    return image;
}
