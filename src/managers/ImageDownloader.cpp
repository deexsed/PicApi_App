#include "ImageDownloader.h"
#include "CacheManager.h"
#include "LockManager.h"
#include "ResourceManager.h"
#include "../core/Logger.h"
#include "../core/Profiler.h"
#include <QNetworkRequest>
#include <QMutexLocker>
#include <QTimer>
#include <QBuffer>
#include <QImageReader>
#include <QImageWriter>
#include <QFile>
#include <QSize>

ImageDownloader::ImageDownloader(QObject *parent)
    : IImageDownloader(parent)
    , m_networkManager(std::make_unique<QNetworkAccessManager>(this))
{
    connect(m_networkManager.get(), &QNetworkAccessManager::finished,
            this, &ImageDownloader::onDownloadFinished);
}

void ImageDownloader::setCacheManager(CacheManager *cacheManager)
{
    m_cacheManager = cacheManager;
}

void ImageDownloader::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
    // Сбросить кэш мьютексов при изменении LockManager
    m_cachedMutex = nullptr;
    m_cachedStateMutex = nullptr;
}

void ImageDownloader::setResourceManager(ResourceManager *resourceManager)
{
    m_resourceManager = resourceManager;
}

QMutex* ImageDownloader::getMutex() const
{
    // Кэшируем мьютекс для оптимизации (избегаем частых вызовов LockManager)
    if (m_cachedMutex) {
        return m_cachedMutex;
    }
    
    if (m_lockManager) {
        m_cachedMutex = m_lockManager->getMutex("image_downloader");
        return m_cachedMutex;
    }
    m_cachedMutex = const_cast<QMutex*>(&m_mutex);
    return m_cachedMutex;
}

QMutex* ImageDownloader::getStateMutex() const
{
    // Кэшируем мьютекс для оптимизации (избегаем частых вызовов LockManager)
    if (m_cachedStateMutex) {
        return m_cachedStateMutex;
    }
    
    if (m_lockManager) {
        m_cachedStateMutex = m_lockManager->getMutex("image_downloader_state");
        return m_cachedStateMutex;
    }
    m_cachedStateMutex = const_cast<QMutex*>(&m_stateMutex);
    return m_cachedStateMutex;
}

void ImageDownloader::downloadImage(const QString &imageId, const QString &url, bool isGif)
{
    if (url.isEmpty()) {
        LOG_WARNING(Logger::CATEGORY_IMAGE, QString("Empty URL for image %1").arg(imageId));
        return;
    }
    
    // Проверить, не загружается ли уже
    {
        QMutexLocker locker(getMutex());
        // Проверить активные загрузки (только не временные)
        int activeDownloads = 0;
        for (const auto &info : m_pendingDownloads.values()) {
            if (info.imageId == imageId && !info.isTemporary) {
                return;  // Уже загружается
            }
            if (!info.isTemporary) {
                ++activeDownloads;
            }
        }
        
        // Если достигнут лимит одновременных загрузок, не начинать новую
        if (activeDownloads >= Constants::MAX_CONCURRENT_DOWNLOADS) {
            return;  // Достигнут лимит, очередь управляется в ImageManager
        }
    }
    
    // Начать загрузку
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "PicAPI/1.0");
    
    QNetworkReply *reply = m_networkManager->get(request);
    
    DownloadInfo info;
    info.imageId = imageId;
    info.url = url;
    info.isGif = isGif;
    info.isTemporary = false;
    
    {
        QMutexLocker locker(getMutex());
        m_pendingDownloads.insert(reply, info);
    }
    
    connect(reply, &QNetworkReply::downloadProgress,
            this, &ImageDownloader::onDownloadProgress);
    
    {
        QMutexLocker stateLocker(getStateMutex());
        if (!m_isDownloading) {
            ++m_totalDownloads;
            stateLocker.unlock();
            setIsDownloading(true);
        }
    }
}

