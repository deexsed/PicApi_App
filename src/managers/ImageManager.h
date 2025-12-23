#ifndef IMAGEMANAGER_H
#define IMAGEMANAGER_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QImage>
#include <QSet>
#include <QMutex>
#include <QTimer>
#include <QPointer>
#include <memory>
#include "ApiManager.h"

class CacheManager;
class LockManager;
class ResourceManager;

class ImageManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int cachedCount READ cachedCount NOTIFY cachedCountChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY totalCountChanged)
    Q_PROPERTY(bool isDownloading READ isDownloading NOTIFY isDownloadingChanged)
    Q_PROPERTY(double downloadProgress READ downloadProgress NOTIFY downloadProgressChanged)
    Q_PROPERTY(int favoritesCount READ favoritesCount NOTIFY favoritesCountChanged)
    Q_PROPERTY(int historyCount READ historyCount NOTIFY historyCountChanged)
    
public:
    explicit ImageManager(QObject *parent = nullptr);
    ~ImageManager() override = default;
    
    int cachedCount() const;
    int totalCount() const;
    bool isDownloading() const;
    double downloadProgress() const;
    
    Q_INVOKABLE void downloadImage(const QString &imageId);
    Q_INVOKABLE void downloadAllPending();
    Q_INVOKABLE void clearCache();
    Q_INVOKABLE void clearMemoryCache();  // Очистить только кэш в памяти, не трогая диск
    Q_INVOKABLE void clearTemporaryCache();  // Очистить временный кэш галереи
    Q_INVOKABLE void clearAllImages();
    Q_INVOKABLE bool isImageCached(const QString &imageId) const;
    Q_INVOKABLE QString getLocalPath(const QString &imageId) const;  // Путь к постоянному кэшу
    Q_INVOKABLE QString getTemporaryLocalPath(const QString &imageId) const;  // Путь к временному кэшу (для GIF)
    Q_INVOKABLE QVariantMap getImageInfo(const QString &imageId) const;
    Q_INVOKABLE double getCacheSizeMB() const;
    Q_INVOKABLE qint64 getImageSize(const QString &imageId) const;  // Размер в байтах
    Q_INVOKABLE double getImageSizeMB(const QString &imageId) const;  // Размер в МБ
    
    // Установить менеджеры
    void setCacheManager(CacheManager *cacheManager);
    void setLockManager(LockManager *lockManager);
    void setResourceManager(ResourceManager *resourceManager);
    
    // Favorites
    Q_INVOKABLE void toggleFavorite(const QString &imageId);
    Q_INVOKABLE bool isFavorite(const QString &imageId) const;
    Q_INVOKABLE QStringList getFavoriteIds() const;
    int favoritesCount() const { return m_favorites.size(); }
    
    // History
    Q_INVOKABLE void addToHistory(const QString &imageId);
    Q_INVOKABLE QStringList getHistoryIds() const;
    Q_INVOKABLE void clearHistory();
    int historyCount() const { return m_history.size(); }
    
    // Download to file
    Q_INVOKABLE void saveImageToFile(const QString &imageId, const QString &filePath);
    
    // Image data access
    QImage getImage(const QString &imageId) const;
    QByteArray getImageData(const QString &imageId) const;
    QList<ImageInfo> getAllImages() const;
    
    // Add image from API response
    void addImage(const ImageInfo &info);
    
    // Загрузка во временный кэш (автоматически при отображении)
    Q_INVOKABLE void ensureTemporaryCached(const QString &imageId);
    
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
    void favoritesCountChanged();
    void historyCountChanged();
    
private slots:
    void onDownloadFinished(QNetworkReply *reply);
    void onDownloadProgress(qint64 bytesReceived, qint64 bytesTotal);
    
private:
    void setIsDownloading(bool downloading);
    void setDownloadProgress(double progress);
    bool isDuplicate(const QString &url) const;
    void cleanupOldImages();  // Remove old images from memory
    
    // Вспомогательные методы для получения мьютексов через LockManager
    QMutex* getMutex() const;
    QMutex* getStateMutex() const;
    
    void loadFavorites();
    void saveFavorites();
    void loadHistory();
    void saveHistory();
    void loadCachedImages();
    void saveCachedImagesMeta();
    
    // Загрузка во временный кэш
    void downloadToTemporaryCache(const QString &imageId);
    
    // Вспомогательные методы для валидации изображений
    bool validateImageData(const QByteArray &data, bool isGif = false) const;
    QSize getImageSize(const QByteArray &data) const;
    
    std::unique_ptr<QNetworkAccessManager> m_networkManager;
    QPointer<CacheManager> m_cacheManager;  // Менеджер кэширования (QPointer для автоматической проверки валидности)
    QPointer<LockManager> m_lockManager;    // Менеджер блокировок (QPointer для автоматической проверки валидности)
    QPointer<ResourceManager> m_resourceManager;  // Менеджер ресурсов для асинхронных операций (QPointer для автоматической проверки валидности)
    QList<ImageInfo> m_images;
    QMap<QString, int> m_imageIndexMap;  // imageId -> index in m_images для O(1) поиска
    QTimer *m_cleanupTimer;
    QSet<QString> m_urlHashes;  // For duplicate detection
    QMap<QNetworkReply*, QString> m_pendingDownloads;
    QSet<QNetworkReply*> m_temporaryDownloads;  // Временные загрузки для галереи (не обрабатываются в onDownloadFinished)
    QSet<QString> m_favorites;
    QStringList m_history;
    QStringList m_downloadQueue;  // Queue of images waiting to be downloaded
    
    // Внутренние мьютексы (fallback если LockManager не установлен)
    mutable QMutex m_mutex;
    mutable QMutex m_stateMutex;  // Separate mutex for state variables
    
    // Кэшированные мьютексы для оптимизации (избегаем частых вызовов getMutex)
    mutable QMutex *m_cachedMutex = nullptr;
    mutable QMutex *m_cachedStateMutex = nullptr;
    bool m_isDownloading = false;
    double m_downloadProgress = 0.0;
    int m_completedDownloads = 0;
    int m_totalDownloads = 0;
    
    static constexpr int MAX_HISTORY_SIZE = 100;
    static constexpr int MAX_IMAGES_IN_MEMORY = 200;  // Maximum images in m_images list (уменьшено для экономии ОЗУ)
    static constexpr qint64 MAX_MEMORY_CACHE_SIZE = 20 * 1024 * 1024;  // 20 MB limit (уменьшено для экономии ОЗУ)
    static constexpr int MAX_CONCURRENT_DOWNLOADS = 3;  // Maximum concurrent image downloads (уменьшено для экономии ОЗУ)
    static constexpr int MAX_THUMBNAIL_SIZE = 800;  // Максимальный размер миниатюры (в пикселях)
};

#endif // IMAGEMANAGER_H

