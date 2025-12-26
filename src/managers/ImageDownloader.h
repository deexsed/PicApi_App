#ifndef IMAGEDOWNLOADER_H
#define IMAGEDOWNLOADER_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QMap>
#include <QSet>
#include <QMutex>
#include <QPointer>
#include <memory>
#include "../core/interfaces/IImageDownloader.h"
#include "../core/Constants.h"

class CacheManager;
class LockManager;
class ResourceManager;

/**
 * @brief Компонент для загрузки изображений из сети
 * 
 * Отвечает за:
 * - Управление очередью загрузок изображений
 * - Параллельная загрузка (лимит: MAX_CONCURRENT_DOWNLOADS = 3)
 * - Отслеживание прогресса загрузок
 * - Обработка ошибок сети
 * - Валидация загруженных данных
 * - Сохранение в кэш и файлы
 * 
 * Принцип Single Responsibility: отвечает только за загрузку изображений из сети.
 */
class ImageDownloader : public IImageDownloader
{
    Q_OBJECT
    Q_PROPERTY(bool isDownloading READ isDownloading NOTIFY isDownloadingChanged)
    Q_PROPERTY(double downloadProgress READ downloadProgress NOTIFY downloadProgressChanged)
    
public:
    explicit ImageDownloader(QObject *parent = nullptr);
    ~ImageDownloader() override = default;
    
    // Реализация интерфейса IImageDownloader
    void downloadImage(const QString &imageId, const QString &url, bool isGif = false) override;
    void downloadToTemporaryCache(const QString &imageId, const QString &url, bool isGif = false) override;
    
    /**
     * @brief Приоритезировать загрузку - переместить в начало очереди
     * Используется для видимых изображений
     */
    void prioritizeDownload(const QString &imageId);
    void saveImageToFile(const QString &imageId, const QString &url, const QString &filePath) override;
    bool isDownloading() const override;
    double downloadProgress() const override;
    void cancelAllDownloads() override;
    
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
    
signals:
    // Дополнительные сигналы для внутреннего использования
    void temporaryCacheDownloaded(const QString &imageId, const QByteArray &data);
    
private slots:
    void onDownloadFinished(QNetworkReply *reply);
    void onDownloadProgress(qint64 bytesReceived, qint64 bytesTotal);
    
private:
    /**
     * @brief Структура для хранения информации о загрузке
     */
    struct DownloadInfo {
        QString imageId;
        QString url;
        bool isGif;
        bool isTemporary;
        QString filePath;  // Для сохранения в файл
    };
    
    void setIsDownloading(bool downloading);
    void setDownloadProgress(double progress);
    
    /**
     * @brief Обработать успешную загрузку изображения
     * @param info Информация о загрузке
     * @param data Данные изображения
     */
    void processDownloadedImage(const DownloadInfo &info, const QByteArray &data);
    
    /**
     * @brief Валидировать данные изображения
     * @param data Данные для валидации
     * @param isGif Флаг, является ли изображение GIF
     * @return true если данные валидны
     */
    bool validateImageData(const QByteArray &data, bool isGif = false) const;
    
    /**
     * @brief Получить размеры изображения
     * @param data Данные изображения
     * @return Размеры изображения
     */
    QSize getImageSize(const QByteArray &data) const;
    
    /**
     * @brief Получить мьютекс для потокобезопасности
     */
    QMutex* getMutex() const;
    
    /**
     * @brief Получить мьютекс для состояния
     */
    QMutex* getStateMutex() const;
    
    std::unique_ptr<QNetworkAccessManager> m_networkManager;
    QPointer<CacheManager> m_cacheManager;
    QPointer<LockManager> m_lockManager;
    QPointer<ResourceManager> m_resourceManager;
    
    // Управление загрузками
    QMap<QNetworkReply*, DownloadInfo> m_pendingDownloads;
    QSet<QNetworkReply*> m_temporaryDownloads;  // Временные загрузки для галереи
    QSet<QString> m_activeDownloads;  // Отслеживание активных загрузок по imageId (для предотвращения дублирования)
    
    // Очередь временных загрузок для последовательной загрузки
    QList<DownloadInfo> m_temporaryQueue;
    static constexpr int MAX_CONCURRENT_TEMPORARY_DOWNLOADS = 5;  // Максимум параллельных загрузок
    
    /**
     * @brief Обработать очередь временных загрузок
     */
    void processTemporaryQueue();
    
    /**
     * @brief Запустить загрузку из очереди
     */
    void startTemporaryDownload(const DownloadInfo &info);
    
    // Внутренние мьютексы (fallback если LockManager не установлен)
    mutable QMutex m_mutex;
    mutable QMutex m_stateMutex;
    
    // Кэшированные мьютексы для оптимизации
    mutable QMutex *m_cachedMutex = nullptr;
    mutable QMutex *m_cachedStateMutex = nullptr;
    
    // Состояние загрузки
    bool m_isDownloading = false;
    double m_downloadProgress = 0.0;
    int m_completedDownloads = 0;
    int m_totalDownloads = 0;
};

#endif // IMAGEDOWNLOADER_H