void ImageDownloader::downloadToTemporaryCache(const QString &imageId, const QString &url, bool isGif)
{
    if (url.isEmpty()) {
        return;
    }
    
    // Проверить, не загружается ли уже (включая временные загрузки)
    {
        QMutexLocker locker(getMutex());
        // Проверить активные загрузки по imageId
        if (m_activeDownloads.contains(imageId)) {
            return;  // Уже загружается
        }
        // Проверить очередь
        for (const auto &queuedInfo : m_temporaryQueue) {
            if (queuedInfo.imageId == imageId) {
                return;  // Уже в очереди
            }
        }
    }
    
    // Если уже есть в постоянном кэше, скопировать во временный
    if (m_cacheManager && m_cacheManager->isCached(imageId)) {
        QByteArray cachedData = m_cacheManager->loadFromCache(imageId);
        if (!cachedData.isEmpty()) {
            // Сохранить во временный кэш асинхронно
            m_cacheManager->saveToTemporaryCacheAsync(imageId, cachedData, isGif);
            return;
        }
    }
    
    DownloadInfo info;
    info.imageId = imageId;
    info.url = url;
    info.isGif = isGif;
    info.isTemporary = true;
    
    // Добавить в очередь и запустить обработку
    {
        QMutexLocker locker(getMutex());
        m_temporaryQueue.append(info);
    }
    
    processTemporaryQueue();
}

void ImageDownloader::prioritizeDownload(const QString &imageId)
{
    if (imageId.isEmpty()) {
        return;
    }
    
    QMutexLocker locker(getMutex());
    
    // Найти в очереди и переместить в начало
    for (int i = 1; i < m_temporaryQueue.size(); ++i) {
        if (m_temporaryQueue.at(i).imageId == imageId) {
            DownloadInfo info = m_temporaryQueue.takeAt(i);
            m_temporaryQueue.prepend(info);
            break;
        }
    }
}

void ImageDownloader::processTemporaryQueue()
{
    QList<DownloadInfo> toStart;
    
    {
        QMutexLocker locker(getMutex());
        
        // Проверить количество активных временных загрузок
        int activeTemporary = m_temporaryDownloads.size();
        
        // Запустить загрузки до лимита
        while (!m_temporaryQueue.isEmpty() && activeTemporary < MAX_CONCURRENT_TEMPORARY_DOWNLOADS) {
            toStart.append(m_temporaryQueue.takeFirst());
            ++activeTemporary;
        }
    }
    
    // Запустить загрузки вне мьютекса
    for (const DownloadInfo &info : toStart) {
        startTemporaryDownload(info);
    }
}

