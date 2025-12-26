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
class ImageProvider;
class ImageDownloader;
class ImageCollection;
class ImageCleanupStrategy;
class ImageVisibilityTracker;
class ImageMetadataPersistence;
class ImageQueueManager;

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
    /**
     * @brief Принудительно выполнить очистку памяти при необходимости
     * @note Публичный метод для вызова из ResourceManager
     */
    void requestMemoryCleanup();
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
    
    /**
     * @brief Установить провайдер изображений (для очистки кэша)
     * @param provider Указатель на ImageProvider
     */
    void setImageProvider(ImageProvider *provider);
    
    /**
     * @brief Установить загрузчик изображений
     * @param downloader Указатель на ImageDownloader
     */
    void setImageDownloader(ImageDownloader *downloader);
    
    // Download to file
    Q_INVOKABLE void saveImageToFile(const QString &imageId, const QString &filePath) override;
    
    // Image data access
    QImage getImage(const QString &imageId) const override;
    QByteArray getImageData(const QString &imageId) const override;
    QList<ImageInfo> getAllImages() const override;
    
    /**
     * @brief Получить указатель на ImageInfo по ID (для оптимизации памяти)
     * @param imageId ID изображения
     * @return Указатель на ImageInfo или nullptr если не найдено
     * @note Возвращает const указатель на внутренние данные - не сохранять надолго!
     */
    const ImageInfo* getImageInfoById(const QString &imageId) const;
    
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
    
    /**
     * @brief Отметить изображение как видимое (для оптимизации памяти)
     * @param imageId ID изображения
     */
    Q_INVOKABLE void markImageVisible(const QString &imageId);
    
    /**
     * @brief Отметить изображение как невидимое (для оптимизации памяти)
     * @param imageId ID изображения
     */
    Q_INVOKABLE void markImageInvisible(const QString &imageId);
    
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
    /**
     * @brief Обработчик успешной загрузки изображения от ImageDownloader
     */
    void onImageDownloaded(const QString &imageId, const QByteArray &data, int width, int height);
    
    /**
     * @brief Обработчик ошибки загрузки от ImageDownloader
     */
    void onDownloadError(const QString &imageId, const QString &error);
    
    /**
     * @brief Обработчик успешного сохранения изображения в файл
     */
    void onImageSaved(const QString &imageId, const QString &filePath);
    
    /**
     * @brief Обработчик загрузки во временный кэш
     */
    void onTemporaryCacheDownloaded(const QString &imageId, const QByteArray &data);
    
private:
    /**
     * @brief Очистить старые изображения из памяти
     */
    void cleanupOldImages();
    
    /**
     * @brief Загрузить метаданные кэшированных изображений
     */
    void loadCachedImages();
    
    /**
     * @brief Сохранить метаданные кэшированных изображений
     */
    void saveCachedImagesMeta();
    
    /**
     * @brief Загрузить изображение во временный кэш (делегируется ImageDownloader)
     */
    void downloadToTemporaryCache(const QString &imageId);
    
    /**
     * @brief Обработать очередь загрузок
     */
    void processDownloadQueue();
    
    /**
     * @brief Выполнить очистку при превышении лимита изображений
     */
    void performCleanupIfNeeded();
    
    // Компоненты для разделения ответственности (SOLID)
    ImageCollection *m_collection = nullptr;  // Управление коллекцией изображений
    ImageCleanupStrategy *m_cleanupStrategy = nullptr;  // Стратегия очистки изображений
    ImageVisibilityTracker *m_visibilityTracker = nullptr;  // Отслеживание видимости
    ImageMetadataPersistence *m_metadataPersistence = nullptr;  // Сохранение метаданных
    ImageQueueManager *m_queueManager = nullptr;  // Управление очередью загрузок
    
    // Зависимости
    QPointer<CacheManager> m_cacheManager;
    QPointer<LockManager> m_lockManager;
    QPointer<ResourceManager> m_resourceManager;
    QPointer<FavoriteManager> m_favoriteManager;
    QPointer<HistoryManager> m_historyManager;
    ImageProvider *m_imageProvider = nullptr;
    QPointer<ImageDownloader> m_imageDownloader;
    
    // Таймеры
    QTimer *m_cleanupTimer;
    
    // Константы вынесены в Constants.h
};

#endif // IMAGEMANAGER_H

