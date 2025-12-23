#ifndef LOCKMANAGER_H
#define LOCKMANAGER_H

#include <QObject>
#include <QMutex>
#include <QReadWriteLock>
#include <QString>
#include <QMutexLocker>
#include <QReadLocker>
#include <QWriteLocker>
#include <QAtomicInt>
#include <memory>
#include <map>

/**
 * @brief Менеджер управления блокировками
 * 
 * Отвечает за:
 * - Централизованное управление блокировками
 * - Предотвращение deadlock'ов через упорядочивание блокировок
 * - Мониторинг состояния блокировок
 * - Управление приоритетами блокировок
 * - Автоматическое освобождение блокировок при исключениях (RAII)
 */
class LockManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int activeLocks READ activeLocks NOTIFY activeLocksChanged)
    Q_PROPERTY(bool deadlockDetected READ deadlockDetected NOTIFY deadlockDetectedChanged)
    
public:
    explicit LockManager(QObject *parent = nullptr);
    ~LockManager() override;
    
    // Получить блокировку по имени ресурса
    QMutex* getMutex(const QString &resourceName);
    QReadWriteLock* getReadWriteLock(const QString &resourceName);
    
    // RAII обертки для автоматического управления блокировками
    class ScopedLock {
    public:
        // Конструктор с LockManager и именем ресурса
        ScopedLock(LockManager *manager, const QString &resourceName, bool write = false);
        // Конструктор с QMutex* напрямую (для удобства использования)
        ScopedLock(QMutex *mutex, const QString &resourceName = QString());
        ~ScopedLock();
        
        bool isLocked() const { return m_locked; }
        void unlock();
        
    private:
        LockManager *m_manager = nullptr;
        QMutex *m_directMutex = nullptr;  // Прямой мьютекс (если используется конструктор с QMutex*)
        QString m_resourceName;
        bool m_write;
        bool m_locked = false;
        QMutexLocker<QMutex> *m_mutexLocker = nullptr;
        QWriteLocker *m_writeLocker = nullptr;
        QReadLocker *m_readLocker = nullptr;
    };
    
    // Блокировка с приоритетом (для предотвращения deadlock'ов)
    bool tryLock(const QString &resourceName, int timeoutMs = 1000);
    void lock(const QString &resourceName);  // Блокировка без таймаута (может привести к deadlock, не рекомендуется)
    /**
     * @brief Блокировка с таймаутом (рекомендуется)
     * @param resourceName Имя ресурса для блокировки
     * @param timeoutMs Таймаут в миллисекундах (рекомендуется использовать DEFAULT_LOCK_TIMEOUT_MS)
     * @return true если блокировка успешна, false при таймауте
     * @note При таймауте эмитируется сигнал lockTimeout()
     * @example if (lockManager->lock("cache", LockManager::DEFAULT_LOCK_TIMEOUT_MS)) { ... }
     */
    bool lock(const QString &resourceName, int timeoutMs);
    void unlock(const QString &resourceName);
    
    // Чтение/запись блокировки
    bool tryReadLock(const QString &resourceName, int timeoutMs = 1000);
    void readLock(const QString &resourceName);  // Блокировка без таймаута (может привести к deadlock, не рекомендуется)
    /**
     * @brief Блокировка для чтения с таймаутом (рекомендуется)
     * @param resourceName Имя ресурса для блокировки
     * @param timeoutMs Таймаут в миллисекундах (рекомендуется использовать DEFAULT_LOCK_TIMEOUT_MS)
     * @return true если блокировка успешна, false при таймауте
     * @note При таймауте эмитируется сигнал lockTimeout()
     */
    bool readLock(const QString &resourceName, int timeoutMs);
    void writeLock(const QString &resourceName);  // Блокировка без таймаута (может привести к deadlock, не рекомендуется)
    /**
     * @brief Блокировка для записи с таймаутом (рекомендуется)
     * @param resourceName Имя ресурса для блокировки
     * @param timeoutMs Таймаут в миллисекундах (рекомендуется использовать DEFAULT_LOCK_TIMEOUT_MS)
     * @return true если блокировка успешна, false при таймауте
     * @note При таймауте эмитируется сигнал lockTimeout()
     */
    bool writeLock(const QString &resourceName, int timeoutMs);
    void readUnlock(const QString &resourceName);
    void writeUnlock(const QString &resourceName);
    
    // Статистика
    int activeLocks() const;
    bool deadlockDetected() const;
    Q_INVOKABLE QVariantMap getLockStats() const;
    
    // Очистка
    void clear();
    
signals:
    void activeLocksChanged();
    void deadlockDetectedChanged();
    void lockTimeout(const QString &resourceName);
    void deadlockWarning(const QString &message);
    
private:
    struct LockInfo {
        std::unique_ptr<QMutex> mutex;
        std::unique_ptr<QReadWriteLock> readWriteLock;
        QAtomicInt lockCount = 0;  // Атомарный счетчик для потокобезопасности
        QAtomicInt readLockCount = 0;  // Атомарный счетчик для потокобезопасности
        QAtomicInt writeLockCount = 0;  // Атомарный счетчик для потокобезопасности
        QString lastLockedBy;
        qint64 lastLockTime = 0;
        int priority = 0;  // Приоритет ресурса (меньше = выше приоритет)
    };
    
    void checkDeadlock(const QString &resourceName);
    int getResourcePriority(const QString &resourceName) const;
    QStringList getLockOrder() const;
    
    std::map<QString, LockInfo> m_locks;
    mutable QMutex m_managerMutex;
    
    // Пороги для обнаружения deadlock'ов
    static constexpr int DEADLOCK_TIMEOUT_MS = 5000;  // 5 секунд
    static constexpr int MAX_LOCK_COUNT = 100;  // Максимум одновременных блокировок
    static constexpr int DEFAULT_LOCK_TIMEOUT_MS = 5000;  // Таймаут по умолчанию для блокировок (5 секунд)
};

#endif // LOCKMANAGER_H

