#ifndef IIMAGEDOWNLOADER_H
#define IIMAGEDOWNLOADER_H

#include <QObject>
#include <QString>
#include <QByteArray>

// Forward declaration для ImageInfo (определен в ApiManager.h)
struct ImageInfo;

/**
 * @brief Интерфейс для загрузчика изображений
 * 
 * Определяет контракт для загрузки изображений из сети.
 * Позволяет легко подменять реализацию для тестирования.
 */
class IImageDownloader : public QObject
{
    Q_OBJECT
    
public:
    explicit IImageDownloader(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~IImageDownloader() = default;
    
    /**
     * @brief Загрузить изображение по URL
     * @param imageId ID изображения
     * @param url URL изображения для загрузки
     * @param isGif Флаг, является ли изображение GIF
     */
    virtual void downloadImage(const QString &imageId, const QString &url, bool isGif = false) = 0;
    
    /**
     * @brief Загрузить изображение во временный кэш
     * @param imageId ID изображения
     * @param url URL изображения для загрузки
     * @param isGif Флаг, является ли изображение GIF
     */
    virtual void downloadToTemporaryCache(const QString &imageId, const QString &url, bool isGif = false) = 0;
    
    /**
     * @brief Сохранить изображение в файл
     * @param imageId ID изображения
     * @param url URL изображения для загрузки
     * @param filePath Путь для сохранения файла
     */
    virtual void saveImageToFile(const QString &imageId, const QString &url, const QString &filePath) = 0;
    
    /**
     * @brief Проверить, выполняется ли загрузка
     * @return true если идет загрузка
     */
    virtual bool isDownloading() const = 0;
    
    /**
     * @brief Получить прогресс загрузки
     * @return Прогресс от 0.0 до 1.0
     */
    virtual double downloadProgress() const = 0;
    
    /**
     * @brief Отменить все активные загрузки
     */
    virtual void cancelAllDownloads() = 0;
    
signals:
    /**
     * @brief Сигнал об успешной загрузке изображения
     * @param imageId ID изображения
     * @param data Данные изображения
     * @param width Ширина изображения
     * @param height Высота изображения
     */
    void imageDownloaded(const QString &imageId, const QByteArray &data, int width, int height);
    
    /**
     * @brief Сигнал об ошибке загрузки
     * @param imageId ID изображения
     * @param error Описание ошибки
     */
    void downloadError(const QString &imageId, const QString &error);
    
    /**
     * @brief Сигнал об успешном сохранении изображения в файл
     * @param imageId ID изображения
     * @param filePath Путь к сохраненному файлу
     */
    void imageSaved(const QString &imageId, const QString &filePath);
    
    /**
     * @brief Сигнал об изменении состояния загрузки
     */
    void isDownloadingChanged();
    
    /**
     * @brief Сигнал об изменении прогресса загрузки
     */
    void downloadProgressChanged();
};

#endif // IIMAGEDOWNLOADER_H

