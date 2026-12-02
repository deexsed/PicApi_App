#ifndef CACHEMANAGER_H
#define CACHEMANAGER_H

#include <QObject>
#include <QCache>
#include <QSet>
#include <QMap>
#include <QList>
#include <QMutex>
#include <QThreadPool>
#include <QByteArray>
#include <QString>
#include <QImage>
#include <QSqlDatabase>
#include <QUrl>
#include <optional>
#include <QSqlQuery>
#include <QPointer>
#include <functional>
#include "../core/interfaces/ICacheManager.h"
#include "../core/Constants.h"

class LockManager;
class ProgressManager;

/**
 * @brief Менеджер кэширования изображений на основе SQLite
 * 
 * Отвечает за:
 * - Кэширование в памяти (миниатюры)
 * - Кэширование в SQLite БД (полные изображения и миниатюры как BLOB с zlib сжатием)
 * - Управление размером кэша
 * - Автоматическую очистку старых данных
 */
class CacheManager : public ICacheManager
{
    Q_OBJECT
    Q_PROPERTY(int memoryCacheCount READ memoryCacheCount NOTIFY memoryCacheCountChanged)
    Q_PROPERTY(double diskCacheSizeMB READ diskCacheSizeMB NOTIFY diskCacheSizeChanged)
    Q_PROPERTY(qint64 memoryCacheSize READ memoryCacheSize NOTIFY memoryCacheSizeChanged)
    Q_PROPERTY(double temporaryCacheSizeMB READ temporaryCacheSizeMB NOTIFY temporaryCacheSizeChanged)
    Q_PROPERTY(int temporaryCacheCount READ temporaryCacheCount NOTIFY temporaryCacheCountChanged)
    
public:
    explicit CacheManager(QObject *parent = nullptr);
    ~CacheManager() override;
    
    // Основные операции кэширования (синхронные - для внутреннего использования)
    bool saveToCache(const QString &imageId, const QByteArray &data) override;
    QByteArray loadFromCache(const QString &imageId) const override;
    QByteArray loadFromMemoryCache(const QString &imageId) const;  // Дополнительный метод, не в интерфейсе
    
    // Асинхронные операции кэширования (рекомендуется использовать)
    void saveToCacheAsync(const QString &imageId, const QByteArray &data) override;
    void loadFromCacheAsync(const QString &imageId, std::function<void(const QByteArray&)> callback) const override;
    
    // Временный кэш для галереи (очищается при выходе)
    bool saveToTemporaryCache(const QString &imageId, const QByteArray &data, bool isGif = false) override;
    void saveToTemporaryCacheAsync(const QString &imageId, const QByteArray &data, bool isGif = false) override;
    QByteArray loadPreviewData(const QString &imageId) const;
    QSet<QString> cachedGalleryIds() const;
    Q_INVOKABLE void requestSavedImages(const QStringList &imageIds, const QString &requestId);
    Q_INVOKABLE bool requestCacheOverview();
    static QUrl temporaryGifUrl(const QString &imageId);
    static bool writeTemporaryGif(const QString &imageId, const QByteArray &data);
    QByteArray loadFromTemporaryCache(const QString &imageId, bool isGif = false) const override;
    void loadFromTemporaryCacheAsync(const QString &imageId, bool isGif, std::function<void(const QByteArray&)> callback) const;  // Дополнительный метод
    bool isTemporaryCached(const QString &imageId, bool isGif = false) const override;
    void clearTemporaryCache() override;
    void clearTemporaryCacheAsync();  // Дополнительный метод
    QString getTemporaryCachePath(const QString &imageId, bool isGif = false) const override;
    
    // Проверка наличия в кэше
    bool isCached(const QString &imageId) const override;
    bool isInMemoryCache(const QString &imageId) const;  // Дополнительный метод
    
    // Управление кэшем в памяти
    bool addToMemoryCache(const QString &imageId, const QByteArray &data);  // Дополнительный метод
    void removeFromMemoryCache(const QString &imageId);  // Дополнительный метод
    void clearMemoryCache() override;
    void clearMemoryCacheAsync();  // Дополнительный метод
    
    // Управление кэшем на диске
    void clearDiskCache() override;
    Q_INVOKABLE void clearDiskCacheAsync();
    void clearAllCache() override;
    void clearAllCacheAsync();  // Дополнительный метод
    
    // Получение путей (для совместимости, возвращают путь к БД или специальный URL)
    QString getCachePath(const QString &imageId) const override;
    
    // Установить менеджеры
    void setLockManager(LockManager *lockManager);
    void setResourceManager(class ResourceManager *resourceManager);
    void setProgressManager(class ProgressManager *progressManager);
    
