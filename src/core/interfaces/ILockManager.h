#ifndef ILOCKMANAGER_H
#define ILOCKMANAGER_H

#include <QObject>
#include <QMutex>
#include <QReadWriteLock>
#include <QString>

/**
 * @brief Интерфейс для менеджера блокировок
 * 
 * Определяет контракт для работы с блокировками.
 * Позволяет легко подменять реализацию для тестирования.
 */
class ILockManager : public QObject
{
    Q_OBJECT
    
public:
    explicit ILockManager(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~ILockManager() = default;
    
    // Получить блокировку по имени ресурса
    virtual QMutex* getMutex(const QString &resourceName) = 0;
    virtual QReadWriteLock* getReadWriteLock(const QString &resourceName) = 0;
    
    // Блокировка с таймаутом (рекомендуется)
    virtual bool lock(const QString &resourceName, int timeoutMs) = 0;
    virtual void unlock(const QString &resourceName) = 0;
    
    // Чтение/запись блокировки
    virtual bool readLock(const QString &resourceName, int timeoutMs) = 0;
    virtual void readUnlock(const QString &resourceName) = 0;
    virtual bool writeLock(const QString &resourceName, int timeoutMs) = 0;
    virtual void writeUnlock(const QString &resourceName) = 0;
    
    // Статистика
    virtual int activeLocks() const = 0;
    
signals:
    void activeLocksChanged();
    void lockTimeout(const QString &resourceName);
    void deadlockDetected(const QString &resourceName);
};

#endif // ILOCKMANAGER_H

