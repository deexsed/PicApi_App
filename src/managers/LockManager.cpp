#include "LockManager.h"
#include <QDebug>
#include <QDateTime>
#include <QMutexLocker>
#include <QThread>
#include <QVariantList>
#include <algorithm>

LockManager::LockManager(QObject *parent)
    : QObject(parent)
{
}

LockManager::~LockManager()
{
    clear();
}

QMutex* LockManager::getMutex(const QString &resourceName)
{
    QMutexLocker locker(&m_managerMutex);
    
    auto it = m_locks.find(resourceName);
    if (it == m_locks.end()) {
        LockInfo info;
        info.mutex = std::make_unique<QMutex>();
        info.priority = getResourcePriority(resourceName);
        it = m_locks.emplace(resourceName, std::move(info)).first;
    }
    
    return it->second.mutex.get();
}

QReadWriteLock* LockManager::getReadWriteLock(const QString &resourceName)
{
    QMutexLocker locker(&m_managerMutex);
    
    auto it = m_locks.find(resourceName);
    if (it == m_locks.end()) {
        LockInfo info;
        info.readWriteLock = std::make_unique<QReadWriteLock>();
        info.priority = getResourcePriority(resourceName);
        it = m_locks.emplace(resourceName, std::move(info)).first;
    }
    
    return it->second.readWriteLock.get();
}

bool LockManager::tryLock(const QString &resourceName, int timeoutMs)
{
    QMutex *mutex = getMutex(resourceName);
    if (!mutex) {
        return false;
    }
    
    bool locked = mutex->tryLock(timeoutMs);
    if (locked) {
        QMutexLocker managerLocker(&m_managerMutex);
        auto it = m_locks.find(resourceName);
        if (it != m_locks.end()) {
            it->second.lockCount++;
            it->second.lastLockedBy = QString("thread_%1").arg(reinterpret_cast<quintptr>(QThread::currentThread()));
            it->second.lastLockTime = QDateTime::currentMSecsSinceEpoch();
            
            checkDeadlock(resourceName);
            
            emit activeLocksChanged();
        }
    } else {
        emit lockTimeout(resourceName);
    }
    
    return locked;
}

void LockManager::lock(const QString &resourceName)
{
    QMutex *mutex = getMutex(resourceName);
    if (!mutex) {
        return;
    }
    
    mutex->lock();
    
    {
        QMutexLocker managerLocker(&m_managerMutex);
        auto it = m_locks.find(resourceName);
        if (it != m_locks.end()) {
            it->second.lockCount++;
            it->second.lastLockedBy = QString("thread_%1").arg(reinterpret_cast<quintptr>(QThread::currentThread()));
            it->second.lastLockTime = QDateTime::currentMSecsSinceEpoch();
            
            checkDeadlock(resourceName);
            
            emit activeLocksChanged();
        }
    }
}

void LockManager::unlock(const QString &resourceName)
{
    QMutex *mutex = getMutex(resourceName);
    if (!mutex) {
        return;
    }
    
    {
        QMutexLocker managerLocker(&m_managerMutex);
        auto it = m_locks.find(resourceName);
        if (it != m_locks.end()) {
            it->second.lockCount = qMax(0, it->second.lockCount - 1);
            if (it->second.lockCount == 0) {
                it->second.lastLockedBy.clear();
                it->second.lastLockTime = 0;
            }
            emit activeLocksChanged();
        }
    }
    
    mutex->unlock();
}

bool LockManager::tryReadLock(const QString &resourceName, int timeoutMs)
{
    QReadWriteLock *lock = getReadWriteLock(resourceName);
    if (!lock) {
        return false;
    }
    
    bool locked = lock->tryLockForRead(timeoutMs);
    if (locked) {
        QMutexLocker managerLocker(&m_managerMutex);
        auto it = m_locks.find(resourceName);
        if (it != m_locks.end()) {
            it->second.readLockCount++;
            it->second.lastLockedBy = QString("thread_%1").arg(reinterpret_cast<quintptr>(QThread::currentThread()));
            it->second.lastLockTime = QDateTime::currentMSecsSinceEpoch();
            
            emit activeLocksChanged();
        }
    } else {
        emit lockTimeout(resourceName);
    }
    
    return locked;
}

