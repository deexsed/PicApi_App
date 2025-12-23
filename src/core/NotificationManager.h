#ifndef NOTIFICATIONMANAGER_H
#define NOTIFICATIONMANAGER_H

#include <QObject>
#include <QString>
#include <QDateTime>
#include <QMutex>
#include <QPointer>
#include "../managers/LockManager.h"

/**
 * @brief Менеджер уведомлений для отображения ошибок и сообщений пользователю
 * 
 * Поддерживает различные типы уведомлений:
 * - Error: Критические ошибки
 * - Warning: Предупреждения
 * - Info: Информационные сообщения
 * - Success: Успешные операции
 */
class NotificationManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int notificationCount READ notificationCount NOTIFY notificationCountChanged)
    
public:
    enum NotificationType {
        Error = 0,
        Warning = 1,
        Info = 2,
        Success = 3
    };
    Q_ENUM(NotificationType)
    
    struct Notification {
        QString id;
        NotificationType type;
        QString title;
        QString message;
        QDateTime timestamp;
        int duration; // В миллисекундах, 0 = не скрывать автоматически
        bool isRead;
    };
    
    explicit NotificationManager(QObject *parent = nullptr);
    ~NotificationManager() override = default;
    
    void setLockManager(LockManager *lockManager);
    
    // Показать уведомление
    Q_INVOKABLE QString showNotification(NotificationType type, const QString &title, const QString &message, int durationMs = 5000);
    Q_INVOKABLE QString showError(const QString &title, const QString &message, int durationMs = 7000);
    Q_INVOKABLE QString showWarning(const QString &title, const QString &message, int durationMs = 5000);
    Q_INVOKABLE QString showInfo(const QString &title, const QString &message, int durationMs = 4000);
    Q_INVOKABLE QString showSuccess(const QString &title, const QString &message, int durationMs = 3000);
    
    // Управление уведомлениями
    Q_INVOKABLE void dismissNotification(const QString &id);
    Q_INVOKABLE void dismissAll();
    Q_INVOKABLE void markAsRead(const QString &id);
    Q_INVOKABLE void markAllAsRead();
    
    // Получение уведомлений
    Q_INVOKABLE QVariantList getNotifications() const;
    Q_INVOKABLE QVariantMap getNotification(const QString &id) const;
    Q_INVOKABLE int getUnreadCount() const;
    
    int notificationCount() const { return m_notifications.size(); }
    
signals:
    void notificationAdded(const QString &id, NotificationType type, const QString &title, const QString &message);
    void notificationDismissed(const QString &id);
    void notificationRead(const QString &id);
    void notificationCountChanged();
    void allNotificationsDismissed();
    
private:
    QString generateId() const;
    QMutex* getMutex() const;
    
    QList<Notification> m_notifications;
    QPointer<LockManager> m_lockManager;
    mutable QMutex m_mutex;
    
    static const int MAX_NOTIFICATIONS = 50; // Максимальное количество уведомлений
};

#endif // NOTIFICATIONMANAGER_H

