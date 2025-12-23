#include "HistoryManager.h"
#include "LockManager.h"
#include "ResourceManager.h"
#include "ImageManager.h"
#include "ApiManager.h"
#include "../core/Logger.h"
#include <QSettings>
#include <QMutexLocker>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>

HistoryManager::HistoryManager(QObject *parent)
    : IHistoryManager(parent)
    , m_saveMetaTimer(new QTimer(this))
{
    loadHistory();
    
    // Настроить таймер для отложенного сохранения метаданных
    m_saveMetaTimer->setSingleShot(true);
    m_saveMetaTimer->setInterval(Constants::HISTORY_SAVE_META_INTERVAL_MS);
    connect(m_saveMetaTimer, &QTimer::timeout, this, &HistoryManager::saveHistoryMeta);
}

void HistoryManager::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
    m_cachedMutex = nullptr;  // Сбросить кэш при изменении
}

void HistoryManager::setResourceManager(ResourceManager *resourceManager)
{
    m_resourceManager = resourceManager;
}

void HistoryManager::setImageManager(ImageManager *imageManager)
{
    m_imageManager = imageManager;
}

QMutex* HistoryManager::getMutex() const
{
    if (m_lockManager) {
        if (!m_cachedMutex) {
            m_cachedMutex = m_lockManager->getMutex("history");
        }
        return m_cachedMutex;
    }
    return const_cast<QMutex*>(&m_mutex);
}

void HistoryManager::addToHistory(const QString &imageId)
{
    if (imageId.isEmpty()) {
        return;
    }
    
    QMutexLocker locker(getMutex());
    
    // Remove if already exists (to move to front)
    m_history.removeAll(imageId);
    
    // Add to front
    m_history.prepend(imageId);
    
    // Limit history size
    while (m_history.size() > Constants::MAX_HISTORY_SIZE) {
        m_history.removeLast();
    }
    locker.unlock();
    
    // Обновить timestamp изображения в ImageManager
    if (m_imageManager) {
        m_imageManager->updateImageTimestamp(imageId);
    }
    
    // Логирование операции
    LOG_DEBUG(Logger::CATEGORY_GENERAL, 
        QString("Image added to history: %1 (history size: %2)").arg(imageId).arg(m_history.size()));
    
    // Логирование операции
    LOG_DEBUG(Logger::CATEGORY_GENERAL, 
        QString("Image added to history: %1 (history size: %2)").arg(imageId).arg(m_history.size()));
    
    saveHistory();
    
    // Отложить сохранение метаданных, чтобы дать время ImageManager добавить изображение
    if (m_saveMetaTimer) {
        m_saveMetaTimer->stop();
        m_saveMetaTimer->start();
    } else {
        saveHistoryMeta();  // Fallback если таймер не инициализирован
    }
    
    emit historyChanged();
    emit countChanged();
}

QStringList HistoryManager::getHistoryIds() const
{
    QMutexLocker locker(getMutex());
    return m_history;
}

void HistoryManager::clearHistory()
{
    QMutexLocker locker(getMutex());
    int count = m_history.size();
    m_history.clear();
    locker.unlock();
    
    // Логирование операции
    LOG_INFO(Logger::CATEGORY_GENERAL, 
        QString("History cleared: %1 items removed").arg(count));
    
    // Сохранить в фоновом потоке
    if (m_resourceManager) {
        m_resourceManager->runInBackground([]() {
            QSettings settings;
            settings.setValue("history", QStringList());
            settings.setValue("historyMeta", QByteArray());
        });
    } else {
        saveHistory();
    }
    
    emit historyChanged();
    emit countChanged();
}

int HistoryManager::count() const
{
    QMutexLocker locker(getMutex());
    return m_history.size();
}

void HistoryManager::loadHistory()
{
    QSettings settings;
    QStringList history = settings.value("history").toStringList();
    
    QMutexLocker locker(getMutex());
    m_history = history;
}

void HistoryManager::saveHistory()
{
    QMutexLocker locker(getMutex());
    QStringList historyCopy = m_history;
    locker.unlock();
    
    QSettings settings;
    settings.setValue("history", historyCopy);
}

void HistoryManager::saveHistoryMeta()
{
    if (!m_imageManager) {
        return;
    }
    
    // Получить список ID истории
    QStringList historyIds;
    {
        QMutexLocker locker(getMutex());
        historyIds = m_history;
    }
    
    if (historyIds.isEmpty()) {
        // Очистить метаданные, если история пуста
        if (m_resourceManager) {
            m_resourceManager->runInBackground([]() {
                QSettings settings;
                settings.setValue("historyMeta", QByteArray());
            });
        } else {
            QSettings settings;
            settings.setValue("historyMeta", QByteArray());
        }
        return;
    }
    
    // Получить метаданные изображений из ImageManager
    QList<ImageInfo> images = m_imageManager->getAllImages();
    
    // Сохранить в фоновом потоке
    if (m_resourceManager) {
        m_resourceManager->runInBackground([historyIds, images]() {
            QSettings settings;
            QJsonArray array;
            
            // Сохранить метаданные только для изображений из истории
            for (const QString &id : historyIds) {
                // Найти изображение в списке
                auto it = std::find_if(images.begin(), images.end(),
                    [&id](const ImageInfo &img) { return img.id == id; });
                
                if (it != images.end()) {
                    const ImageInfo &img = *it;
                    QJsonObject obj;
                    obj["id"] = img.id;
                    obj["url"] = img.url;
                    obj["sourceApi"] = img.sourceApi;
                    obj["tag"] = img.tag;
                    obj["tags"] = QJsonArray::fromStringList(img.tags);
                    obj["isGif"] = img.isGif;
                    obj["isNsfw"] = img.isNsfw;
                    obj["width"] = img.width;
                    obj["height"] = img.height;
                    obj["timestamp"] = img.timestamp;
                    array.append(obj);
                }
            }
            
            settings.setValue("historyMeta", QJsonDocument(array).toJson(QJsonDocument::Compact));
        });
    } else {
        QSettings settings;
        QJsonArray array;
        
        for (const QString &id : historyIds) {
            auto it = std::find_if(images.begin(), images.end(),
                [&id](const ImageInfo &img) { return img.id == id; });
            
            if (it != images.end()) {
                const ImageInfo &img = *it;
                QJsonObject obj;
                obj["id"] = img.id;
                obj["url"] = img.url;
                obj["sourceApi"] = img.sourceApi;
                obj["tag"] = img.tag;
                obj["tags"] = QJsonArray::fromStringList(img.tags);
                obj["isGif"] = img.isGif;
                obj["isNsfw"] = img.isNsfw;
                obj["width"] = img.width;
                obj["height"] = img.height;
                obj["timestamp"] = img.timestamp;
                array.append(obj);
            }
        }
        
        settings.setValue("historyMeta", QJsonDocument(array).toJson(QJsonDocument::Compact));
    }
}