void LockManager::readLock(const QString &resourceName)
{
    QReadWriteLock *lock = getReadWriteLock(resourceName);
    if (!lock) {
        return;
    }
    
    lock->lockForRead();
    
    {
        QMutexLocker managerLocker(&m_managerMutex);
        auto it = m_locks.find(resourceName);
        if (it != m_locks.end()) {
            it->second.readLockCount++;
            it->second.lastLockedBy = QString("thread_%1").arg(reinterpret_cast<quintptr>(QThread::currentThread()));
            it->second.lastLockTime = QDateTime::currentMSecsSinceEpoch();
            
            emit activeLocksChanged();
        }
    }
}

void LockManager::writeLock(const QString &resourceName)
{
    QReadWriteLock *lock = getReadWriteLock(resourceName);
    if (!lock) {
        return;
    }
    
    lock->lockForWrite();
    
    {
        QMutexLocker managerLocker(&m_managerMutex);
        auto it = m_locks.find(resourceName);
        if (it != m_locks.end()) {
            it->second.writeLockCount++;
            it->second.lastLockedBy = QString("thread_%1").arg(reinterpret_cast<quintptr>(QThread::currentThread()));
            it->second.lastLockTime = QDateTime::currentMSecsSinceEpoch();
            
            checkDeadlock(resourceName);
            
            emit activeLocksChanged();
        }
    }
}

void LockManager::readUnlock(const QString &resourceName)
{
    QReadWriteLock *lock = getReadWriteLock(resourceName);
    if (!lock) {
        return;
    }
    
    {
        QMutexLocker managerLocker(&m_managerMutex);
        auto it = m_locks.find(resourceName);
        if (it != m_locks.end()) {
            it->second.readLockCount = qMax(0, it->second.readLockCount - 1);
            if (it->second.readLockCount == 0 && it->second.writeLockCount == 0) {
                it->second.lastLockedBy.clear();
                it->second.lastLockTime = 0;
            }
            emit activeLocksChanged();
        }
    }
    
    lock->unlock();
}

void LockManager::writeUnlock(const QString &resourceName)
{
    QReadWriteLock *lock = getReadWriteLock(resourceName);
    if (!lock) {
        return;
    }
    
    {
        QMutexLocker managerLocker(&m_managerMutex);
        auto it = m_locks.find(resourceName);
        if (it != m_locks.end()) {
            it->second.writeLockCount = qMax(0, it->second.writeLockCount - 1);
            if (it->second.readLockCount == 0 && it->second.writeLockCount == 0) {
                it->second.lastLockedBy.clear();
                it->second.lastLockTime = 0;
            }
            emit activeLocksChanged();
        }
    }
    
    lock->unlock();
}

int LockManager::activeLocks() const
{
    QMutexLocker locker(&m_managerMutex);
    int count = 0;
    for (const auto &pair : m_locks) {
        const LockInfo &lockInfo = pair.second;
        count += lockInfo.lockCount;
        count += lockInfo.readLockCount;
        count += lockInfo.writeLockCount;
    }
    return count;
}

bool LockManager::deadlockDetected() const
{
    QMutexLocker locker(&m_managerMutex);
    qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
    
    for (const auto &pair : m_locks) {
        const LockInfo &lockInfo = pair.second;
        if (lockInfo.lastLockTime > 0) {
            qint64 lockAge = currentTime - lockInfo.lastLockTime;
            if (lockAge > DEADLOCK_TIMEOUT_MS) {
                return true;
            }
        }
    }
    
    return false;
}

QVariantMap LockManager::getLockStats() const
{
    QMutexLocker locker(&m_managerMutex);
    QVariantMap stats;
    
    int totalLocks = 0;
    int totalReadLocks = 0;
    int totalWriteLocks = 0;
    QVariantList lockDetails;
    
    for (auto it = m_locks.begin(); it != m_locks.end(); ++it) {
        const QString &name = it->first;
        const LockInfo &info = it->second;
        
        totalLocks += info.lockCount;
        totalReadLocks += info.readLockCount;
        totalWriteLocks += info.writeLockCount;
        
        QVariantMap detail;
        detail["resource"] = name;
        detail["mutexLocks"] = info.lockCount;
        detail["readLocks"] = info.readLockCount;
        detail["writeLocks"] = info.writeLockCount;
        detail["priority"] = info.priority;
        detail["lastLockedBy"] = info.lastLockedBy;
        detail["lastLockTime"] = info.lastLockTime;
        lockDetails.append(detail);
    }
    
    stats["totalLocks"] = totalLocks;
    stats["totalReadLocks"] = totalReadLocks;
    stats["totalWriteLocks"] = totalWriteLocks;
    stats["totalResources"] = m_locks.size();
    stats["deadlockDetected"] = deadlockDetected();
    stats["lockDetails"] = lockDetails;
    
    return stats;
}

