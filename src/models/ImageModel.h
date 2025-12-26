#ifndef IMAGEMODEL_H
#define IMAGEMODEL_H

#include <QAbstractListModel>
#include <QPointer>
#include "ApiManager.h"

class ImageManager;
class FavoriteManager;

class ImageModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString filterTag READ filterTag WRITE setFilterTag NOTIFY filterTagChanged)
    Q_PROPERTY(QString filterApi READ filterApi WRITE setFilterApi NOTIFY filterApiChanged)
    Q_PROPERTY(bool hasNsfwImages READ hasNsfwImages NOTIFY hasNsfwImagesChanged)
    
public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        UrlRole,
        LocalPathRole,
        SourceApiRole,
        TagRole,
        TagsRole,
        IsGifRole,
        IsNsfwRole,
        IsCachedRole,
        IsFavoriteRole,
        WidthRole,
        HeightRole,
        TimestampRole
    };
    
    explicit ImageModel(QObject *parent = nullptr);
    ~ImageModel() override = default;
    
    void setImageManager(ImageManager *manager);
    void setFavoriteManager(FavoriteManager *manager);
    
    // QAbstractListModel interface
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;
    
    int count() const;
    
    QString filterTag() const { return m_filterTag; }
    void setFilterTag(const QString &tag);
    
    QString filterApi() const { return m_filterApi; }
    void setFilterApi(const QString &api);
    
    bool hasNsfwImages() const;
    
    Q_INVOKABLE QVariantMap getImage(int index) const;
    Q_INVOKABLE int indexOf(const QString &imageId) const;
    
public slots:
    void addImage(const ImageInfo &info);
    void clear();
    void refresh();
    
signals:
    void countChanged();
    void filterTagChanged();
    void filterApiChanged();
    void hasNsfwImagesChanged();
    
private slots:
    void onImageCached(const QString &imageId);
    void onFavoriteToggled(const QString &imageId, bool isFavorite);
    
private:
    void applyFilters();
    bool matchesFilters(const ImageInfo &info) const;
    
    QPointer<ImageManager> m_imageManager;
    QPointer<FavoriteManager> m_favoriteManager;
    
    // Хранить копии ImageInfo для гарантии доступности метаданных
    // даже после очистки памяти в ImageCollection
    QList<ImageInfo> m_allImages;
    QList<ImageInfo> m_filteredImages;
    QMap<QString, int> m_filteredIndexMap;  // imageId -> index в m_filteredImages для O(1) поиска
    QString m_filterTag;
    QString m_filterApi;
};

#endif // IMAGEMODEL_H

