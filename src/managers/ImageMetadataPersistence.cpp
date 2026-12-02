#include "ImageMetadataPersistence.h"
#include "ResourceManager.h"
#include <QSettings>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>

ImageMetadataPersistence::ImageMetadataPersistence(QObject *parent)
    : QObject(parent)
{
}

void ImageMetadataPersistence::setResourceManager(ResourceManager *resourceManager)
{
    m_resourceManager = resourceManager;
}

QByteArray ImageMetadataPersistence::serializeMetadata(const QList<ImageInfo> &images) const
{
    QJsonArray array;
    
    for (const auto &img : images) {
        QJsonObject obj;
        obj["id"] = img.id;
        obj["url"] = img.url;
        if (!img.previewUrl.isEmpty())
            obj["previewUrl"] = img.previewUrl;
        obj["sourceApi"] = img.sourceApi;
        obj["tag"] = img.tag;
        obj["tags"] = QJsonArray::fromStringList(img.tags);
        obj["isGif"] = img.isGif;
        obj["isNsfw"] = img.isNsfw;
        obj["width"] = img.width;
        obj["height"] = img.height;
        obj["timestamp"] = img.timestamp;
        array.append(obj);
    }
    
    return QJsonDocument(array).toJson(QJsonDocument::Compact);
}

QList<ImageInfo> ImageMetadataPersistence::deserializeMetadata(const QByteArray &data) const
{
    QList<ImageInfo> images;
    
    if (data.isEmpty()) {
        return images;
    }
    
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isArray()) {
        return images;
    }
    
    QJsonArray array = doc.array();
    for (const auto &val : array) {
        QJsonObject obj = val.toObject();
        
        ImageInfo info;
        info.id = obj["id"].toString();
        info.url = obj["url"].toString();
        info.previewUrl = obj["previewUrl"].toString();
        info.sourceApi = obj["sourceApi"].toString();
        info.tag = obj["tag"].toString();
        info.isGif = obj["isGif"].toBool();
        info.isNsfw = obj["isNsfw"].toBool();
        info.width = obj["width"].toInt();
        info.height = obj["height"].toInt();
        info.timestamp = obj["timestamp"].toVariant().toLongLong();
        
        QJsonArray tagsArray = obj["tags"].toArray();
        for (const auto &tagVal : tagsArray) {
            info.tags.append(tagVal.toString());
        }
        
        images.append(info);
    }
    
    return images;
}

void ImageMetadataPersistence::saveMetadata(const QList<ImageInfo> &images, bool async)
{
    QByteArray data = serializeMetadata(images);
    
    if (async && m_resourceManager) {
        m_resourceManager->runInBackground([data]() {
            QSettings settings;
            settings.setValue(SETTINGS_KEY, data);
        });
    } else {
        // Синхронное сохранение
        QSettings settings;
        settings.setValue(SETTINGS_KEY, data);
    }
}

QList<ImageInfo> ImageMetadataPersistence::loadMetadata() const
{
    QSettings settings;
    QByteArray data = settings.value(SETTINGS_KEY).toByteArray();
    return deserializeMetadata(data);
}

void ImageMetadataPersistence::clearMetadata()
{
    QSettings settings;
    settings.remove(SETTINGS_KEY);
}

