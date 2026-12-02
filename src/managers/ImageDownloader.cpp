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
#include <QDir>
#include <QSaveFile>
#include <QTemporaryFile>
#include <QSize>
#include <algorithm>
#include <chrono>
#include <utility>

ImageDownloader::ImageDownloader(QObject *parent)
    : IImageDownloader(parent)
    , m_networkManager(std::make_unique<QNetworkAccessManager>(this))
{
    connect(m_networkManager.get(), &QNetworkAccessManager::finished,
            this, &ImageDownloader::onDownloadFinished);
    m_previewPump.setSingleShot(true);
    connect(&m_previewPump, &QTimer::timeout, this, &ImageDownloader::processPreviewQueue);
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
        qCWarning(logImage).noquote() << QString("Empty URL for image %1").arg(imageId);
        return;
    }
    
    // Проверить, не загружается ли уже
    {
        QMutexLocker locker(getMutex());
        int activeDownloads = 0;
        for (const auto &info : m_pendingDownloads.values()) {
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
constexpr qsizetype maxPreviewResponseBytes = 32 * 1024 * 1024;
constexpr int exportIdleTimeoutMs = 30000;

constexpr int maxActivePreviews = 8;
constexpr int maxPreviewsPerOrigin = 4;
constexpr int maxPrefetches = 2;
constexpr int previewAttemptTimeoutMs = 12000;
constexpr int previewTimeoutMs = 24000;

struct PreviewTransfer {
    QByteArray body;
    bool timedOut = false;
};

QUrl previewOrigin(const QUrl &url)
{
    auto origin = url.adjusted(QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment | QUrl::RemoveUserInfo);
    if (origin.port() == (origin.scheme() == QStringLiteral("https") ? 443 : 80))
        origin.setPort(-1);
    return origin;
}

bool isGifData(const QByteArray &data)
{
    return data.startsWith("GIF87a") || data.startsWith("GIF89a");
}

ImagePreview preparePreview(const QString &imageId, const QByteArray &data)
{
    const QSize previewSize(384, 288);
    auto thumbnail = decodeImage(data, previewSize);
    if (thumbnail.isNull())
        return {};

    const QSize crop = previewSize.scaled(thumbnail.size(), Qt::KeepAspectRatio);
    if (crop.isValid() && crop != thumbnail.size()) {
        thumbnail = thumbnail.copy((thumbnail.width() - crop.width()) / 2,
                                   (thumbnail.height() - crop.height()) / 2,
                                   crop.width(), crop.height());
    }
    if (thumbnail.width() > previewSize.width() || thumbnail.height() > previewSize.height())
        thumbnail = thumbnail.scaled(previewSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    const bool animated = isGifData(data);
    if (!animated) {
        return {std::move(thumbnail), QUrl(QStringLiteral("image://cached/") + imageId), false};
    }
    const QUrl url = CacheManager::temporaryGifUrl(imageId);
    if (QFileInfo(url.toLocalFile()).size() > 0 || CacheManager::writeTemporaryGif(imageId, data)) {
        return {std::move(thumbnail), url, true};
    }
    return {};
}
}

void ImageDownloader::requestPreview(const QString &imageId, const QUrl &url, bool highPriority)
{
    if (m_requestedPreviews.contains(imageId)) {
        if (highPriority) {
            prioritizePreview(imageId);
        }
        return;
    }
    m_requestedPreviews.insert(imageId);
    if (m_activePreviews.contains(imageId)) {
        return;
    }
    m_previewQueue.append({imageId, url, highPriority});
    m_previewPump.start(0);
}

void ImageDownloader::prioritizePreview(const QString &imageId)
{
    auto active = m_activePreviews.find(imageId);
    if (active != m_activePreviews.end())
        active->highPriority = true;
    const auto queued = std::find_if(m_previewQueue.begin(), m_previewQueue.end(),
        [&imageId](const PreviewRequest &request) { return request.imageId == imageId; });
    if (queued != m_previewQueue.end())
        queued->highPriority = true;
    m_previewPump.start(0);
}

void ImageDownloader::releasePreview(const QString &imageId)
{
    m_requestedPreviews.remove(imageId);
    m_previewQueue.removeIf([&imageId](const PreviewRequest &request) { return request.imageId == imageId; });
    auto *reply = m_activePreviews.value(imageId).reply;
    if (reply)
        reply->abort();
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
    while (!m_previewQueue.isEmpty() && m_activePreviews.size() < maxActivePreviews) {
        QHash<QUrl, int> activePerOrigin;
        int prefetches = 0;
        for (const auto &active : std::as_const(m_activePreviews)) {
            ++activePerOrigin[active.origin];
            prefetches += !active.highPriority;
        }
        const auto eligible = [&](const PreviewRequest &candidate) {
            return activePerOrigin.value(previewOrigin(candidate.url)) < maxPreviewsPerOrigin;
        };
        auto next = std::find_if(m_previewQueue.cbegin(), m_previewQueue.cend(), [&](const PreviewRequest &candidate) {
            return candidate.highPriority && eligible(candidate);
        });
        if (next == m_previewQueue.cend() && prefetches < maxPrefetches)
            next = std::find_if(m_previewQueue.cbegin(), m_previewQueue.cend(), eligible);
        if (next == m_previewQueue.cend())
            return;

        const auto request = m_previewQueue.takeAt(std::distance(m_previewQueue.cbegin(), next));
        m_activePreviews.insert(request.imageId, {previewOrigin(request.url), request.highPriority});
        const quint64 generation = m_generation;
        runPreviewWork([this, request, generation] {
            const auto result = m_cacheManager
                ? preparePreview(request.imageId, m_cacheManager->loadPreviewData(request.imageId))
                : ImagePreview{};
            QTimer::singleShot(0, this, [this, request, result, generation] {
                if (generation != m_generation) {
                    return;
                }
                if (!m_requestedPreviews.contains(request.imageId) || !result.source.isEmpty()) {
                    finishPreview(request.imageId, result);
                } else {
                    fetchPreview(request, generation, QDeadlineTimer(previewTimeoutMs, Qt::PreciseTimer));
                }
            });
        });
    }
}

void ImageDownloader::fetchPreview(const PreviewRequest &preview, quint64 generation,
                                   QDeadlineTimer deadline, bool useHttp2, bool canRetry)
{
    if (!m_cacheManager || (preview.url.scheme() != QStringLiteral("https")
                           && preview.url.scheme() != QStringLiteral("http"))) {
        finishPreview(preview.imageId, {});
        return;
    }

    QNetworkRequest request(preview.url);
    request.setRawHeader("User-Agent", "PicAPI/1.0");
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, useHttp2);
    auto *reply = m_previewNetwork.get(request);
    m_activePreviews[preview.imageId].reply = reply;
    const auto transfer = std::make_shared<PreviewTransfer>();
    const auto timeout = std::chrono::milliseconds(std::clamp<qint64>(deadline.remainingTime(), 0, previewAttemptTimeoutMs));
    QTimer::singleShot(timeout, Qt::PreciseTimer, reply, [reply, transfer] {
        if (reply->isRunning()) {
            transfer->timedOut = true;
            reply->abort();
        }
    });
    reply->setReadBufferSize(256 * 1024);
    const auto readChunk = [reply, transfer] {
        const auto remaining = maxPreviewResponseBytes - transfer->body.size();
        const auto readable = qMin<qint64>(reply->bytesAvailable(), remaining + 1);
        if (readable > 0)
            transfer->body.append(reply->read(readable));
        return transfer->body.size() <= maxPreviewResponseBytes;
    };
    connect(reply, &QNetworkReply::readyRead, this, [reply, readChunk] {
        if (!readChunk()) {
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this,
            [this, preview, reply, transfer, readChunk, generation, deadline, useHttp2, canRetry] {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        m_activePreviews[preview.imageId].reply = nullptr;
        if (!m_requestedPreviews.contains(preview.imageId)) {
            finishPreview(preview.imageId, {});
            return;
        }
        const auto error = reply->error();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool failedHttp2 = useHttp2 && preview.url.scheme() == QStringLiteral("https")
            && (error == QNetworkReply::ProtocolFailure
                || (error == QNetworkReply::RemoteHostClosedError
                    && reply->attribute(QNetworkRequest::Http2WasUsedAttribute).toBool()));
        const bool retryable = failedHttp2 || transfer->timedOut || status == 408 || status == 502
            || status == 503 || status == 504 || error == QNetworkReply::TemporaryNetworkFailureError
            || error == QNetworkReply::RemoteHostClosedError || error == QNetworkReply::TimeoutError;
        if (canRetry && retryable && !reply->hasRawHeader("Retry-After") && !deadline.hasExpired()
            && transfer->body.size() <= maxPreviewResponseBytes) {
            fetchPreview(preview, generation, deadline, useHttp2 && !failedHttp2, false);
            return;
        }
        if (error != QNetworkReply::NoError || !readChunk()) {
            qCInfo(logImage).noquote() << "Preview transfer failed:" << preview.url.host()
                                     << "HTTP" << status << "network" << error
                                     << "timeout" << transfer->timedOut << "bytes" << transfer->body.size();
            finishPreview(preview.imageId, {});
            return;
        }
        runPreviewWork([this, preview, data = std::move(transfer->body), generation] {
            ImagePreview result = preparePreview(preview.imageId, data);
            const bool hasPreview = !result.source.isEmpty();
            const bool publishEarly = hasPreview && m_cacheManager
                && (result.animated || m_cacheManager->addToMemoryCache(preview.imageId, data));

            if (publishEarly) {
                QMetaObject::invokeMethod(this, [this, imageId = preview.imageId, result, generation] {
                    if (generation == m_generation) {
                        m_requestedPreviews.remove(imageId);
                        emit previewFinished(imageId, result);
                    }
                }, Qt::QueuedConnection);
            }

            // Keep the slot until persistence completes to bound the number of outstanding writes.
            if (hasPreview) {
                const bool persisted = m_cacheManager
                    && m_cacheManager->saveToTemporaryCache(preview.imageId, data, result.animated);
                if (!persisted && !publishEarly)
                    result = {};
            }
            QMetaObject::invokeMethod(this, [this, imageId = preview.imageId, result, generation, publishEarly] {
                if (generation == m_generation)
                    finishPreview(imageId, result, publishEarly);
            }, Qt::QueuedConnection);
        });
    });
}

void ImageDownloader::finishPreview(const QString &imageId, const ImagePreview &preview, bool published)
{
    m_activePreviews.remove(imageId);
    const bool requested = m_requestedPreviews.remove(imageId);
    if (requested || (!published && !preview.source.isEmpty())) {
        emit previewFinished(imageId, preview);
    }
    m_previewPump.start(0);
}

void ImageDownloader::saveImageToFile(const QString &imageId, const QString &url, const QString &filePath)
{
    saveImage(imageId, QUrl(url), filePath, false);
}

void ImageDownloader::saveImageToFolder(const QString &imageId, const QUrl &url, const QString &directory)
{
    saveImage(imageId, url, directory, true);
}

void ImageDownloader::saveImage(const QString &imageId, const QUrl &url, const QString &destination, bool folder)
{
    if (destination.isEmpty()) {
        reportExportFailure(imageId, tr("Missing save destination"), folder);
        return;
    }

    runPreviewWork([this, imageId, url, destination, folder] {
        const auto cached = m_cacheManager ? m_cacheManager->loadPreviewData(imageId) : QByteArray{};
        if (validateImageData(cached)) {
            writeExport(imageId, destination, folder, cached);
        } else {
            QMetaObject::invokeMethod(this, [this, imageId, url, destination, folder] {
                fetchExport(imageId, url, destination, folder);
            }, Qt::QueuedConnection);
        }
    });
}

void ImageDownloader::fetchExport(const QString &imageId, const QUrl &url, const QString &destination, bool folder)
{
    if (!url.isValid() || (url.scheme() != QStringLiteral("https") && url.scheme() != QStringLiteral("http"))) {
        reportExportFailure(imageId, tr("Invalid image URL"), folder);
        return;
    }

    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "PicAPI/1.0");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(exportIdleTimeoutMs);
    auto *reply = m_exportNetwork.get(request);
    auto chunks = std::make_shared<QList<QByteArray>>();
    reply->setReadBufferSize(256 * 1024);
    const auto readChunk = [reply, chunks] {
        if (reply->bytesAvailable() > 0)
            chunks->append(reply->readAll());
    };
    connect(reply, &QNetworkReply::readyRead, this, readChunk);
    connect(reply, &QNetworkReply::finished, this, [this, imageId, destination, folder, reply, chunks, readChunk] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            reportExportFailure(imageId, reply->errorString(), folder);
            return;
        }
        readChunk();
        runPreviewWork([this, imageId, destination, folder, chunks] {
            qsizetype size = 0;
            for (const auto &chunk : std::as_const(*chunks))
                size += chunk.size();
            QByteArray data;
            data.reserve(size);
            for (auto &chunk : *chunks) {
                data.append(chunk);
                chunk.clear();
            }
            writeExport(imageId, destination, folder, data);
        });
    });
}

