#ifndef CACHEMANAGER_H
#define CACHEMANAGER_H

#include <QObject>
#include <QCache>
#include <QMap>
#include <QList>
#include <QMutex>
#include <QByteArray>
#include <QString>
#include <QImage>
#include <QSqlDatabase>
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
    bool saveThumbnailToCache(const QString &imageId, const QByteArray &data) override;
    QByteArray loadFromCache(const QString &imageId) const override;
    QByteArray loadThumbnailFromCache(const QString &imageId) const override;
    QByteArray loadFromMemoryCache(const QString &imageId) const;  // Дополнительный метод, не в интерфейсе
    
    // Асинхронные операции кэширования (рекомендуется использовать)
    void saveToCacheAsync(const QString &imageId, const QByteArray &data) override;
    void saveThumbnailToCacheAsync(const QString &imageId, const QByteArray &data) override;
    void loadFromCacheAsync(const QString &imageId, std::function<void(const QByteArray&)> callback) const override;
    void loadThumbnailFromCacheAsync(const QString &imageId, std::function<void(const QByteArray&)> callback) const override;
    
    // Временный кэш для галереи (очищается при выходе)
    bool saveToTemporaryCache(const QString &imageId, const QByteArray &data, bool isGif = false) override;
    void saveToTemporaryCacheAsync(const QString &imageId, const QByteArray &data, bool isGif = false) override;
    QByteArray loadFromTemporaryCache(const QString &imageId, bool isGif = false) const override;
    void loadFromTemporaryCacheAsync(const QString &imageId, bool isGif, std::function<void(const QByteArray&)> callback) const;  // Дополнительный метод
    bool isTemporaryCached(const QString &imageId, bool isGif = false) const override;
    void clearTemporaryCache() override;
    void clearTemporaryCacheAsync();  // Дополнительный метод
    QString getTemporaryCachePath(const QString &imageId, bool isGif = false) const override;
    
    // Проверка наличия в кэше
    bool isCached(const QString &imageId) const override;
    bool isThumbnailCached(const QString &imageId) const override;
    bool isInMemoryCache(const QString &imageId) const;  // Дополнительный метод
    
    // Управление кэшем в памяти
    void addToMemoryCache(const QString &imageId, const QByteArray &data);  // Дополнительный метод
    void removeFromMemoryCache(const QString &imageId);  // Дополнительный метод
    void clearMemoryCache() override;
    void clearMemoryCacheAsync();  // Дополнительный метод
    
    // Управление кэшем на диске
    void clearDiskCache() override;
    void clearDiskCacheAsync();  // Дополнительный метод
    void clearAllCache() override;
    void clearAllCacheAsync();  // Дополнительный метод
    
    // Получение путей (для совместимости, возвращают путь к БД или специальный URL)
    QString getCachePath(const QString &imageId) const override;
    QString getThumbnailCachePath(const QString &imageId) const override;
    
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
    Q_INVOKABLE QString getThumbnailsCachePath() const;
    Q_INVOKABLE void openCacheFolder() const;
    Q_INVOKABLE void openTemporaryCacheFolder() const;
    
    // Очистка старых файлов (переименовано для совместимости, очищает старые записи в БД)
    void cleanupOldFiles(int keepImages = Constants::DEFAULT_CLEANUP_KEEP_IMAGES, int keepThumbnails = Constants::DEFAULT_CLEANUP_KEEP_THUMBNAILS);
    void cleanupOldFilesAsync(int keepImages = Constants::DEFAULT_CLEANUP_KEEP_IMAGES, int keepThumbnails = Constants::DEFAULT_CLEANUP_KEEP_THUMBNAILS);
    
private:
    // RAII обертка для управления соединением с БД
    class DatabaseConnectionGuard {
    public:
        DatabaseConnectionGuard(QSqlDatabase &database, QString &connectionName)
            : m_database(database)
            , m_connectionName(connectionName)
            , m_shouldClose(false)
        {
        }
        
        ~DatabaseConnectionGuard() {
            if (m_shouldClose && m_database.isOpen()) {
                m_database.close();
                if (!m_connectionName.isEmpty()) {
                    QSqlDatabase::removeDatabase(m_connectionName);
                }
            }
        }
        
        void setShouldClose(bool shouldClose) {
            m_shouldClose = shouldClose;
        }
        
        bool open() {
            if (!m_database.open()) {
                m_shouldClose = true;  // Закрыть при ошибке
                return false;
            }
            return true;
        }
        
    private:
        QSqlDatabase &m_database;
        QString &m_connectionName;
        bool m_shouldClose;
    };
    
    // Вспомогательный метод для получения мьютекса через LockManager
    QMutex* getMutex() const;
    
    // Инициализация базы данных
    bool ensureDatabaseInitialized() const;
    void closeDatabase();
    
    // Работа с БД
    bool saveToDatabase(const QString &tableName, const QString &imageId, const QByteArray &data);
    QByteArray loadFromDatabase(const QString &tableName, const QString &imageId) const;
    bool existsInDatabase(const QString &tableName, const QString &imageId) const;
    void clearTable(const QString &tableName);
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
    QByteArray compressData(const QByteArray &data) const;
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
    
private:
    void enforceMemoryLimits();
    qint64 calculateDataSize(const QByteArray &data) const;
    
    // Вспомогательные методы для определения формата и оптимизации
    QString detectImageFormat(const QByteArray &data) const;
    bool hasAlphaChannel(const QImage &image) const;
    QString chooseOptimalFormat(const QImage &image, bool hasAlpha) const;
    
    // Кэш в памяти
    QCache<QString, QByteArray> m_memoryCache;
    QMap<QString, qint64> m_memoryCacheSizes;
    qint64 m_totalMemoryCacheSize = 0;
    
    // Константы вынесены в Constants.h
    
    QPointer<LockManager> m_lockManager;  // QPointer для автоматической проверки валидности
    QPointer<ResourceManager> m_resourceManager;  // QPointer для автоматической проверки валидности
    QPointer<ProgressManager> m_progressManager;  // QPointer для отслеживания прогресса
    mutable QMutex m_mutex;
    
    // SQLite база данных
    mutable QSqlDatabase m_database;
    QString m_databasePath;
    mutable QString m_connectionName;
    mutable bool m_databaseInitialized = false;
    
    // Имена таблиц
    static constexpr const char* TABLE_IMAGES = "images";
    static constexpr const char* TABLE_THUMBNAILS = "thumbnails";
    static constexpr const char* TABLE_TEMPORARY = "temporary";
};

#endif // CACHEMANAGER_H
