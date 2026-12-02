#include "ImageModel.h"
#include "ImageManager.h"
#include "FavoriteManager.h"

#include <QDateTime>
#include <algorithm>

ImageModel::ImageModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void ImageModel::setImageManager(ImageManager *manager)
{
    if (m_imageManager) {
        disconnect(m_imageManager, nullptr, this, nullptr);
    }
    
    m_imageManager = manager;
    
    if (m_imageManager) {
        connect(m_imageManager, &ImageManager::imageCached,
                this, &ImageModel::onImageCached);
    }
}

void ImageModel::setFavoriteManager(FavoriteManager *manager)
{
    if (m_favoriteManager) {
        disconnect(m_favoriteManager, nullptr, this, nullptr);
    }
    
    m_favoriteManager = manager;
    
    if (m_favoriteManager) {
        connect(m_favoriteManager, &FavoriteManager::favoriteToggled,
                this, &ImageModel::onFavoriteToggled);
    }
}

int ImageModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return m_visibleRows.size();
}

int ImageModel::count() const
{
    return m_visibleRows.size();
}

QVariant ImageModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visibleRows.size())
        return QVariant();
    
    const ImageInfo &image = m_images.at(m_visibleRows.at(index.row()));
    
    switch (role) {
    case IdRole: return image.id;
    case UrlRole: return image.url;
    case PreviewUrlRole: return image.previewUrl;
    case LocalPathRole: 
        return m_imageManager ? m_imageManager->getLocalPath(image.id) : QString();
    case SourceApiRole: return image.sourceApi;
    case TagRole: return image.tag;
    case TagsRole: return image.tags;
    case IsGifRole: return image.isGif;
    case IsNsfwRole: return image.isNsfw;
    case IsCachedRole: 
        return m_imageManager ? m_imageManager->isImageCached(image.id) : false;
    case IsFavoriteRole:
        return m_favoriteManager ? m_favoriteManager->isFavorite(image.id) : false;
    case WidthRole: return image.width;
    case HeightRole: return image.height;
    case TimestampRole: return image.timestamp;
    default: return QVariant();
    }
}

QHash<int, QByteArray> ImageModel::roleNames() const
{
    return {
        {IdRole, "imageId"},
        {UrlRole, "imageUrl"},
        {PreviewUrlRole, "previewUrl"},
        {LocalPathRole, "localPath"},
        {SourceApiRole, "sourceApi"},
        {TagRole, "tag"},
        {TagsRole, "tags"},
        {IsGifRole, "isGif"},
        {IsNsfwRole, "isNsfw"},
        {IsCachedRole, "isCached"},
        {IsFavoriteRole, "isFavorite"},
        {WidthRole, "imageWidth"},
        {HeightRole, "imageHeight"},
        {TimestampRole, "timestamp"}
    };
}

void ImageModel::setFilterApi(const QString &api)
{
    setFilters(m_filterTags, api, m_matchAllTags);
}

void ImageModel::setTagFilter(const QStringList &tags, bool matchAll)
{
    QStringList selected;
    for (const auto &value : tags) {
        const auto tag = value.trimmed();
        if (!tag.isEmpty() && !selected.contains(tag, Qt::CaseInsensitive)) {
            selected.append(tag);
        }
    }
    setFilters(selected, m_filterApi, matchAll);
}

void ImageModel::clearFilters()
{
    setFilters({}, {}, false);
}

void ImageModel::setFilters(const QStringList &tags, const QString &api, bool matchAll)
{
    const bool tagsChanged = m_filterTags != tags || m_matchAllTags != matchAll;
    const bool apiChanged = m_filterApi != api;
    if (!tagsChanged && !apiChanged) {
        return;
    }
    m_filterTags = tags;
    m_filterApi = api;
    m_matchAllTags = matchAll;
    applyFilters();
    if (tagsChanged) {
        emit tagFilterChanged();
    }
    if (apiChanged) {
        emit filterApiChanged();
    }
}

bool ImageModel::hasNsfwImages() const
{
    return m_hasNsfwImages;
}

void ImageModel::restoreForViewer(int row)
{
    if (!m_imageManager || row < 0 || row >= count()) {
        return;
    }
    const auto &image = m_images.at(m_visibleRows.at(row));
    if (!m_imageManager->getImageInfoById(image.id)) {
        auto restored = image;
        restored.timestamp = QDateTime::currentMSecsSinceEpoch();
        m_imageManager->rememberImageMetadata(restored);
    }
}