void ImageDownloader::startTemporaryDownload(const DownloadInfo &downloadInfo)
{
    // Загрузить из сети
    QNetworkRequest request(downloadInfo.url);
    request.setRawHeader("User-Agent", "PicAPI/1.0");
    
    QNetworkReply *reply = m_networkManager->get(request);
    
    // Копируем данные для захвата лямбдой
    QString imageId = downloadInfo.imageId;
    bool isGif = downloadInfo.isGif;
    
    {
        QMutexLocker locker(getMutex());
        m_temporaryDownloads.insert(reply);
        m_pendingDownloads.insert(reply, downloadInfo);
        m_activeDownloads.insert(downloadInfo.imageId);  // Отметить как активную загрузку
    }
    
    // Обработчик завершения загрузки для временного кэша
    connect(reply, &QNetworkReply::finished, this, [this, imageId, reply, isGif]() {
        if (!reply) {
            return;
        }
        
        // Проверить, что это временная загрузка
        bool isTemporary = false;
        DownloadInfo info;
        {
            QMutexLocker locker(getMutex());
            isTemporary = m_temporaryDownloads.contains(reply);
            if (isTemporary) {
                m_temporaryDownloads.remove(reply);
                auto it = m_pendingDownloads.find(reply);
                if (it != m_pendingDownloads.end()) {
                    info = it.value();
                    m_pendingDownloads.erase(it);
                    m_activeDownloads.remove(info.imageId);  // Удалить из активных загрузок
                }
            }
        }
        
        if (!isTemporary) {
            // Это не временная загрузка, пусть обработает onDownloadFinished
            reply->deleteLater();
            return;
        }
        
        // Сохранить данные и ошибку до deleteLater (критично для безопасности)
        QNetworkReply::NetworkError error = reply->error();
        QByteArray data;
        if (error == QNetworkReply::NoError) {
            data = reply->readAll();
        }
        reply->deleteLater();
        
        if (error != QNetworkReply::NoError) {
            // Ошибка загрузки - не критично для временного кэша
            // Запустить следующую загрузку из очереди
            QTimer::singleShot(0, this, [this]() { processTemporaryQueue(); });
            return;
        }
        
        if (data.isEmpty()) {
            // Запустить следующую загрузку из очереди
            QTimer::singleShot(0, this, [this]() { processTemporaryQueue(); });
            return;
        }
        
        // Валидация и сохранение в фоновом потоке
        if (m_resourceManager) {
            // Оптимизация: используем std::move для избежания лишних копий
            QByteArray dataCopy = data;
            m_resourceManager->runInBackground([this, imageId, data = std::move(dataCopy), isGif]() mutable {
                // Валидация изображения (для GIF и обычных изображений)
                bool isValid = validateImageData(data, isGif);
                
                if (isValid && m_cacheManager) {
                    // Сохранить во временный кэш с учетом типа изображения
                    m_cacheManager->saveToTemporaryCache(imageId, data, isGif);
                    // Эмитировать сигнал для уведомления (move data в лямбду)
                    QTimer::singleShot(0, this, [this, imageId, data = std::move(data)]() mutable {
                        emit temporaryCacheDownloaded(imageId, data);
                    });
                }
                // Запустить следующую загрузку из очереди (в главном потоке)
                QTimer::singleShot(0, this, [this]() { processTemporaryQueue(); });
            });
        } else {
            // Fallback на синхронную валидацию
            bool isValid = validateImageData(data, isGif);
            
            if (isValid && m_cacheManager) {
                m_cacheManager->saveToTemporaryCacheAsync(imageId, data, isGif);
                emit temporaryCacheDownloaded(imageId, data);
            }
            // Запустить следующую загрузку из очереди
            processTemporaryQueue();
        }
    }, Qt::QueuedConnection);
}

