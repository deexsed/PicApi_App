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
#include <QFileInfo>
#include <QSize>
#include <algorithm>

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
    m_cachedMutex = nullptr;
    m_cachedStateMutex = nullptr;
}

void ImageDownloader::setResourceManager(ResourceManager *resourceManager)
{
    m_resourceManager = resourceManager;
}

QMutex* ImageDownloader::getMutex() const
{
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
        int activeDownloads = 0;
        for (const auto &info : m_pendingDownloads.values()) {
            if (!info.filePath.isEmpty()) {
                continue;
            }
            if (info.imageId == imageId) {
                return;  // Уже загружается
            }
            ++activeDownloads;
        }
        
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
    info.generation = m_generation;
    
    {
        QMutexLocker locker(getMutex());
        m_pendingDownloads.insert(reply, info);
    }
    
    connect(reply, &QNetworkReply::downloadProgress,
            this, &ImageDownloader::onDownloadProgress);
    
    bool startedBatch;
    {
        QMutexLocker stateLocker(getStateMutex());
        startedBatch = !m_isDownloading;
        if (startedBatch) {
            m_totalDownloads = 0;
            m_completedDownloads = 0;
            m_downloadProgress = 0.0;
            m_isDownloading = true;
        }
        ++m_totalDownloads;
    }
    if (startedBatch) {
        emit isDownloadingChanged();
        emit downloadProgressChanged();
    }
}

namespace {
bool isGifData(const QByteArray &data)
{
    return data.startsWith("GIF87a") || data.startsWith("GIF89a");
}

QUrl previewUrl(const QString &imageId, const QByteArray &data, bool animated)
{
    if (!animated) {
        return QUrl(QStringLiteral("image://cached/") + imageId);
    }
    const QUrl url = CacheManager::temporaryGifUrl(imageId);
    if (QFileInfo(url.toLocalFile()).size() > 0 || CacheManager::writeTemporaryGif(imageId, data)) {
        return url;
    }
    return {};
}
}

void ImageDownloader::requestPreview(const QString &imageId, const QUrl &url, bool highPriority)
{
    const auto queued = std::find_if(m_previewQueue.begin(), m_previewQueue.end(),
        [&imageId](const PreviewRequest &request) { return request.imageId == imageId; });
    if (queued != m_previewQueue.end()) {
        if (highPriority) {
            const auto request = *queued;
            m_previewQueue.erase(queued);
            m_previewQueue.prepend(request);
        }
        return;
    }
    m_requestedPreviews.insert(imageId);
    if (m_activePreviews.contains(imageId)) {
        return;
    }
    if (highPriority) {
        m_previewQueue.prepend({imageId, url});
    } else {
        m_previewQueue.append({imageId, url});
    }
    processPreviewQueue();
}

void ImageDownloader::releasePreview(const QString &imageId)
{
    m_requestedPreviews.remove(imageId);
    m_previewQueue.removeIf([&imageId](const PreviewRequest &request) { return request.imageId == imageId; });
    if (auto *reply = m_activePreviews.value(imageId)) {
        QTimer::singleShot(0, this, [this, imageId, pending = QPointer<QNetworkReply>(reply)] {
            if (pending && m_activePreviews.value(imageId) == pending && !m_requestedPreviews.contains(imageId)) {
                pending->abort();
            }
        });
    }
}

void ImageDownloader::runPreviewWork(std::function<void()> work)
{
    if (m_resourceManager) {
        m_resourceManager->runInBackground(std::move(work));
    } else {
        work();
    }
}

void ImageDownloader::processPreviewQueue()
{
    constexpr int maxActivePreviews = 6;
    while (!m_previewQueue.isEmpty() && m_activePreviews.size() < maxActivePreviews) {
        const auto request = m_previewQueue.takeFirst();
        m_activePreviews.insert(request.imageId, nullptr);
        const quint64 generation = m_generation;
        runPreviewWork([this, request, generation] {
            const auto data = m_cacheManager ? m_cacheManager->loadPreviewData(request.imageId) : QByteArray{};
            const bool animated = isGifData(data);
            const auto source = data.isEmpty() ? QUrl{} : previewUrl(request.imageId, data, animated);
            if (!source.isEmpty() && !animated) {
                m_cacheManager->addToMemoryCache(request.imageId, data);
            }
            QTimer::singleShot(0, this, [this, request, source, animated, generation] {
                if (generation != m_generation) {
                    return;
                }
                if (!m_requestedPreviews.contains(request.imageId) || !source.isEmpty()) {
                    finishPreview(request.imageId, source, animated);
                } else {
                    fetchPreview(request, generation);
                }
            });
        });
    }
}

