#ifndef RESOURCEMANAGER_H
#define RESOURCEMANAGER_H

#include <QObject>
#include <QTimer>
#include <QMutex>
#include <QMap>
#include <QVariantMap>
#include <QList>
#include <QThreadPool>
#include <QPointer>
#include <functional>
#include <memory>

class ImageManager;
class ImageProvider;
class CacheManager;
class LockManager;

/**
 * @brief Единый сервис управления ресурсами приложения
 * 
 * Отвечает за:
 * - Мониторинг использования памяти (ОЗУ)
 * - Мониторинг использования CPU
 * - Управление кэшами компонентов
 * - Применение политик ограничения ресурсов
 * - Автоматическую очистку при превышении лимитов
 */
class ResourceManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(double memoryUsageMB READ memoryUsageMB NOTIFY memoryUsageChanged)
    Q_PROPERTY(double memoryLimitMB READ memoryLimitMB WRITE setMemoryLimitMB NOTIFY memoryLimitChanged)
    Q_PROPERTY(double cpuUsagePercent READ cpuUsagePercent NOTIFY cpuUsageChanged)
    Q_PROPERTY(int cacheSize READ cacheSize NOTIFY cacheSizeChanged)
    Q_PROPERTY(bool isLowMemory READ isLowMemory NOTIFY memoryStatusChanged)
    Q_PROPERTY(bool isHighCpu READ isHighCpu NOTIFY cpuStatusChanged)
    
public:
    explicit ResourceManager(QObject *parent = nullptr);
    ~ResourceManager() override;
    
    // Мониторинг ресурсов
    double memoryUsageMB() const;
    double memoryLimitMB() const;
    void setMemoryLimitMB(double limitMB);
    double cpuUsagePercent() const;
    int cacheSize() const;
    bool isLowMemory() const;
    bool isHighCpu() const;
    
    // Управление кэшами
    void registerImageManager(ImageManager *manager);
    void registerImageProvider(ImageProvider *provider);
    void registerCacheManager(CacheManager *cacheManager);
    void setLockManager(LockManager *lockManager);
    
    // Управление потоками (централизованное)
    void runInBackground(std::function<void()> task);
    void setMaxThreadCount(int maxThreads);
    int maxThreadCount() const;
    int activeThreadCount() const;
    
    // Политики управления ресурсами
    Q_INVOKABLE void requestMemoryCleanup();
    Q_INVOKABLE void requestFullCleanup();
    Q_INVOKABLE void setAggressiveMode(bool enabled);
    Q_INVOKABLE bool aggressiveMode() const { return m_aggressiveMode; }
    
    // Статистика
    Q_INVOKABLE QVariantMap getResourceStats() const;
    
signals:
    void memoryUsageChanged();
    void memoryLimitChanged();
    void cpuUsageChanged();
    void cacheSizeChanged();
    void memoryStatusChanged();
    void cpuStatusChanged();
    void resourceWarning(const QString &message);
    void resourceCritical(const QString &message);
    
private slots:
    void onMonitorTimer();
    void performMemoryCleanup();
    void performCpuThrottling();
    void performPeriodicMemoryUnload();  // Периодическая принудительная выгрузка ОЗУ
    
private:
    void updateMemoryUsage();
    void updateCpuUsage();
    void checkResourceLimits();
    void enforceMemoryLimits();
    void throttleOperations();
    void forceMemoryUnload();  // Принудительная выгрузка неиспользуемой памяти
    
    // Вспомогательный метод для получения мьютекса через LockManager
    QMutex* getMutex() const;
    
    // Мониторинг
    QTimer *m_monitorTimer;
    QTimer *m_cleanupTimer;
    QTimer *m_periodicUnloadTimer;  // Таймер для периодической выгрузки ОЗУ
    mutable QMutex m_mutex;  // Внутренний мьютекс (fallback если LockManager не установлен)
    
    // Метрики
    double m_memoryUsageMB = 0.0;
    double m_memoryLimitMB = 512.0;  // Лимит по умолчанию: 512 МБ
    double m_cpuUsagePercent = 0.0;
    int m_cacheSize = 0;
    bool m_isLowMemory = false;
    bool m_isHighCpu = false;
    bool m_aggressiveMode = false;
    
    // Пороги для предупреждений
    static constexpr double MEMORY_WARNING_THRESHOLD = 0.75;  // 75% от лимита
    static constexpr double MEMORY_CRITICAL_THRESHOLD = 0.90;  // 90% от лимита
    static constexpr double CPU_WARNING_THRESHOLD = 70.0;     // 70% CPU
    static constexpr double CPU_CRITICAL_THRESHOLD = 85.0;    // 85% CPU
    
    // Зарегистрированные компоненты (QPointer для автоматической проверки валидности)
    QPointer<ImageManager> m_imageManager;
    QPointer<ImageProvider> m_imageProvider;
    QPointer<CacheManager> m_cacheManager;  // Менеджер кэширования
    QPointer<LockManager> m_lockManager;  // Менеджер блокировок
    
    // Управление потоками
    QThreadPool *m_threadPool = nullptr;  // Централизованный пул потоков
    
    // История использования для расчета среднего CPU
    QList<double> m_cpuHistory;
    static constexpr int CPU_HISTORY_SIZE = 10;
};

#endif // RESOURCEMANAGER_H

