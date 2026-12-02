#ifndef IMAGEDOWNLOADER_H
#define IMAGEDOWNLOADER_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QHash>
#include <QDeadlineTimer>
#include <QTimer>
#include <QUrl>
#include <functional>
#include <QMap>
#include <QSet>
#include <QMutex>
#include <QPointer>
#include <memory>
#include "../core/interfaces/IImageDownloader.h"
#include "../core/Constants.h"
#include "../utils/ImagePreview.h"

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
    void requestPreview(const QString &imageId, const QUrl &url, bool highPriority);
    void releasePreview(const QString &imageId);
    void prioritizePreview(const QString &imageId);
    void saveImageToFile(const QString &imageId, const QString &url, const QString &filePath) override;
    void saveImageToFolder(const QString &imageId, const QUrl &url, const QString &directory);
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
    void exportFailed(const QString &imageId, const QString &error);
    void previewFinished(const QString &imageId, const ImagePreview &preview);
    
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
        quint64 generation = 0;
    };
    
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
    QNetworkAccessManager m_previewNetwork;
    QNetworkAccessManager m_exportNetwork;
    QPointer<CacheManager> m_cacheManager;
    QPointer<LockManager> m_lockManager;
    QPointer<ResourceManager> m_resourceManager;
    
    // Управление загрузками
    QMap<QNetworkReply*, DownloadInfo> m_pendingDownloads;
    struct PreviewRequest {
        QString imageId;
        QUrl url;
        bool highPriority;
    };
    struct ActivePreview {
        QUrl origin;
        bool highPriority;
        QNetworkReply *reply = nullptr;
    };

    QSet<QString> m_requestedPreviews;
    QHash<QString, ActivePreview> m_activePreviews;
    QList<PreviewRequest> m_previewQueue;
    QTimer m_previewPump;
    void processPreviewQueue();
    void fetchPreview(const PreviewRequest &request, quint64 generation, QDeadlineTimer deadline,
                      bool useHttp2 = true, bool canRetry = true);
    void finishPreview(const QString &imageId, const ImagePreview &preview, bool published = false);
    void runPreviewWork(std::function<void()> work);
    void saveImage(const QString &imageId, const QUrl &url, const QString &destination, bool folder);
    void fetchExport(const QString &imageId, const QUrl &url, const QString &destination, bool folder);
    void reportExportFailure(const QString &imageId, const QString &error, bool folder);
    void writeExport(const QString &imageId, const QString &destination, bool folder, const QByteArray &data);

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
    quint64 m_generation = 0;
};

#endif // IMAGEDOWNLOADER_H

