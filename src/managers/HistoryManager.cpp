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
#include <QJsonValue>
#include <QTimer>
#include <QSet>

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
    
    // После установки ImageManager загрузить метаданные истории
    // чтобы восстановить изображения из прошлого сеанса
    if (m_imageManager) {
        loadHistoryMeta();
    }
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
    
    // Защита от повторных вызовов - проверяем, не находится ли изображение уже в начале списка
    // Это предотвращает бесконечную рекурсию при множественных вызовах
    {
        QMutexLocker locker(getMutex());
        if (!m_history.isEmpty() && m_history.first() == imageId) {
            // Изображение уже в начале - не нужно ничего делать
            return;
        }
    }
    
    // Убедиться что изображение есть в ImageManager
    // Если нет - попробовать загрузить из метаданных истории
    if (m_imageManager) {
        const ImageInfo *existingInfo = m_imageManager->getImageInfoById(imageId);
        if (!existingInfo) {
            // Изображение не найдено в ImageManager - попробовать загрузить из метаданных
            QSettings settings;
            QByteArray metaData = settings.value("historyMeta").toByteArray();
            
            if (!metaData.isEmpty()) {
                QJsonParseError parseError;
                QJsonDocument doc = QJsonDocument::fromJson(metaData, &parseError);
                
                if (parseError.error == QJsonParseError::NoError && doc.isArray()) {
                    QJsonArray array = doc.array();
                    
                    // Найти изображение в метаданных
                    for (const QJsonValue &value : array) {
                        if (!value.isObject()) {
                            continue;
                        }
                        
                        QJsonObject obj = value.toObject();
                        if (obj["id"].toString() == imageId) {
                            // Создать ImageInfo из метаданных
                            ImageInfo info;
                            info.id = imageId;
                            info.url = obj["url"].toString();
                            info.sourceApi = obj["sourceApi"].toString();
                            info.tag = obj["tag"].toString();
                            
                            // Загрузить tags из JSON массива
                            if (obj.contains("tags") && obj["tags"].isArray()) {
                                QJsonArray tagsArray = obj["tags"].toArray();
                                for (const QJsonValue &tagValue : tagsArray) {
                                    if (tagValue.isString()) {
                                        info.tags.append(tagValue.toString());
                                    }
                                }
                            }
                            
                            info.isGif = obj["isGif"].toBool();
                            info.isNsfw = obj["isNsfw"].toBool();
                            info.width = obj["width"].toInt();
                            info.height = obj["height"].toInt();
                            info.timestamp = obj["timestamp"].toVariant().toLongLong();
                            
                            // Добавить изображение в ImageManager
                            m_imageManager->addImage(info);
                            LOG_DEBUG(Logger::CATEGORY_GENERAL, 
                                QString("Restored image %1 from history metadata").arg(imageId));
                            break;
                        }
                    }
                }
            }
        }
        
        // Обновить timestamp изображения в ImageManager
        m_imageManager->updateImageTimestamp(imageId);
    }
    
    QMutexLocker locker(getMutex());
    
    // Проверить, не находится ли изображение уже в начале списка
    if (!m_history.isEmpty() && m_history.first() == imageId) {
        // Изображение уже в начале - не нужно ничего делать
        locker.unlock();
        return;
    }
    
    // Remove if already exists (to move to front)
    m_history.removeAll(imageId);
    
    // Add to front
    m_history.prepend(imageId);
    
    // Limit history size
    while (m_history.size() > Constants::MAX_HISTORY_SIZE) {
        m_history.removeLast();
    }
    locker.unlock();
    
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

void HistoryManager::loadHistoryMeta()
{
    if (!m_imageManager) {
        return;
    }
    
    QSettings settings;
    QByteArray metaData = settings.value("historyMeta").toByteArray();
    
    if (metaData.isEmpty()) {
        return;  // Нет сохраненных метаданных
    }
    
    // Распарсить JSON с метаданными
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(metaData, &parseError);
    
    if (parseError.error != QJsonParseError::NoError) {
        LOG_WARNING(Logger::CATEGORY_GENERAL, 
            QString("Failed to parse history metadata: %1").arg(parseError.errorString()));
        return;
    }
    
    if (!doc.isArray()) {
        LOG_WARNING(Logger::CATEGORY_GENERAL, "History metadata is not an array");
        return;
    }
    
    QJsonArray array = doc.array();
    int loadedCount = 0;
    
    // Добавить изображения из метаданных в ImageManager
    for (const QJsonValue &value : array) {
        if (!value.isObject()) {
            continue;
        }
        
        QJsonObject obj = value.toObject();
        
        // Проверить, есть ли уже это изображение в ImageManager
        QString imageId = obj["id"].toString();
        if (imageId.isEmpty()) {
            continue;
        }
        
        // Если изображение уже есть в ImageManager, пропустить
        if (m_imageManager->getImageInfoById(imageId)) {
            continue;
        }
        
        // Создать ImageInfo из метаданных
        ImageInfo info;
        info.id = imageId;
        info.url = obj["url"].toString();
        info.sourceApi = obj["sourceApi"].toString();
        info.tag = obj["tag"].toString();
        
        // Загрузить tags из JSON массива
        if (obj.contains("tags") && obj["tags"].isArray()) {
            QJsonArray tagsArray = obj["tags"].toArray();
            for (const QJsonValue &tagValue : tagsArray) {
                if (tagValue.isString()) {
                    info.tags.append(tagValue.toString());
                }
            }
        }
        
        info.isGif = obj["isGif"].toBool();
        info.isNsfw = obj["isNsfw"].toBool();
        info.width = obj["width"].toInt();
        info.height = obj["height"].toInt();
        info.timestamp = obj["timestamp"].toVariant().toLongLong();
        
        // Добавить изображение в ImageManager
        m_imageManager->addImage(info);
        loadedCount++;
    }
    
    if (loadedCount > 0) {
        LOG_INFO(Logger::CATEGORY_GENERAL, 
            QString("Loaded %1 images from history metadata").arg(loadedCount));
    }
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
    
    // Оптимизация: сериализовать данные ДО передачи в фоновый поток
    // Это позволяет избежать копирования всех ImageInfo в лямбду
    QJsonArray array;
    
    for (const QString &id : historyIds) {
        // Получить ImageInfo по ID напрямую (без копирования всего списка)
        const ImageInfo *img = m_imageManager->getImageInfoById(id);
        if (img) {
            QJsonObject obj;
            obj["id"] = img->id;
            obj["url"] = img->url;
            obj["sourceApi"] = img->sourceApi;
            obj["tag"] = img->tag;
            obj["tags"] = QJsonArray::fromStringList(img->tags);
            obj["isGif"] = img->isGif;
            obj["isNsfw"] = img->isNsfw;
            obj["width"] = img->width;
            obj["height"] = img->height;
            obj["timestamp"] = img->timestamp;
            array.append(obj);
        }
    }
    
    // Передаём только сериализованную строку, а не копии ImageInfo
    QByteArray serializedData = QJsonDocument(array).toJson(QJsonDocument::Compact);
    
    // Сохранить в фоновом потоке (передаём только QByteArray ~несколько КБ вместо ~сотен КБ)
    if (m_resourceManager) {
        m_resourceManager->runInBackground([serializedData]() {
            QSettings settings;
            settings.setValue("historyMeta", serializedData);
        });
    } else {
        QSettings settings;
        settings.setValue("historyMeta", serializedData);
    }
}

