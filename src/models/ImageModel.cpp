#include "ImageModel.h"
#include "ImageManager.h"
#include "FavoriteManager.h"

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
    return m_filteredImages.size();
}

int ImageModel::count() const
{
    return m_filteredImages.size();
}

QVariant ImageModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_filteredImages.size())
        return QVariant();
    
    const ImageInfo &image = m_filteredImages.at(index.row());
    
    switch (role) {
    case IdRole: return image.id;
    case UrlRole: return image.url;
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
    case ThumbnailUrlRole:
        // Используем кэшированный провайдер, если изображение кэшировано
        // Иначе используем оригинальный URL для прямого доступа
        if (m_imageManager && m_imageManager->isImageCached(image.id)) {
            return QString("image://cached/%1").arg(image.id);
        }
        // Fallback на оригинальный URL, если не кэшировано
        return image.url;
    case TimestampRole: return image.timestamp;
    default: return QVariant();
    }
}

QHash<int, QByteArray> ImageModel::roleNames() const
{
    return {
        {IdRole, "imageId"},
        {UrlRole, "imageUrl"},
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
        {ThumbnailUrlRole, "thumbnailUrl"},
        {TimestampRole, "timestamp"}
    };
}

void ImageModel::setFilterTag(const QString &tag)
{
    // Filtering only applies to already loaded images, does NOT trigger API requests
    if (m_filterTag != tag) {
        m_filterTag = tag;
        applyFilters();  // This only filters m_allImages, no API calls
        emit filterTagChanged();
    }
}

void ImageModel::setFilterApi(const QString &api)
{
    // Filtering only applies to already loaded images, does NOT trigger API requests
    if (m_filterApi != api) {
        m_filterApi = api;
        applyFilters();  // This only filters m_allImages, no API calls
        emit filterApiChanged();
    }
}

bool ImageModel::hasNsfwImages() const
{
    for (const ImageInfo &info : m_allImages) {
        if (info.isNsfw) {
            return true;
        }
    }
    return false;
}

QVariantMap ImageModel::getImage(int index) const
{
    if (index < 0 || index >= m_filteredImages.size()) return QVariantMap();
    
    const ImageInfo &image = m_filteredImages.at(index);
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
    // Используем индекс для O(1) поиска вместо O(n)
    auto it = m_filteredIndexMap.find(imageId);
    if (it != m_filteredIndexMap.end()) {
        return it.value();
    }
    return -1;
}

void ImageModel::addImage(const ImageInfo &info)
{
    bool hadNsfw = hasNsfwImages();
    m_allImages.append(info);
    
    // Инкрементальная фильтрация - добавляем только если соответствует фильтрам
    if (matchesFilters(info)) {
        int row = m_filteredImages.size();
        beginInsertRows(QModelIndex(), row, row);
        m_filteredImages.append(info);
        m_filteredIndexMap[info.id] = row;  // Обновляем индекс
        endInsertRows();
        emit countChanged();
    }
    
    // Emit if NSFW status changed
    if (info.isNsfw && !hadNsfw) {
        emit hasNsfwImagesChanged();
    }
}

void ImageModel::clear()
{
    bool hadNsfw = hasNsfwImages();
    beginResetModel();
    m_allImages.clear();
    m_filteredImages.clear();
    m_filteredIndexMap.clear();  // Очищаем индекс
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
    // Find the image in filtered list using index for O(1) lookup
    auto it = m_filteredIndexMap.find(imageId);
    if (it != m_filteredIndexMap.end()) {
        int row = it.value();
        if (row >= 0 && row < m_filteredImages.size()) {
            QModelIndex idx = index(row);
            emit dataChanged(idx, idx, {IsCachedRole, ThumbnailUrlRole, LocalPathRole});
        }
    }
}

void ImageModel::onFavoriteToggled(const QString &imageId, bool isFavorite)
{
    // Find the image in filtered list using index for O(1) lookup
    auto it = m_filteredIndexMap.find(imageId);
    if (it != m_filteredIndexMap.end()) {
        int row = it.value();
        if (row >= 0 && row < m_filteredImages.size()) {
            QModelIndex idx = index(row);
            emit dataChanged(idx, idx, {IsFavoriteRole});
        }
    }
}

void ImageModel::applyFilters()
{
    // This method only filters already loaded images from m_allImages
    // It does NOT make any API requests - filtering is purely local
    beginResetModel();
    m_filteredImages.clear();
    m_filteredIndexMap.clear();  // Пересоздаем индекс
    
    for (int i = 0; i < m_allImages.size(); ++i) {
        const ImageInfo &info = m_allImages.at(i);
        if (matchesFilters(info)) {
            int row = m_filteredImages.size();
            m_filteredImages.append(info);
            m_filteredIndexMap[info.id] = row;  // Обновляем индекс
        }
    }
    
    endResetModel();
    emit countChanged();
}

bool ImageModel::matchesFilters(const ImageInfo &info) const
{
    // Filter by tag - check both primary tag and all tags array
    if (!m_filterTag.isEmpty()) {
        bool tagMatches = false;
        
        // Check primary tag
        if (info.tag == m_filterTag) {
            tagMatches = true;
        }
        
        // Check all tags in array
        if (!tagMatches && !info.tags.isEmpty()) {
            for (const QString &tag : info.tags) {
                if (tag == m_filterTag) {
                    tagMatches = true;
                    break;
                }
            }
        }
        
        if (!tagMatches) {
            return false;
        }
    }
    
    // Filter by API source
    if (!m_filterApi.isEmpty() && info.sourceApi != m_filterApi) {
        return false;
    }
    
    return true;
}