void LockManager::clear()
{
    QMutexLocker locker(&m_managerMutex);
    m_locks.clear();
    emit activeLocksChanged();
}

void LockManager::checkDeadlock(const QString &resourceName)
{
    auto it = m_locks.find(resourceName);
    if (it == m_locks.end()) {
        return;
    }
    
    const LockInfo &info = it->second;
    qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
    
    // Проверить, не заблокирован ли ресурс слишком долго
    if (info.lastLockTime > 0) {
        qint64 lockAge = currentTime - info.lastLockTime;
        if (lockAge > DEADLOCK_TIMEOUT_MS) {
            emit deadlockWarning(QString("Возможный deadlock на ресурсе '%1': блокировка удерживается %2 мс")
                                  .arg(resourceName)
                                  .arg(lockAge));
        }
    }
    
    // Проверить общее количество блокировок
    int totalLocks = activeLocks();
    if (totalLocks > MAX_LOCK_COUNT) {
        emit deadlockWarning(QString("Превышено максимальное количество блокировок: %1").arg(totalLocks));
    }
}

int LockManager::getResourcePriority(const QString &resourceName) const
{
    // Определить приоритет ресурса для упорядочивания блокировок
    // Меньше значение = выше приоритет
    
    if (resourceName.contains("cache", Qt::CaseInsensitive)) {
        return 1;  // Кэш - высокий приоритет
    }
    if (resourceName.contains("image", Qt::CaseInsensitive)) {
        return 2;  // Изображения - средний приоритет
    }
    if (resourceName.contains("api", Qt::CaseInsensitive)) {
        return 3;  // API - низкий приоритет
    }
    if (resourceName.contains("resource", Qt::CaseInsensitive)) {
        return 0;  // Ресурсы - самый высокий приоритет
    }
    
    return 10;  // По умолчанию - низкий приоритет
}

QStringList LockManager::getLockOrder() const
{
    // Вернуть список ресурсов в порядке приоритета
    QList<QPair<int, QString>> sorted;
    
    for (auto it = m_locks.begin(); it != m_locks.end(); ++it) {
        sorted.append(qMakePair(it->second.priority, it->first));
    }
    
    std::sort(sorted.begin(), sorted.end(), [](const QPair<int, QString> &a, const QPair<int, QString> &b) {
        return a.first < b.first;
    });
    
    QStringList result;
    for (const auto &pair : sorted) {
        result.append(pair.second);
    }
    
    return result;
}

// Реализация ScopedLock
LockManager::ScopedLock::ScopedLock(LockManager *manager, const QString &resourceName, bool write)
    : m_manager(manager)
    , m_directMutex(nullptr)
    , m_resourceName(resourceName)
    , m_write(write)
{
    if (!m_manager) {
        return;
    }
    
    if (write) {
        QReadWriteLock *lock = m_manager->getReadWriteLock(m_resourceName);
        if (lock) {
            m_writeLocker = new QWriteLocker(lock);
            m_locked = true;
        }
    } else {
        QReadWriteLock *lock = m_manager->getReadWriteLock(m_resourceName);
        if (lock) {
            m_readLocker = new QReadLocker(lock);
            m_locked = true;
        }
    }
}

LockManager::ScopedLock::ScopedLock(QMutex *mutex, const QString &resourceName)
    : m_manager(nullptr)
    , m_directMutex(mutex)
    , m_resourceName(resourceName)
    , m_write(false)
{
    if (m_directMutex) {
        m_mutexLocker = new QMutexLocker<QMutex>(m_directMutex);
        m_locked = true;
    }
}

LockManager::ScopedLock::~ScopedLock()
{
    unlock();
}

void LockManager::ScopedLock::unlock()
{
    if (!m_locked) {
        return;
    }
    
    if (m_writeLocker) {
        delete m_writeLocker;
        m_writeLocker = nullptr;
    }
    
    if (m_readLocker) {
        delete m_readLocker;
        m_readLocker = nullptr;
    }
    
    if (m_mutexLocker) {
        delete m_mutexLocker;
        m_mutexLocker = nullptr;
    }
    
    m_locked = false;
}