QVariantMap ImageModel::getImage(int index) const
{
    if (index < 0 || index >= m_visibleRows.size()) return QVariantMap();
    
    const ImageInfo &image = m_images.at(m_visibleRows.at(index));
    QVariantMap result;
    result["id"] = image.id;
    result["url"] = image.url;
    result["sourceApi"] = image.sourceApi;
    result["tag"] = image.tag;
    result["tags"] = image.tags;
    result["isGif"] = image.isGif;
    result["isNsfw"] = image.isNsfw;
    result["width"] = image.width;
    result["height"] = image.height;
    result["timestamp"] = image.timestamp;
    
    if (m_imageManager) {
        result["localPath"] = m_imageManager->getLocalPath(image.id);
        result["isCached"] = m_imageManager->isImageCached(image.id);
    }
    if (m_favoriteManager) {
        result["isFavorite"] = m_favoriteManager->isFavorite(image.id);
    }
    
    return result;
}

int ImageModel::indexOf(const QString &imageId) const
{
    return m_visibleIndex.value(imageId, -1);
}

void ImageModel::addImage(const ImageInfo &info)
{
    if (info.id.isEmpty() || m_imageIds.contains(info.id)) {
        return;
    }
    const int storageRow = m_images.size();
    m_images.append(info);
    m_imageIds.insert(info.id);

    if (matchesFilters(info)) {
        const int row = m_visibleRows.size();
        beginInsertRows({}, row, row);
        m_visibleRows.append(storageRow);
        m_visibleIndex.insert(info.id, row);
        endInsertRows();
        emit countChanged();
    }
    if (info.isNsfw && !m_hasNsfwImages) {
        m_hasNsfwImages = true;
        emit hasNsfwImagesChanged();
    }
}

void ImageModel::clear()
{
    const bool hadNsfw = m_hasNsfwImages;
    beginResetModel();
    m_images.clear();
    m_visibleRows.clear();
    m_imageIds.clear();
    m_visibleIndex.clear();
    m_hasNsfwImages = false;
    endResetModel();
    emit countChanged();
    if (hadNsfw) {
        emit hasNsfwImagesChanged();
    }
}

void ImageModel::refresh()
{
    applyFilters();
}

void ImageModel::onImageCached(const QString &imageId)
{
    if (const int row = indexOf(imageId); row >= 0) {
        const auto item = index(row);
        emit dataChanged(item, item, {IsCachedRole, LocalPathRole});
    }
}

void ImageModel::onFavoriteToggled(const QString &imageId, bool isFavorite)
{
    Q_UNUSED(isFavorite)
    if (const int row = indexOf(imageId); row >= 0) {
        const auto item = index(row);
        emit dataChanged(item, item, {IsFavoriteRole});
    }
}

void ImageModel::applyFilters()
{
    const int oldCount = count();
    beginResetModel();
    m_visibleRows.clear();
    m_visibleIndex.clear();
    for (int storageRow = 0; storageRow < m_images.size(); ++storageRow) {
        const ImageInfo &info = m_images.at(storageRow);
        if (matchesFilters(info)) {
            m_visibleIndex.insert(info.id, m_visibleRows.size());
            m_visibleRows.append(storageRow);
        }
    }
    endResetModel();
    if (oldCount != count()) {
        emit countChanged();
    }
}

void ImageModel::setNsfwAllowed(bool allowed)
{
    if (m_nsfwAllowed != allowed) {
        m_nsfwAllowed = allowed;
        if (m_hasNsfwImages) {
            applyFilters();
        }
    }
}

bool ImageModel::matchesFilters(const ImageInfo &info) const
{
    if ((!m_nsfwAllowed && info.isNsfw) || (!m_filterApi.isEmpty() && info.sourceApi != m_filterApi)) {
        return false;
    }
    if (m_filterTags.isEmpty()) {
        return true;
    }
    const auto matches = [&info](const QString &tag) {
        return info.tag.compare(tag, Qt::CaseInsensitive) == 0 || info.tags.contains(tag, Qt::CaseInsensitive);
    };
    return m_matchAllTags ? std::all_of(m_filterTags.cbegin(), m_filterTags.cend(), matches)
                          : std::any_of(m_filterTags.cbegin(), m_filterTags.cend(), matches);
}
