#ifndef CACHEMANAGER_H
#define CACHEMANAGER_H

#include <QObject>
#include <QCache>
#include <QMap>
#include <QMutex>
#include <QByteArray>
#include <QString>
#include <QImage>

class LockManager;

/**
 * @brief Менеджер кэширования изображений
 * 
 * Отвечает за:
 * - Кэширование в памяти (миниатюры)
 * - Кэширование на диске (полные изображения и миниатюры)
 * - Управление размером кэша
 * - Автоматическую очистку старых данных
 */
class CacheManager : public QObject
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
    
    // Основные операции кэширования
    bool saveToCache(const QString &imageId, const QByteArray &data);
    bool saveThumbnailToCache(const QString &imageId, const QByteArray &data);
    QByteArray loadFromCache(const QString &imageId) const;
    QByteArray loadThumbnailFromCache(const QString &imageId) const;
    QByteArray loadFromMemoryCache(const QString &imageId) const;
    
    // Временный кэш для галереи (очищается при выходе)
    bool saveToTemporaryCache(const QString &imageId, const QByteArray &data, bool isGif = false);
    QByteArray loadFromTemporaryCache(const QString &imageId, bool isGif = false) const;
    bool isTemporaryCached(const QString &imageId, bool isGif = false) const;
    void clearTemporaryCache();
    QString getTemporaryCachePath(const QString &imageId, bool isGif = false) const;
    
    // Проверка наличия в кэше
    bool isCached(const QString &imageId) const;
    bool isThumbnailCached(const QString &imageId) const;
    bool isInMemoryCache(const QString &imageId) const;
    
    // Управление кэшем в памяти
    void addToMemoryCache(const QString &imageId, const QByteArray &data);
    void removeFromMemoryCache(const QString &imageId);
    void clearMemoryCache();
    
    // Управление кэшем на диске
    void clearDiskCache();
    void clearAllCache();
    
    // Получение путей
    QString getCachePath(const QString &imageId) const;
    QString getThumbnailCachePath(const QString &imageId) const;
    
    // Установить LockManager
    void setLockManager(LockManager *lockManager);
    
    // Статистика
    int memoryCacheCount() const;
    qint64 memoryCacheSize() const;
    double diskCacheSizeMB() const;
    double temporaryCacheSizeMB() const;  // Размер временного кэша
    int temporaryCacheCount() const;  // Количество файлов во временном кэше
    
    // Получение путей кэша
    Q_INVOKABLE QString getCacheBasePath() const;  // Базовый путь кэша
    Q_INVOKABLE QString getTemporaryCacheBasePath() const;  // Путь временного кэша
    Q_INVOKABLE QString getImagesCachePath() const;  // Путь постоянного кэша изображений
    Q_INVOKABLE QString getThumbnailsCachePath() const;  // Путь кэша миниатюр
    Q_INVOKABLE void openCacheFolder() const;  // Открыть папку кэша в файловом менеджере
    Q_INVOKABLE void openTemporaryCacheFolder() const;  // Открыть папку временного кэша
    
    // Очистка старых файлов
    void cleanupOldFiles(int keepImages = 200, int keepThumbnails = 300);
    
private:
    // Вспомогательный метод для получения мьютекса через LockManager
    QMutex* getMutex() const;
    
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
    
    // Кэш в памяти
    QCache<QString, QByteArray> m_memoryCache;
    QMap<QString, qint64> m_memoryCacheSizes;  // Размер каждого элемента в памяти
    qint64 m_totalMemoryCacheSize = 0;
    
    // Настройки
    static constexpr int MAX_MEMORY_CACHE_ITEMS = 20;  // Максимум элементов в памяти
    static constexpr qint64 MAX_MEMORY_CACHE_SIZE = 20 * 1024 * 1024;  // 20 МБ лимит
    static constexpr int MAX_THUMBNAIL_SIZE = 800;  // Максимальный размер миниатюры
    
    LockManager *m_lockManager = nullptr;  // Менеджер блокировок
    mutable QMutex m_mutex;  // Внутренний мьютекс (fallback если LockManager не установлен)
    
    // Пути кэша
    QString m_cacheBaseDir;
    QString m_imagesDir;
    QString m_thumbnailsDir;
    QString m_temporaryDir;  // Временный кэш для галереи
};

#endif // CACHEMANAGER_H