void ImageDownloader::saveImageToFile(const QString &imageId, const QString &url, const QString &filePath)
{
    PROFILE_OPERATION_INFO(QString("Save image to file: %1").arg(imageId), Logger::CATEGORY_IMAGE);
    
    if (url.isEmpty()) {
        LOG_ERROR(Logger::CATEGORY_IMAGE, QString("Empty URL for image %1").arg(imageId));
        emit downloadError(imageId, "Empty URL");
        return;
    }
    
    // Загрузить полноразмерное изображение из сети
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "PicAPI/1.0");
    
    QNetworkReply *reply = m_networkManager->get(request);
    
    DownloadInfo info;
    info.imageId = imageId;
    info.url = url;
    info.isGif = false;
    info.isTemporary = false;
    info.filePath = filePath;
    
    {
        QMutexLocker locker(getMutex());
        m_pendingDownloads.insert(reply, info);
    }
    
    connect(reply, &QNetworkReply::finished, this, [this, imageId, filePath, reply]() {
        if (!reply) {
            return;
        }
        
        // Сохранить данные и ошибку до deleteLater (критично для безопасности)
        QNetworkReply::NetworkError error = reply->error();
        QString errorString = reply->errorString();
        QByteArray data;
        if (error == QNetworkReply::NoError) {
            data = reply->readAll();
        }
        
        {
            QMutexLocker locker(getMutex());
            m_pendingDownloads.remove(reply);
        }
        
        reply->deleteLater();
        
        if (error != QNetworkReply::NoError) {
            LOG_ERROR(Logger::CATEGORY_IMAGE, QString("Save error for image %1: %2").arg(imageId, errorString));
            emit downloadError(imageId, errorString);
            return;
        }
        
        if (data.isEmpty()) {
            LOG_WARNING(Logger::CATEGORY_IMAGE, QString("Empty response when saving image %1").arg(imageId));
            emit downloadError(imageId, "Empty response");
            return;
        }
        
        // Валидация изображения
        if (!validateImageData(data)) {
            LOG_WARNING(Logger::CATEGORY_IMAGE, QString("Invalid image data when saving %1").arg(imageId));
            emit downloadError(imageId, "Invalid image data");
            return;
        }
        
        // Сохранить файл в фоновом потоке
        if (m_resourceManager) {
            m_resourceManager->runInBackground([this, imageId, filePath, data]() {
                PROFILE_OPERATION(QString("Write file: %1").arg(filePath), Logger::CATEGORY_IMAGE);
                
                QFile file(filePath);
                bool success = false;
                QString errorString;
                
                if (file.open(QIODevice::WriteOnly)) {
                    if (file.write(data) == data.size()) {
                        file.close();
                        success = true;
                    } else {
                        errorString = "Failed to write all data";
                    }
                } else {
                    errorString = file.errorString();
                }
                
                // Вернуться в главный поток для эмиссии сигналов
                QTimer::singleShot(0, this, [this, imageId, filePath, success, errorString]() {
                    if (success) {
                        LOG_INFO(Logger::CATEGORY_IMAGE, 
                            QString("Image successfully saved to file: %1 -> %2").arg(imageId, filePath));
                        emit imageSaved(imageId, filePath);
                    } else {
                        LOG_ERROR(Logger::CATEGORY_IMAGE, QString("Cannot write to file for %1: %2").arg(imageId, errorString));
                        emit downloadError(imageId, "Cannot write to file: " + errorString);
                    }
                });
            });
        } else {
            // Fallback на синхронное сохранение
            QFile file(filePath);
            if (file.open(QIODevice::WriteOnly)) {
                file.write(data);
                file.close();
                LOG_INFO(Logger::CATEGORY_IMAGE, 
                    QString("Image successfully saved to file: %1 -> %2").arg(imageId, filePath));
                emit imageSaved(imageId, filePath);
            } else {
                LOG_ERROR(Logger::CATEGORY_IMAGE, QString("Cannot write to file for %1: %2").arg(imageId, file.errorString()));
                emit downloadError(imageId, "Cannot write to file: " + file.errorString());
            }
        }
    });
}

bool ImageDownloader::isDownloading() const
{
    QMutexLocker locker(getStateMutex());
    return m_isDownloading;
}

double ImageDownloader::downloadProgress() const
{
    QMutexLocker locker(getStateMutex());
    return m_downloadProgress;
}

void ImageDownloader::cancelAllDownloads()
{
    QMutexLocker locker(getMutex());
    
    // Отменить все активные загрузки
    for (auto it = m_pendingDownloads.begin(); it != m_pendingDownloads.end(); ++it) {
        QNetworkReply *reply = it.key();
        if (reply) {
            reply->abort();
            reply->deleteLater();
        }
    }
    
    m_pendingDownloads.clear();
    m_temporaryDownloads.clear();
    m_activeDownloads.clear();  // Очистить активные загрузки
    
    {
        QMutexLocker stateLocker(getStateMutex());
        m_isDownloading = false;
        m_downloadProgress = 0.0;
        m_completedDownloads = 0;
        m_totalDownloads = 0;
    }
    
    emit isDownloadingChanged();
    emit downloadProgressChanged();
}

