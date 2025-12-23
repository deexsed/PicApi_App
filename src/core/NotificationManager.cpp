#include "NotificationManager.h"
#include "../managers/LockManager.h"
#include "../core/Logger.h"
#include <QUuid>
#include <QDateTime>
#include <QMutexLocker>
#include <algorithm>

NotificationManager::NotificationManager(QObject *parent)
    : QObject(parent)
{
}

void NotificationManager::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
}

QMutex* NotificationManager::getMutex() const
{
    if (!m_lockManager) {
        return const_cast<QMutex*>(&m_mutex);
    }
    return m_lockManager->getMutex("NotificationManager");
}

QString NotificationManager::generateId() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString NotificationManager::showNotification(NotificationType type, const QString &title, const QString &message, int durationMs)
{
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    Notification notification;
    notification.id = generateId();
    notification.type = type;
    notification.title = title;
    notification.message = message;
    notification.timestamp = QDateTime::currentDateTime();
    notification.duration = durationMs;
    notification.isRead = false;
    
    // Добавить уведомление в начало списка
    m_notifications.prepend(notification);
    
    // Ограничить количество уведомлений
    if (m_notifications.size() > MAX_NOTIFICATIONS) {
        m_notifications = m_notifications.mid(0, MAX_NOTIFICATIONS);
    }
    
    locker.unlock();
    
    emit notificationAdded(notification.id, type, title, message);
    emit notificationCountChanged();
    
    LOG_INFO(Logger::CATEGORY_GENERAL, QString("Notification shown: %1 - %2").arg(title, message));
    
    return notification.id;
}

QString NotificationManager::showError(const QString &title, const QString &message, int durationMs)
{
    return showNotification(Error, title, message, durationMs);
}

QString NotificationManager::showWarning(const QString &title, const QString &message, int durationMs)
{
    return showNotification(Warning, title, message, durationMs);
}

QString NotificationManager::showInfo(const QString &title, const QString &message, int durationMs)
{
    return showNotification(Info, title, message, durationMs);
}

QString NotificationManager::showSuccess(const QString &title, const QString &message, int durationMs)
{
    return showNotification(Success, title, message, durationMs);
}

void NotificationManager::dismissNotification(const QString &id)
{
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    auto it = std::find_if(m_notifications.begin(), m_notifications.end(),
                          [&id](const Notification &n) { return n.id == id; });
    
    if (it != m_notifications.end()) {
        m_notifications.erase(it);
        locker.unlock();
        
        emit notificationDismissed(id);
        emit notificationCountChanged();
    }
}

void NotificationManager::dismissAll()
{
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    m_notifications.clear();
    locker.unlock();
    
    emit allNotificationsDismissed();
    emit notificationCountChanged();
}

void NotificationManager::markAsRead(const QString &id)
{
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    auto it = std::find_if(m_notifications.begin(), m_notifications.end(),
                          [&id](const Notification &n) { return n.id == id; });
    
    if (it != m_notifications.end() && !it->isRead) {
        it->isRead = true;
        locker.unlock();
        
        emit notificationRead(id);
    }
}

void NotificationManager::markAllAsRead()
{
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    bool changed = false;
    for (auto &notification : m_notifications) {
        if (!notification.isRead) {
            notification.isRead = true;
            changed = true;
        }
    }
    
    if (changed) {
        locker.unlock();
        for (const auto &notification : m_notifications) {
            emit notificationRead(notification.id);
        }
    }
}

QVariantList NotificationManager::getNotifications() const
{
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    QVariantList result;
    for (const auto &notification : m_notifications) {
        QVariantMap map;
        map["id"] = notification.id;
        map["type"] = notification.type;
        map["title"] = notification.title;
        map["message"] = notification.message;
        map["timestamp"] = notification.timestamp;
        map["duration"] = notification.duration;
        map["isRead"] = notification.isRead;
        result.append(map);
    }
    
    return result;
}

QVariantMap NotificationManager::getNotification(const QString &id) const
{
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    auto it = std::find_if(m_notifications.begin(), m_notifications.end(),
                          [&id](const Notification &n) { return n.id == id; });
    
    if (it != m_notifications.end()) {
        QVariantMap map;
        map["id"] = it->id;
        map["type"] = it->type;
        map["title"] = it->title;
        map["message"] = it->message;
        map["timestamp"] = it->timestamp;
        map["duration"] = it->duration;
        map["isRead"] = it->isRead;
        return map;
    }
    
    return QVariantMap();
}

int NotificationManager::getUnreadCount() const
{
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    int count = 0;
    for (const auto &notification : m_notifications) {
        if (!notification.isRead) {
            count++;
        }
    }
    
    return count;
}

