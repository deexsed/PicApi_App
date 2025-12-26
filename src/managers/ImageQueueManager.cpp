#include "ImageQueueManager.h"
#include "LockManager.h"
#include "ImageDownloader.h"
#include "../core/Constants.h"
#include "../core/Logger.h"
#include <QMutexLocker>

ImageQueueManager::ImageQueueManager(QObject *parent)
    : QObject(parent)
{
}

void ImageQueueManager::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
    m_cachedMutex = nullptr;  // Сбросить кэш при изменении
}

void ImageQueueManager::setImageDownloader(ImageDownloader *downloader)
{
    m_imageDownloader = downloader;
}

QMutex* ImageQueueManager::getMutex() const
{
    if (m_cachedMutex) {
        return m_cachedMutex;
    }
    
    if (m_lockManager) {
        m_cachedMutex = m_lockManager->getMutex("image_queue");
        return m_cachedMutex;
    }
    m_cachedMutex = const_cast<QMutex*>(&m_mutex);
    return m_cachedMutex;
}

void ImageQueueManager::enqueue(const QString &imageId)
{
    if (imageId.isEmpty()) {
        return;
    }
    
    QMutexLocker locker(getMutex());
    
    // Проверка дубликата
    if (m_queue.contains(imageId)) {
        return;
    }
    
    // Ограничение размера очереди - удаляем старые элементы с конца при превышении лимита
    while (m_queue.size() >= Constants::MAX_DOWNLOAD_QUEUE_SIZE) {
        QString removed = m_queue.takeLast();  // Удаляем с конца, не с начала
        LOG_DEBUG(Logger::CATEGORY_GENERAL, 
            QString("ImageQueueManager: queue overflow, removed last: %1").arg(removed));
    }
    
    m_queue.append(imageId);
    int size = m_queue.size();
    locker.unlock();
    emit queueSizeChanged(size);
}

void ImageQueueManager::enqueuePriority(const QString &imageId)
{
    if (imageId.isEmpty()) {
        return;
    }
    
    QMutexLocker locker(getMutex());
    
    // Проверка дубликата - если уже есть, переместить в начало
    int existingIndex = m_queue.indexOf(imageId);
    if (existingIndex >= 0) {
        m_queue.removeAt(existingIndex);
    }
    
    // Ограничение размера очереди
    while (m_queue.size() >= Constants::MAX_DOWNLOAD_QUEUE_SIZE) {
        m_queue.takeLast();
    }
    
    // Добавить в начало очереди
    m_queue.prepend(imageId);
    int size = m_queue.size();
    locker.unlock();
    emit queueSizeChanged(size);
}

void ImageQueueManager::prioritize(const QString &imageId)
{
    if (imageId.isEmpty()) {
        return;
    }
    
    QMutexLocker locker(getMutex());
    
    int existingIndex = m_queue.indexOf(imageId);
    if (existingIndex > 0) {
        // Переместить в начало
        m_queue.removeAt(existingIndex);
        m_queue.prepend(imageId);
    }
}

void ImageQueueManager::dequeue(const QString &imageId)
{
    QMutexLocker locker(getMutex());
    if (m_queue.removeOne(imageId)) {
        locker.unlock();
        emit queueSizeChanged(m_queue.size());
    }
}

void ImageQueueManager::remove(const QString &imageId)
{
    dequeue(imageId);
}

bool ImageQueueManager::contains(const QString &imageId) const
{
    QMutexLocker locker(getMutex());
    return m_queue.contains(imageId);
}

void ImageQueueManager::clear()
{
    QMutexLocker locker(getMutex());
    m_queue.clear();
    locker.unlock();
    emit queueSizeChanged(0);
}

int ImageQueueManager::count() const
{
    QMutexLocker locker(getMutex());
    return m_queue.size();
}

void ImageQueueManager::processQueue(std::function<void(const QString&, const QString&, bool)> downloadCallback)
{
    if (!m_imageDownloader || !downloadCallback) {
        return;
    }
    
    // Проверить, есть ли место для новых загрузок
    if (m_imageDownloader->isDownloading() && 
        m_imageDownloader->downloadProgress() >= 1.0) {
        // Все загрузки завершены
        return;
    }
    
    QStringList nextIds;
    {
        QMutexLocker locker(getMutex());
        // Запустить загрузки до лимита
        while (!m_queue.isEmpty() && 
               (!m_imageDownloader->isDownloading() || 
                m_imageDownloader->downloadProgress() < 1.0)) {
            nextIds.append(m_queue.takeFirst());
        }
    }
    
    // Запустить загрузки вне мьютекса
    for (const QString &imageId : nextIds) {
        // Вызвать callback для получения информации об изображении и запуска загрузки
        // Callback должен вызвать downloadCallback с полной информацией
        downloadCallback(imageId, QString(), false);  // Будет обновлено в ImageManager
    }
    
    if (!nextIds.isEmpty()) {
        QMutexLocker locker(getMutex());
        emit queueSizeChanged(m_queue.size());
    }
}

