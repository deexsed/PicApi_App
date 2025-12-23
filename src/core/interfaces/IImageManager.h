#ifndef IIMAGEMANAGER_H
#define IIMAGEMANAGER_H

#include <QObject>
#include <QImage>
#include <QByteArray>
#include <QString>
#include <QVariantMap>
#include <QList>

// Forward declaration для ImageInfo (определен в ApiManager.h)
struct ImageInfo;

/**
 * @brief Интерфейс для менеджера изображений
 * 
 * Определяет контракт для работы с изображениями.
 * Позволяет легко подменять реализацию для тестирования.
 */
class ICacheManager;
class ILockManager;
class IResourceManager;
class IFavoriteManager;
class IHistoryManager;

class IImageManager : public QObject
{
    Q_OBJECT
    
public:
    explicit IImageManager(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~IImageManager() = default;
    
    // Свойства
    /**
     * @brief Получить количество закэшированных изображений
     * @return Количество изображений в кэше
     */
    virtual int cachedCount() const = 0;
    
    /**
     * @brief Получить общее количество изображений
     * @return Общее количество загруженных изображений
     */
    virtual int totalCount() const = 0;
    
    /**
     * @brief Проверить, выполняется ли загрузка
     * @return true если идет загрузка изображений
     */
    virtual bool isDownloading() const = 0;
    
    /**
     * @brief Получить прогресс загрузки
     * @return Прогресс от 0.0 до 1.0
     */
    virtual double downloadProgress() const = 0;
    
    // Управление загрузкой
    /**
     * @brief Загрузить изображение по ID
     * @param imageId ID изображения для загрузки
     */
    virtual void downloadImage(const QString &imageId) = 0;
    
    /**
     * @brief Загрузить все изображения из очереди
     */
    virtual void downloadAllPending() = 0;
    
    /**
     * @brief Очистить весь кэш (память и диск)
     */
    virtual void clearCache() = 0;
    
    /**
     * @brief Очистить только кэш в памяти
     */
    virtual void clearMemoryCache() = 0;
    
    /**
     * @brief Очистить временный кэш галереи
     */
    virtual void clearTemporaryCache() = 0;
    
    /**
     * @brief Очистить все изображения из памяти
     */
    virtual void clearAllImages() = 0;
    
    // Проверка и получение информации
    /**
     * @brief Проверить, закэшировано ли изображение
     * @param imageId ID изображения
     * @return true если изображение в кэше
     */
    virtual bool isImageCached(const QString &imageId) const = 0;
    
    /**
     * @brief Получить локальный путь к постоянному кэшу
     * @param imageId ID изображения
     * @return Путь к файлу или пустая строка
     */
    virtual QString getLocalPath(const QString &imageId) const = 0;
    
    /**
     * @brief Получить локальный путь к временному кэшу (для GIF)
     * @param imageId ID изображения
     * @return Путь к файлу или пустая строка
     */
    virtual QString getTemporaryLocalPath(const QString &imageId) const = 0;
    
    /**
     * @brief Получить информацию об изображении
     * @param imageId ID изображения
     * @return Карта с метаданными изображения
     */
    virtual QVariantMap getImageInfo(const QString &imageId) const = 0;
    
    /**
     * @brief Получить размер кэша в МБ
     * @return Размер кэша в мегабайтах
     */
    virtual double getCacheSizeMB() const = 0;
    
    /**
     * @brief Получить размер изображения в байтах
     * @param imageId ID изображения
     * @return Размер в байтах или 0
     */
    virtual qint64 getImageSize(const QString &imageId) const = 0;
    
    /**
     * @brief Получить размер изображения в МБ
     * @param imageId ID изображения
     * @return Размер в мегабайтах или 0.0
     */
    virtual double getImageSizeMB(const QString &imageId) const = 0;
    
    // Работа с файлами
    /**
     * @brief Сохранить изображение в файл
     * @param imageId ID изображения
     * @param filePath Путь для сохранения
     */
    virtual void saveImageToFile(const QString &imageId, const QString &filePath) = 0;
    
    // Доступ к данным изображений
    /**
     * @brief Получить изображение как QImage
     * @param imageId ID изображения
     * @return QImage объект или пустое изображение
     */
    virtual QImage getImage(const QString &imageId) const = 0;
    
    /**
     * @brief Получить данные изображения как QByteArray
     * @param imageId ID изображения
     * @return Данные изображения или пустой массив
     */
    virtual QByteArray getImageData(const QString &imageId) const = 0;
    
    /**
     * @brief Получить все изображения
     * @return Список всех изображений
     */
    virtual QList<ImageInfo> getAllImages() const = 0;
    
    // Добавление изображений
    /**
     * @brief Добавить изображение из API ответа
     * @param info Информация об изображении
     */
    virtual void addImage(const ImageInfo &info) = 0;
    
    // Временный кэш
    /**
     * @brief Обеспечить наличие изображения во временном кэше
     * @param imageId ID изображения
     * @note Автоматически загружает изображение, если его нет в кэше
     */
    virtual void ensureTemporaryCached(const QString &imageId) = 0;
    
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
};

#endif // IIMAGEMANAGER_H

