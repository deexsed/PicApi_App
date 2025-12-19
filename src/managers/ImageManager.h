#ifndef IMAGEMANAGER_H
#define IMAGEMANAGER_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QImage>
#include <QCache>
#include <QSet>
#include <QMutex>
#include <QTimer>
#include <memory>
#include "ApiManager.h"

class ImageManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int cachedCount READ cachedCount NOTIFY cachedCountChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY totalCountChanged)
    Q_PROPERTY(bool isDownloading READ isDownloading NOTIFY isDownloadingChanged)
    Q_PROPERTY(double downloadProgress READ downloadProgress NOTIFY downloadProgressChanged)
    
public:
    explicit ImageManager(QObject *parent = nullptr);
    ~ImageManager() override = default;
    
    int cachedCount() const { return m_cachedImages.count(); }
    int totalCount() const { return m_images.size(); }
    bool isDownloading() const { return m_isDownloading; }
    double downloadProgress() const { return m_downloadProgress; }
    
    Q_INVOKABLE void downloadImage(const QString &imageId);
    Q_INVOKABLE void downloadAllPending();
    Q_INVOKABLE void clearCache();
    Q_INVOKABLE void clearAllImages();
    Q_INVOKABLE bool isImageCached(const QString &imageId) const;
    Q_INVOKABLE QString getLocalPath(const QString &imageId) const;
    Q_INVOKABLE QVariantMap getImageInfo(const QString &imageId) const;
    Q_INVOKABLE double getCacheSizeMB() const;
    
    // Favorites
    Q_INVOKABLE void toggleFavorite(const QString &imageId);
    Q_INVOKABLE bool isFavorite(const QString &imageId) const;
    Q_INVOKABLE QStringList getFavoriteIds() const;
    Q_INVOKABLE int favoritesCount() const { return m_favorites.size(); }
    
    // History
    Q_INVOKABLE void addToHistory(const QString &imageId);
    Q_INVOKABLE QStringList getHistoryIds() const;
    Q_INVOKABLE void clearHistory();
    Q_INVOKABLE int historyCount() const { return m_history.size(); }
    
    // Download to file
    Q_INVOKABLE void saveImageToFile(const QString &imageId, const QString &filePath);
    
    // Image data access
    QImage getImage(const QString &imageId) const;
    QByteArray getImageData(const QString &imageId) const;
    QList<ImageInfo> getAllImages() const { return m_images; }
    
    // Add image from API response
    void addImage(const ImageInfo &info);
    
signals:
    void cachedCountChanged();
    void totalCountChanged();
    void isDownloadingChanged();
    void downloadProgressChanged();
    void imageAdded(const ImageInfo &info);
    void imageCached(const QString &imageId);
    void imagesCleared();
    void downloadError(const QString &imageId, const QString &error);
    void favoriteToggled(const QString &imageId, bool isFavorite);
    void historyChanged();
    void imageSaved(const QString &imageId, const QString &path);
    
private slots:
    void onDownloadFinished(QNetworkReply *reply);
    void onDownloadProgress(qint64 bytesReceived, qint64 bytesTotal);
    
private:
    void setIsDownloading(bool downloading);
    void setDownloadProgress(double progress);
    bool saveToCache(const QString &imageId, const QByteArray &data);
    QByteArray loadFromCache(const QString &imageId) const;
    QString getCachePath(const QString &imageId) const;
    bool isDuplicate(const QString &url) const;
    void cleanupOldImages();  // Remove old images from memory
    void enforceMemoryLimits();  // Enforce memory cache size limits
    
    void loadFavorites();
    void saveFavorites();
    void loadHistory();
    void saveHistory();
    void loadCachedImages();
    void saveCachedImagesMeta();
    
    std::unique_ptr<QNetworkAccessManager> m_networkManager;
    QList<ImageInfo> m_images;
    QCache<QString, QByteArray> m_cachedImages;
    QTimer *m_cleanupTimer;
    QSet<QString> m_urlHashes;  // For duplicate detection
    QMap<QNetworkReply*, QString> m_pendingDownloads;
    QSet<QString> m_favorites;
    QStringList m_history;
    QStringList m_downloadQueue;  // Queue of images waiting to be downloaded
    
    mutable QMutex m_mutex;
    bool m_isDownloading = false;
    double m_downloadProgress = 0.0;
    int m_completedDownloads = 0;
    int m_totalDownloads = 0;
    
    // Memory management
    qint64 m_memoryCacheSize = 0;  // Current size in bytes
    QMap<QString, qint64> m_imageSizes;  // Track size of each cached image
    
    static constexpr int MAX_HISTORY_SIZE = 100;
    static constexpr int MAX_IMAGES_IN_MEMORY = 1000;  // Maximum images in m_images list
    static constexpr qint64 MAX_MEMORY_CACHE_SIZE = 100 * 1024 * 1024;  // 100 MB limit
    static constexpr int MAX_CONCURRENT_DOWNLOADS = 5;  // Maximum concurrent image downloads
};

#endif // IMAGEMANAGER_H