void ImageDownloader::onDownloadFinished(QNetworkReply *reply)
{
    if (!reply) {
        return;
    }
    
    // Проверить, не является ли это временной загрузкой
    {
        QMutexLocker locker(getMutex());
        if (m_temporaryDownloads.contains(reply)) {
            // Это временная загрузка, она обрабатывается в своей лямбде
            return;
        }
    }
    
    auto it = m_pendingDownloads.find(reply);
    if (it == m_pendingDownloads.end()) {
        reply->deleteLater();
        return;
    }
    
    // Сохранить данные и ошибку до deleteLater (критично для безопасности)
    QNetworkReply::NetworkError error = reply->error();
    QString errorString = reply->errorString();
    QByteArray data;
    if (error == QNetworkReply::NoError) {
        data = reply->readAll();
    }
    
    // Удалить reply после сохранения всех необходимых данных
    reply->deleteLater();
    
    DownloadInfo info = it.value();
    m_pendingDownloads.erase(it);
    m_activeDownloads.remove(info.imageId);  // Удалить из активных загрузок
    
    // Обновить счетчик завершенных загрузок (только для не временных)
    if (!info.isTemporary) {
        QMutexLocker stateLocker(getStateMutex());
        ++m_completedDownloads;
    }
    
    if (error != QNetworkReply::NoError) {
        LOG_ERROR(Logger::CATEGORY_IMAGE, QString("Download error for image %1: %2").arg(info.imageId, errorString));
        emit downloadError(info.imageId, errorString);
        
        // Обновить прогресс (только для не временных загрузок)
        if (!info.isTemporary) {
            QMutexLocker stateLocker(getStateMutex());
            if (m_totalDownloads > 0) {
                setDownloadProgress(static_cast<double>(m_completedDownloads) / m_totalDownloads);
            }
            // Проверить, завершены ли все загрузки (только не временные)
            QMutexLocker locker(getMutex());
            bool hasActiveDownloads = false;
            for (const auto &downloadInfo : m_pendingDownloads.values()) {
                if (!downloadInfo.isTemporary) {
                    hasActiveDownloads = true;
                    break;
                }
            }
            locker.unlock();
            
            if (!hasActiveDownloads) {
                setIsDownloading(false);
                setDownloadProgress(1.0);
            }
        }
        return;
    }
    
    if (data.isEmpty()) {
        LOG_WARNING(Logger::CATEGORY_IMAGE, QString("Empty response for image %1").arg(info.imageId));
        emit downloadError(info.imageId, "Empty response");
        
        // Обновить прогресс (только для не временных загрузок)
        if (!info.isTemporary) {
            QMutexLocker stateLocker(getStateMutex());
            if (m_totalDownloads > 0) {
                setDownloadProgress(static_cast<double>(m_completedDownloads) / m_totalDownloads);
            }
            // Проверить, завершены ли все загрузки (только не временные)
            QMutexLocker locker(getMutex());
            bool hasActiveDownloads = false;
            for (const auto &downloadInfo : m_pendingDownloads.values()) {
                if (!downloadInfo.isTemporary) {
                    hasActiveDownloads = true;
                    break;
                }
            }
            locker.unlock();
            
            if (!hasActiveDownloads) {
                setIsDownloading(false);
                setDownloadProgress(1.0);
            }
        }
        return;
    }
    
    // Обработать загруженное изображение
    processDownloadedImage(info, data);
    
    // Обновить прогресс (только для не временных загрузок)
    if (!info.isTemporary) {
        QMutexLocker stateLocker(getStateMutex());
        if (m_totalDownloads > 0) {
            setDownloadProgress(static_cast<double>(m_completedDownloads) / m_totalDownloads);
        }
        // Проверить, завершены ли все загрузки (только не временные)
        QMutexLocker locker(getMutex());
        bool hasActiveDownloads = false;
        for (const auto &downloadInfo : m_pendingDownloads.values()) {
            if (!downloadInfo.isTemporary) {
                hasActiveDownloads = true;
                break;
            }
        }
        locker.unlock();
        
        if (!hasActiveDownloads) {
            setIsDownloading(false);
            setDownloadProgress(1.0);
        }
    }
}

void ImageDownloader::onDownloadProgress(qint64 bytesReceived, qint64 bytesTotal)
{
    Q_UNUSED(bytesReceived)
    Q_UNUSED(bytesTotal)
    // Можно реализовать отслеживание прогресса по каждому изображению
}

void ImageDownloader::setIsDownloading(bool downloading)
{
    QMutexLocker locker(getStateMutex());
    if (m_isDownloading != downloading) {
        m_isDownloading = downloading;
        locker.unlock();
        emit isDownloadingChanged();
    }
}