void ImageDownloader::fetchPreview(const PreviewRequest &preview, quint64 generation)
{
    if (!m_cacheManager || (preview.url.scheme() != QStringLiteral("https")
                           && preview.url.scheme() != QStringLiteral("http"))) {
        finishPreview(preview.imageId, {}, false);
        return;
    }

    QNetworkRequest request(preview.url);
    request.setRawHeader("User-Agent", "PicAPI/1.0");
    request.setTransferTimeout(15000);
    auto *reply = m_networkManager->get(request);
    m_previewReplies.insert(reply);
    m_activePreviews[preview.imageId] = reply;
    connect(reply, &QNetworkReply::finished, this, [this, preview, reply, generation] {
        m_previewReplies.remove(reply);
        reply->deleteLater();
        if (generation != m_generation) {
            return;
        }
        m_activePreviews[preview.imageId] = nullptr;
        if (reply->error() != QNetworkReply::NoError || !m_requestedPreviews.contains(preview.imageId)) {
            finishPreview(preview.imageId, {}, false);
            return;
        }
        runPreviewWork([this, preview, data = reply->readAll(), generation] {
            const bool animated = isGifData(data);
            QUrl source;
            if (m_cacheManager && validateImageData(data, animated)
                && m_cacheManager->saveToTemporaryCache(preview.imageId, data, animated)) {
                source = previewUrl(preview.imageId, data, animated);
                if (!animated) {
                    m_cacheManager->addToMemoryCache(preview.imageId, data);
                }
            }
            QTimer::singleShot(0, this, [this, preview, source, animated, generation] {
                if (generation == m_generation) {
                    finishPreview(preview.imageId, source, animated);
                }
            });
        });
    });
}

void ImageDownloader::finishPreview(const QString &imageId, const QUrl &source, bool animated)
{
    m_activePreviews.remove(imageId);
    if (m_requestedPreviews.remove(imageId)) {
        emit previewFinished(imageId, source, animated);
    }
    processPreviewQueue();
}

