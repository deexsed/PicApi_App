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
#include "../core/interfaces/IImageManager.h"
#include "../core/Constants.h"

class CacheManager;
class LockManager;
class ResourceManager;
class FavoriteManager;
class HistoryManager;

class ImageManager : public IImageManager
{
    Q_OBJECT
    Q_PROPERTY(int cachedCount READ cachedCount NOTIFY cachedCountChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY totalCountChanged)
    Q_PROPERTY(bool isDownloading READ isDownloading NOTIFY isDownloadingChanged)
    Q_PROPERTY(double downloadProgress READ downloadProgress NOTIFY downloadProgressChanged)
    
public:
    /**
     * @brief Конструктор менеджера изображений
     * @param parent Родительский объект
     */
    explicit ImageManager(QObject *parent = nullptr);
    ~ImageManager() override = default;
    
    // Реализация интерфейса IImageManager
    int cachedCount() const override;
    int totalCount() const override;
    bool isDownloading() const override;
    double downloadProgress() const override;
    
    Q_INVOKABLE void downloadImage(const QString &imageId) override;
    Q_INVOKABLE void downloadAllPending() override;
    Q_INVOKABLE void clearCache() override;
    /**
     * @brief Очистить только кэш в памяти, не трогая диск
     */
    Q_INVOKABLE void clearMemoryCache() override;
    /**
     * @brief Очистить временный кэш галереи
     */
    Q_INVOKABLE void clearTemporaryCache() override;
    Q_INVOKABLE void clearAllImages() override;
    Q_INVOKABLE bool isImageCached(const QString &imageId) const override;
    /**
     * @brief Получить путь к постоянному кэшу
     * @param imageId ID изображения
     * @return Путь к файлу или пустая строка
     */
    Q_INVOKABLE QString getLocalPath(const QString &imageId) const override;
    /**
     * @brief Получить путь к временному кэшу (для GIF)
     * @param imageId ID изображения
     * @return Путь к файлу или пустая строка
     */
    Q_INVOKABLE QString getTemporaryLocalPath(const QString &imageId) const override;
    Q_INVOKABLE QVariantMap getImageInfo(const QString &imageId) const override;
    Q_INVOKABLE double getCacheSizeMB() const override;
    /**
     * @brief Получить размер изображения в байтах
     * @param imageId ID изображения
     * @return Размер в байтах или 0
     */
    Q_INVOKABLE qint64 getImageSize(const QString &imageId) const override;
    /**
     * @brief Получить размер изображения в МБ
     * @param imageId ID изображения
     * @return Размер в мегабайтах или 0.0
     */
    Q_INVOKABLE double getImageSizeMB(const QString &imageId) const override;
    
    // Установить менеджеры
    /**
     * @brief Установить менеджер кэширования
     * @param cacheManager Указатель на CacheManager
     */
    void setCacheManager(CacheManager *cacheManager);
    /**
     * @brief Установить менеджер блокировок
     * @param lockManager Указатель на LockManager
     */
    void setLockManager(LockManager *lockManager);
    /**
     * @brief Установить менеджер ресурсов
     * @param resourceManager Указатель на ResourceManager
     */
    void setResourceManager(ResourceManager *resourceManager);
    /**
     * @brief Установить менеджер избранного
     * @param favoriteManager Указатель на FavoriteManager
     */
    void setFavoriteManager(FavoriteManager *favoriteManager);
    /**
     * @brief Установить менеджер истории
     * @param historyManager Указатель на HistoryManager
     */
    void setHistoryManager(HistoryManager *historyManager);
    
    // Download to file
    Q_INVOKABLE void saveImageToFile(const QString &imageId, const QString &filePath) override;
    
    // Image data access
    QImage getImage(const QString &imageId) const override;
    QByteArray getImageData(const QString &imageId) const override;
    QList<ImageInfo> getAllImages() const override;
    
    /**
     * @brief Обновить временную метку изображения (используется HistoryManager)
     * @param imageId ID изображения
     * @note Дополнительный метод, не в интерфейсе
     */
    void updateImageTimestamp(const QString &imageId);
    
    // Add image from API response
    void addImage(const ImageInfo &info) override;
    
    /**
     * @brief Обеспечить наличие изображения во временном кэше (автоматически при отображении)
     * @param imageId ID изображения
     */
    Q_INVOKABLE void ensureTemporaryCached(const QString &imageId) override;
    
signals:
    void cachedCountChanged();
    void totalCountChanged();
    void isDownloadingChanged();
    void downloadProgressChanged();
    void imageAdded(const ImageInfo &info);
    void imageCached(const QString &imageId);
    void imagesCleared();
    void downloadError(const QString &imageId, const QString &error);
    void imageSaved(const QString &imageId, const QString &path);
    
private slots:
    void onDownloadFinished(QNetworkReply *reply);
    void onDownloadProgress(qint64 bytesReceived, qint64 bytesTotal);
    
private:
    void setIsDownloading(bool downloading);
    void setDownloadProgress(double progress);
    bool isDuplicate(const QString &url) const;
    void cleanupOldImages();  // Remove old images from memory
    
    // Вспомогательные методы для очистки памяти (устранение дублирования кода)
    bool shouldRemoveImage(const ImageInfo &img, bool checkAge = false, qint64 maxAge = 0, qint64 currentTime = 0) const;
    QList<int> findImagesToRemove(int removeCount, bool checkAge = false, qint64 maxAge = 0, int maxCheck = -1) const;
    void removeImagesByIndices(const QList<int> &indicesToRemove);
    
    // Вспомогательные методы для получения мьютексов через LockManager
    QMutex* getMutex() const;
    QMutex* getStateMutex() const;
    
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
    QPointer<FavoriteManager> m_favoriteManager;  // Менеджер избранного
    QPointer<HistoryManager> m_historyManager;  // Менеджер истории
    QList<ImageInfo> m_images;
    QMap<QString, int> m_imageIndexMap;  // imageId -> index in m_images для O(1) поиска
    QTimer *m_cleanupTimer;
    QSet<QString> m_urlHashes;  // For duplicate detection
    QMap<QNetworkReply*, QString> m_pendingDownloads;
    QSet<QNetworkReply*> m_temporaryDownloads;  // Временные загрузки для галереи (не обрабатываются в onDownloadFinished)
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
    
    // Константы вынесены в Constants.h
};

#endif // IMAGEMANAGER_H