void ImageDownloader::setDownloadProgress(double progress)
{
    QMutexLocker locker(getStateMutex());
    if (qAbs(m_downloadProgress - progress) > 0.001) {
        m_downloadProgress = progress;
        locker.unlock();
        emit downloadProgressChanged();
    }
}

void ImageDownloader::processDownloadedImage(const DownloadInfo &info, const QByteArray &data)
{
    // Обработка изображения в фоновом потоке
    if (m_resourceManager) {
        // Оптимизация: используем std::move для избежания лишних копий
        QByteArray dataCopy = data;
        m_resourceManager->runInBackground([this, info, imageData = std::move(dataCopy)]() mutable {
            PROFILE_OPERATION_INFO(QString("Image processing: %1").arg(info.imageId), Logger::CATEGORY_IMAGE);
            
            // Валидация данных изображения
            if (!validateImageData(imageData, info.isGif)) {
                // Вернуться в главный поток для эмиссии ошибки
                QTimer::singleShot(0, this, [this, info]() {
                    LOG_WARNING(Logger::CATEGORY_IMAGE, QString("Invalid image data for %1").arg(info.imageId));
                    emit downloadError(info.imageId, "Invalid image data");
                });
                return;
            }
            
            // Извлечь размеры изображения
            QSize imageSize = getImageSize(imageData);
            int width = 0;
            int height = 0;
            if (imageSize.isValid() && imageSize.width() > 0 && imageSize.height() > 0) {
                width = imageSize.width();
                height = imageSize.height();
            }
            
            // Сохранить в кэш асинхронно (уже в фоновом потоке)
            if (m_cacheManager && !info.isTemporary) {
                {
                    PROFILE_OPERATION(QString("Save image to cache: %1").arg(info.imageId), Logger::CATEGORY_CACHE);
                    // Сохранить изображение
                    m_cacheManager->saveToCache(info.imageId, imageData);
                }
            }
            
            // Вернуться в главный поток для эмиссии сигналов (используем std::move)
            int dataSize = imageData.size();
            QTimer::singleShot(0, this, [this, info, width, height, dataSize, data = std::move(imageData)]() mutable {
                // Эмитировать сигналы
                LOG_INFO(Logger::CATEGORY_IMAGE, 
                    QString("Image successfully downloaded: %1 (%2x%3, %4 bytes)").arg(info.imageId).arg(width).arg(height).arg(dataSize));
                emit imageDownloaded(info.imageId, data, width, height);
            });
        });
    } else {
        // Fallback на синхронную обработку (если ResourceManager не установлен)
        QByteArray dataCopy = data;  // Создать неконстантную копию для QBuffer
        QBuffer buffer(&dataCopy);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer);
        
        if (reader.canRead()) {
            // Извлечь размеры изображения
            QSize imageSize = reader.size();
            int width = 0;
            int height = 0;
            if (imageSize.isValid() && imageSize.width() > 0 && imageSize.height() > 0) {
                width = imageSize.width();
                height = imageSize.height();
            }
            
            // Сохранить в кэш асинхронно, чтобы не блокировать UI
            if (m_cacheManager && !info.isTemporary) {
                m_cacheManager->saveToCacheAsync(info.imageId, data);
            }
            
            // Эмитировать сигналы
            emit imageDownloaded(info.imageId, data, width, height);
        } else {
            emit downloadError(info.imageId, "Invalid image data");
        }
    }
}

bool ImageDownloader::validateImageData(const QByteArray &data, bool isGif) const
{
    if (data.isEmpty()) {
        return false;
    }
    
    if (isGif) {
        // Для GIF проверяем заголовок файла
        return (data.size() > Constants::GIF_HEADER_SIZE && (data.startsWith("GIF87a") || data.startsWith("GIF89a")));
    } else {
        // Валидация обычного изображения через QImageReader
        QBuffer buffer;
        buffer.setData(data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer);
        return reader.canRead();
    }
}

QSize ImageDownloader::getImageSize(const QByteArray &data) const
{
    QBuffer buffer;
    buffer.setData(data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    return reader.size();
}