    // Статистика
    int memoryCacheCount() const override;
    qint64 memoryCacheSize() const override;
    int diskCacheCount() const;  // Количество изображений в постоянном кэше (дополнительный метод)
    double diskCacheSizeMB() const override;
    double temporaryCacheSizeMB() const override;
    int temporaryCacheCount() const override;
    
    // Получение размера конкретного изображения
    Q_INVOKABLE qint64 getImageSize(const QString &imageId) const;  // Размер в байтах (сжатый)
    Q_INVOKABLE double getImageSizeMB(const QString &imageId) const;  // Размер в МБ
    
    // Получение путей кэша (для совместимости с QML, возвращают путь к БД)
    Q_INVOKABLE QString getCacheBasePath() const;
    Q_INVOKABLE QString getTemporaryCacheBasePath() const;
    Q_INVOKABLE QString getImagesCachePath() const;
    Q_INVOKABLE void openCacheFolder() const;
    Q_INVOKABLE void openTemporaryCacheFolder() const;
    
    // Очистка старых файлов (переименовано для совместимости, очищает старые записи в БД)
    void cleanupOldFiles(int keepImages = Constants::DEFAULT_CLEANUP_KEEP_IMAGES);
    void cleanupOldFilesAsync(int keepImages = Constants::DEFAULT_CLEANUP_KEEP_IMAGES);
    
    // Автоочистка временного кэша по размеру и времени
    void enforceTemporaryCacheLimits();
    void enforceTemporaryCacheLimitsAsync();
    
    // Автоочистка постоянного дискового кэша при превышении 2 ГБ
    void enforceDiskCacheLimits();
    void enforceDiskCacheLimitsAsync();
    
private:
    QMutex* getMutex() const;
    QByteArray loadTemporaryData(const QString &imageId, std::optional<bool> isGif) const;
    bool ensureSchema(QSqlDatabase &database) const;

    // Работа с БД
    bool saveToDatabase(const QString &tableName, const QString &imageId, const QByteArray &data);
    QByteArray loadFromDatabase(const QString &tableName, const QString &imageId) const;
    bool existsInDatabase(const QString &tableName, const QString &imageId) const;
    void clearAllCacheImpl();
    void clearTemporaryCacheImpl();
    void queueGifCacheCleanup(bool allCaches);
    bool clearTemporaryGifFiles();
    bool m_cacheOverviewPending = false;
    bool clearTables(const QStringList &tables);
    qint64 getTableSize(const QString &tableName) const;
    int getTableCount(const QString &tableName) const;
    
    // Батчинг операций БД для улучшения производительности
    struct BatchItem {
        QString tableName;
        QString imageId;
        QByteArray data;
    };
    bool saveBatchToDatabase(const QList<BatchItem> &items);  // Сохранить несколько изображений в одной транзакции
    
    // Сжатие/распаковка с zlib
    QByteArray compressData(const QByteArray &data, bool isGif = false) const;
    QByteArray decompressData(const QByteArray &compressedData) const;
    
    // Валидация имени таблицы для защиты от SQL Injection
    bool isValidTableName(const QString &tableName) const;
    
signals:
    void memoryCacheCountChanged();
    void diskCacheSizeChanged();
    void memoryCacheSizeChanged();
    void temporaryCacheSizeChanged();
    void temporaryCacheCountChanged();
    void cacheCleared();
    void temporaryGifCacheAboutToBeCleared();
    void temporaryGifCacheCleared();
    void savedImagesReady(const QString &requestId, const QStringList &ids);
    void cacheOverviewReady(const QVariantMap &overview);
    
private:
    
    // Вспомогательные методы для определения формата и оптимизации
    QString detectImageFormat(const QByteArray &data) const;
    bool hasAlphaChannel(const QImage &image) const;
    QString chooseOptimalFormat(const QImage &image, bool hasAlpha) const;
    
    // Кэш в памяти
    QCache<QString, QByteArray> m_memoryCache;
    mutable QMutex m_memoryMutex;
    
    // Константы вынесены в Constants.h
    
    QPointer<LockManager> m_lockManager;  // QPointer для автоматической проверки валидности
    QPointer<ResourceManager> m_resourceManager;  // QPointer для автоматической проверки валидности
    QPointer<ProgressManager> m_progressManager;  // QPointer для отслеживания прогресса
    mutable QMutex m_mutex;
    
    // SQLite база данных
    QString m_databasePath;
    mutable QMutex m_schemaMutex;
    mutable bool m_schemaInitialized = false;
    int m_temporarySaveCounter = 0;
    
    // Имена таблиц
    static constexpr const char* TABLE_IMAGES = "images";
    static constexpr const char* TABLE_TEMPORARY = "temporary";
    mutable QThreadPool m_fallbackPool;
};

#endif // CACHEMANAGER_H