void ImageDownloader::saveImageToFile(const QString &imageId, const QString &url, const QString &filePath)
{
    PROFILE_OPERATION_INFO(QString("Save image to file: %1").arg(imageId), Logger::CATEGORY_IMAGE);
    
    if (url.isEmpty()) {
        LOG_ERROR(Logger::CATEGORY_IMAGE, QString("Empty URL for image %1").arg(imageId));
        emit downloadError(imageId, "Empty URL");
        return;
    }
    
    if (filePath.isEmpty()) {
        emit downloadError(imageId, "Empty file path");
        return;
    }

    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "PicAPI/1.0");
    
    QNetworkReply *reply = m_networkManager->get(request);
    
    DownloadInfo info;
    info.imageId = imageId;
    info.url = url;
    info.isGif = false;
    info.generation = m_generation;
    info.filePath = filePath;
    
    {
        QMutexLocker locker(getMutex());
        m_pendingDownloads.insert(reply, info);
    }
    
    connect(reply, &QNetworkReply::finished, this, [this, imageId, filePath, reply]() {
        if (!reply) {
            return;
        }
        
        {
            QMutexLocker locker(getMutex());
            if (!m_pendingDownloads.remove(reply)) {
                return;
            }
        }

        QNetworkReply::NetworkError error = reply->error();
        QString errorString = reply->errorString();
        QByteArray data;
        if (error == QNetworkReply::NoError) {
            data = reply->readAll();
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
        
        if (!validateImageData(data)) {
            LOG_WARNING(Logger::CATEGORY_IMAGE, QString("Invalid image data when saving %1").arg(imageId));
            emit downloadError(imageId, "Invalid image data");
            return;
        }
        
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
    ++m_generation;
    QList<QNetworkReply *> replies;
    {
        QMutexLocker locker(getMutex());
        replies = m_pendingDownloads.keys();
        m_pendingDownloads.clear();
        replies.append(m_previewReplies.values());
        m_previewReplies.clear();
        m_activePreviews.clear();
        m_requestedPreviews.clear();
        m_previewQueue.clear();
    }
    {
        QMutexLocker stateLocker(getStateMutex());
        m_isDownloading = false;
        m_downloadProgress = 0.0;
        m_completedDownloads = 0;
        m_totalDownloads = 0;
    }

    for (QNetworkReply *reply : replies) {
        reply->abort();
        reply->deleteLater();
    }
    emit isDownloadingChanged();
    emit downloadProgressChanged();
}

void ImageDownloader::onDownloadFinished(QNetworkReply *reply)
{
    if (!reply || m_previewReplies.contains(reply)) {
        return;
    }

    DownloadInfo info;
    bool hasActiveDownloads;
    {
        QMutexLocker locker(getMutex());
        const auto it = m_pendingDownloads.find(reply);
        if (it == m_pendingDownloads.end()) {
            reply->deleteLater();
            return;
        }
        if (!it->filePath.isEmpty()) {
            return;
        }
        info = it.value();
        m_pendingDownloads.erase(it);
        hasActiveDownloads = std::any_of(m_pendingDownloads.cbegin(), m_pendingDownloads.cend(),
            [](const DownloadInfo &pending) { return pending.filePath.isEmpty(); });
    }

    const auto error = reply->error();
    const QString errorString = reply->errorString();
    const QByteArray data = error == QNetworkReply::NoError ? reply->readAll() : QByteArray{};
    reply->deleteLater();

    {
        QMutexLocker locker(getStateMutex());
        ++m_completedDownloads;
        m_isDownloading = hasActiveDownloads;
        m_downloadProgress = hasActiveDownloads && m_totalDownloads > 0
            ? static_cast<double>(m_completedDownloads) / m_totalDownloads : 1.0;
    }
    if (!hasActiveDownloads) {
        emit isDownloadingChanged();
    }
    emit downloadProgressChanged();
    if (info.generation != m_generation) {
        return;
    }

    if (error != QNetworkReply::NoError) {
        LOG_ERROR(Logger::CATEGORY_IMAGE, QString("Download error for image %1: %2").arg(info.imageId, errorString));
        emit downloadError(info.imageId, errorString);
    } else if (data.isEmpty()) {
        LOG_WARNING(Logger::CATEGORY_IMAGE, QString("Empty response for image %1").arg(info.imageId));
        emit downloadError(info.imageId, "Empty response");
    } else {
        processDownloadedImage(info, data);
    }
}

void ImageDownloader::onDownloadProgress(qint64 bytesReceived, qint64 bytesTotal)
{
    Q_UNUSED(bytesReceived)
    Q_UNUSED(bytesTotal)
    // Можно реализовать отслеживание прогресса по каждому изображению
}

void ImageDownloader::processDownloadedImage(const DownloadInfo &info, const QByteArray &data)
{
    // Обработка изображения в фоновом потоке
    if (m_resourceManager) {
        QByteArray dataCopy = data;
        m_resourceManager->runInBackground([this, info, imageData = std::move(dataCopy)]() mutable {
            PROFILE_OPERATION_INFO(QString("Image processing: %1").arg(info.imageId), Logger::CATEGORY_IMAGE);
            
            // Валидация данных изображения
            if (!validateImageData(imageData, info.isGif)) {
                // Вернуться в главный поток для эмиссии ошибки
                QTimer::singleShot(0, this, [this, info]() {
                    if (info.generation != m_generation) {
                        return;
                    }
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
            
            if (m_cacheManager) {
                {
                    PROFILE_OPERATION(QString("Save image to cache: %1").arg(info.imageId), Logger::CATEGORY_CACHE);
                    m_cacheManager->saveToCache(info.imageId, imageData);
                }
            }
            
            // Вернуться в главный поток для эмиссии сигналов (используем std::move)
            int dataSize = imageData.size();
            QTimer::singleShot(0, this, [this, info, width, height, dataSize, data = std::move(imageData)]() {
                if (info.generation != m_generation) {
                    return;
                }
                LOG_INFO(Logger::CATEGORY_IMAGE, 
                    QString("Image successfully downloaded: %1 (%2x%3, %4 bytes)").arg(info.imageId).arg(width).arg(height).arg(dataSize));
                emit imageDownloaded(info.imageId, data, width, height);
            });
        });
    } else {
        QByteArray dataCopy = data;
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
            
            if (m_cacheManager) {
                m_cacheManager->saveToCacheAsync(info.imageId, data);
            }
            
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

