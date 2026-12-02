#ifndef IMAGEMODEL_H
#define IMAGEMODEL_H

#include <QAbstractListModel>
#include <QHash>
#include <QPointer>
#include "ApiManager.h"

class ImageManager;
class FavoriteManager;

class ImageModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int catalogueCount READ catalogueCount NOTIFY catalogueCountChanged)
    Q_PROPERTY(int prefetchedCount READ prefetchedCount NOTIFY prefetchChanged)
    Q_PROPERTY(int prefetchCapacity READ prefetchCapacity CONSTANT)
    Q_PROPERTY(QStringList filterTags READ filterTags NOTIFY tagFilterChanged)
    Q_PROPERTY(bool matchAllTags READ matchAllTags NOTIFY tagFilterChanged)
    Q_PROPERTY(QString filterApi READ filterApi WRITE setFilterApi NOTIFY filterApiChanged)
    Q_PROPERTY(bool favoritesOnly READ favoritesOnly WRITE setFavoritesOnly NOTIFY favoritesOnlyChanged)
    Q_PROPERTY(bool hasNsfwImages READ hasNsfwImages NOTIFY hasNsfwImagesChanged)
    
public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        UrlRole,
        PreviewUrlRole,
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
    ~ImageModel() override;
    
    void setImageManager(ImageManager *manager);
    void setFavoriteManager(FavoriteManager *manager);
    void setNsfwAllowed(bool allowed);
    
    // QAbstractListModel interface
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;
    
    int count() const;
    int catalogueCount() const { return m_images.size(); }
    int prefetchedCount() const { return m_prefetched.size(); }
    int prefetchCapacity() const { return 24; }
    Q_INVOKABLE int publishPrefetchedImages(int limit);
    
    const QStringList &filterTags() const { return m_filterTags; }
    bool matchAllTags() const { return m_matchAllTags; }
    
    QString filterApi() const { return m_filterApi; }
    void setFilterApi(const QString &api);

    bool favoritesOnly() const { return m_favoritesOnly; }
    void setFavoritesOnly(bool enabled);
    
    bool hasNsfwImages() const;
    bool containsImage(const QString &id) const { return m_imageRows.contains(id); }
    bool matchesFilters(const ImageInfo &info) const;
    
    Q_INVOKABLE void setTagFilter(const QStringList &tags, bool matchAll);
    Q_INVOKABLE void clearFilters();
    Q_INVOKABLE void restoreForViewer(int row);
    Q_INVOKABLE QVariantMap getImage(int index) const;
    Q_INVOKABLE QVariantMap getImageMetadata(int index) const;
    Q_INVOKABLE int indexOf(const QString &imageId) const;
    
public slots:
    void addImage(const ImageInfo &info);
    void prefetchImage(const ImageInfo &info);
    void clearPrefetchedImages();
    void clear();
    void refresh();
    
signals:
    void countChanged();
    void catalogueCountChanged();
    void prefetchChanged();
    void tagFilterChanged();
    void filterApiChanged();
    void favoritesOnlyChanged();
    void hasNsfwImagesChanged();
    
private slots:
    void onImageCached(const QString &imageId);
    void onPrefetchedPreviewFinished(const QString &id, const QUrl &source);
    void onFavoriteToggled(const QString &imageId, bool isFavorite);
    
private:
    void setFilters(const QStringList &tags, const QString &api, bool matchAll, bool favoritesOnly);
    void applyFilters();
    bool isVisible(const ImageInfo &info) const;
    void updateVisibleIndex(int fromRow);
    
    QPointer<ImageManager> m_imageManager;
    QPointer<FavoriteManager> m_favoriteManager;
    
    struct PrefetchedImage {
        ImageInfo info;
        QString previewId;
        bool ready = false;
    };

    QList<PrefetchedImage> m_prefetched;
    QList<ImageInfo> m_images;
    QList<int> m_visibleRows;
    QHash<QString, int> m_imageRows;
    QHash<QString, int> m_visibleIndex;
    bool m_hasNsfwImages = false;
    bool m_nsfwAllowed = false;
    QStringList m_filterTags;
    bool m_matchAllTags = false;
    bool m_favoritesOnly = false;
    QString m_filterApi;
};

#endif // IMAGEMODEL_H

