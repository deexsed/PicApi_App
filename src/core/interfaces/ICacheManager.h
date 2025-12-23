#ifndef ICACHEMANAGER_H
#define ICACHEMANAGER_H

#include <QObject>
#include <QByteArray>
#include <QString>
#include <functional>

/**
 * @brief Интерфейс для менеджера кэширования
 * 
 * Определяет контракт для работы с кэшем изображений.
 * Позволяет легко подменять реализацию для тестирования или использования альтернативных решений.
 */
class ICacheManager : public QObject
{
    Q_OBJECT
    
public:
    explicit ICacheManager(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~ICacheManager() = default;
    
    // Основные операции кэширования
    /**
     * @brief Сохранить изображение в постоянный кэш
     * @param imageId ID изображения
     * @param data Данные изображения
     * @return true если успешно сохранено
     */
    virtual bool saveToCache(const QString &imageId, const QByteArray &data) = 0;
    
    /**
     * @brief Сохранить миниатюру в постоянный кэш
     * @param imageId ID изображения
     * @param data Данные миниатюры
     * @return true если успешно сохранено
     */
    virtual bool saveThumbnailToCache(const QString &imageId, const QByteArray &data) = 0;
    
    /**
     * @brief Загрузить изображение из постоянного кэша
     * @param imageId ID изображения
     * @return Данные изображения или пустой массив
     */
    virtual QByteArray loadFromCache(const QString &imageId) const = 0;
    
    /**
     * @brief Загрузить миниатюру из постоянного кэша
     * @param imageId ID изображения
     * @return Данные миниатюры или пустой массив
     */
    virtual QByteArray loadThumbnailFromCache(const QString &imageId) const = 0;
    
    // Асинхронные операции
    /**
     * @brief Сохранить изображение в постоянный кэш асинхронно
     * @param imageId ID изображения
     * @param data Данные изображения
     */
    virtual void saveToCacheAsync(const QString &imageId, const QByteArray &data) = 0;
    
    /**
     * @brief Сохранить миниатюру в постоянный кэш асинхронно
     * @param imageId ID изображения
     * @param data Данные миниатюры
     */
    virtual void saveThumbnailToCacheAsync(const QString &imageId, const QByteArray &data) = 0;
    
    /**
     * @brief Загрузить изображение из постоянного кэша асинхронно
     * @param imageId ID изображения
     * @param callback Функция обратного вызова с данными
     */
    virtual void loadFromCacheAsync(const QString &imageId, std::function<void(const QByteArray&)> callback) const = 0;
    
    /**
     * @brief Загрузить миниатюру из постоянного кэша асинхронно
     * @param imageId ID изображения
     * @param callback Функция обратного вызова с данными
     */
    virtual void loadThumbnailFromCacheAsync(const QString &imageId, std::function<void(const QByteArray&)> callback) const = 0;
    
    // Временный кэш
    /**
     * @brief Сохранить изображение во временный кэш
     * @param imageId ID изображения
     * @param data Данные изображения
     * @param isGif true если это GIF изображение
     * @return true если успешно сохранено
     */
    virtual bool saveToTemporaryCache(const QString &imageId, const QByteArray &data, bool isGif = false) = 0;
    
    /**
     * @brief Сохранить изображение во временный кэш асинхронно
     * @param imageId ID изображения
     * @param data Данные изображения
     * @param isGif true если это GIF изображение
     */
    virtual void saveToTemporaryCacheAsync(const QString &imageId, const QByteArray &data, bool isGif = false) = 0;
    
    /**
     * @brief Загрузить изображение из временного кэша
     * @param imageId ID изображения
     * @param isGif true если это GIF изображение
     * @return Данные изображения или пустой массив
     */
    virtual QByteArray loadFromTemporaryCache(const QString &imageId, bool isGif = false) const = 0;
    
    /**
     * @brief Проверить наличие изображения во временном кэше
     * @param imageId ID изображения
     * @param isGif true если это GIF изображение
     * @return true если изображение в кэше
     */
    virtual bool isTemporaryCached(const QString &imageId, bool isGif = false) const = 0;
    
    /**
     * @brief Очистить временный кэш
     */
    virtual void clearTemporaryCache() = 0;
    
    /**
     * @brief Получить путь к файлу во временном кэше
     * @param imageId ID изображения
     * @param isGif true если это GIF изображение
     * @return Путь к файлу или пустая строка
     */
    virtual QString getTemporaryCachePath(const QString &imageId, bool isGif = false) const = 0;
    
    // Проверка наличия в кэше
    /**
     * @brief Проверить наличие изображения в постоянном кэше
     * @param imageId ID изображения
     * @return true если изображение в кэше
     */
    virtual bool isCached(const QString &imageId) const = 0;
    
    /**
     * @brief Проверить наличие миниатюры в постоянном кэше
     * @param imageId ID изображения
     * @return true если миниатюра в кэше
     */
    virtual bool isThumbnailCached(const QString &imageId) const = 0;
    
    // Управление кэшем
    /**
     * @brief Очистить кэш в памяти
     */
    virtual void clearMemoryCache() = 0;
    
    /**
     * @brief Очистить кэш на диске
     */
    virtual void clearDiskCache() = 0;
    
    /**
     * @brief Очистить весь кэш (память и диск)
     */
    virtual void clearAllCache() = 0;
    
    // Получение путей
    /**
     * @brief Получить путь к файлу в постоянном кэше
     * @param imageId ID изображения
     * @return Путь к файлу или специальный URL
     */
    virtual QString getCachePath(const QString &imageId) const = 0;
    
    /**
     * @brief Получить путь к миниатюре в постоянном кэше
     * @param imageId ID изображения
     * @return Путь к файлу или специальный URL
     */
    virtual QString getThumbnailCachePath(const QString &imageId) const = 0;
    
    // Статистика
    /**
     * @brief Получить количество элементов в кэше памяти
     * @return Количество элементов
     */
    virtual int memoryCacheCount() const = 0;
    
    /**
     * @brief Получить размер кэша памяти в байтах
     * @return Размер в байтах
     */
    virtual qint64 memoryCacheSize() const = 0;
    
    /**
     * @brief Получить размер дискового кэша в МБ
     * @return Размер в мегабайтах
     */
    virtual double diskCacheSizeMB() const = 0;
    
    /**
     * @brief Получить размер временного кэша в МБ
     * @return Размер в мегабайтах
     */
    virtual double temporaryCacheSizeMB() const = 0;
    
    /**
     * @brief Получить количество элементов во временном кэше
     * @return Количество элементов
     */
    virtual int temporaryCacheCount() const = 0;
    
signals:
    void memoryCacheCountChanged();
    void diskCacheSizeChanged();
    void memoryCacheSizeChanged();
    void temporaryCacheSizeChanged();
    void temporaryCacheCountChanged();
    void cacheCleared();
};

#endif // ICACHEMANAGER_H