void ImageDownloader::reportExportFailure(const QString &imageId, const QString &error, bool folder)
{
    if (folder)
        emit exportFailed(imageId, error);
    else
        emit downloadError(imageId, error);
}

void ImageDownloader::writeExport(const QString &imageId, const QString &destination, bool folder, const QByteArray &data)
{
    const auto report = [this, &imageId, folder](const QString &path, const QString &error) {
        QMetaObject::invokeMethod(this, [this, imageId, path, error, folder] {
            if (path.isEmpty())
                reportExportFailure(imageId, error, folder);
            else
                emit imageSaved(imageId, path);
        }, Qt::QueuedConnection);
    };

    QBuffer buffer;
    buffer.setData(data);
    buffer.open(QIODevice::ReadOnly);
    QByteArray format = QImageReader::imageFormat(&buffer);
    if (format.isEmpty() || !validateImageData(data)) {
        report({}, tr("Invalid image data"));
        return;
    }

    if (!folder) {
        QSaveFile file(destination);
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
            report({}, file.errorString());
        else
            report(destination, {});
        return;
    }

    if (format == "jpeg")
        format = "jpg";
    const QDir directory(destination);
    QTemporaryFile file(directory.filePath(QStringLiteral(".picapi-export-XXXXXX")));
    if (!file.open() || file.write(data) != data.size() || !file.flush()) {
        report({}, file.errorString());
        return;
    }
    file.close();

    for (int index = 1;; ++index) {
        const QString suffix = index == 1 ? QString{} : QStringLiteral(" (%1)").arg(index);
        const QString target = directory.filePath(imageId + suffix + u'.' + QString::fromLatin1(format));
        const QFileInfo existing(target);
        if (existing.exists() || existing.isSymLink())
            continue;
        if (file.rename(target)) {
            file.setAutoRemove(false);
            report(target, {});
            return;
        }
        const QFileInfo afterRename(target);
        if (!afterRename.exists() && !afterRename.isSymLink()) {
            report({}, file.errorString());
            return;
        }
    }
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
    m_previewPump.stop();
    QList<QNetworkReply *> replies;
    {
        QMutexLocker locker(getMutex());
        replies = m_pendingDownloads.keys();
        m_pendingDownloads.clear();
        for (const auto &preview : std::as_const(m_activePreviews)) {
            if (preview.reply)
                replies.append(preview.reply);
        }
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
    if (!reply) {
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
        info = it.value();
        m_pendingDownloads.erase(it);
        hasActiveDownloads = !m_pendingDownloads.isEmpty();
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
        qCWarning(logNetwork).noquote() << "Download failed for image" << info.imageId << "-" << error;
        emit downloadError(info.imageId, errorString);
    } else if (data.isEmpty()) {
        qCWarning(logImage).noquote() << QString("Empty response for image %1").arg(info.imageId);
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
            const Profiler profile([&] { return QString("Image processing: %1").arg(info.imageId); });
            
            // Валидация данных изображения
            if (!validateImageData(imageData, info.isGif)) {
                // Вернуться в главный поток для эмиссии ошибки
                QTimer::singleShot(0, this, [this, info]() {
                    if (info.generation != m_generation) {
                        return;
                    }
                    qCWarning(logImage).noquote() << QString("Invalid image data for %1").arg(info.imageId);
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
                    const Profiler profile([&] { return QString("Save image to cache: %1").arg(info.imageId); });
                    m_cacheManager->saveToCache(info.imageId, imageData);
                }
            }
            
            // Вернуться в главный поток для эмиссии сигналов (используем std::move)
            int dataSize = imageData.size();
            QTimer::singleShot(0, this, [this, info, width, height, dataSize, data = std::move(imageData)]() {
                if (info.generation != m_generation) {
                    return;
                }
                qCDebug(logImage).noquote() << QString("Image successfully downloaded: %1 (%2x%3, %4 bytes)").arg(info.imageId).arg(width).arg(height).arg(dataSize);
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
            qCWarning(logImage).noquote() << "Invalid image data for" << info.imageId;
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

