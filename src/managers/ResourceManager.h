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
#include "../core/interfaces/IResourceManager.h"
#include "../core/Constants.h"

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
class ResourceManager : public IResourceManager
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
    double memoryUsageMB() const override;
    double memoryLimitMB() const override;
    void setMemoryLimitMB(double limitMB) override;
    double cpuUsagePercent() const override;
    int cacheSize() const override;
    bool isLowMemory() const override;
    bool isHighCpu() const override;
    
    // Управление кэшами (дополнительные методы, не в интерфейсе)
    void registerImageManager(ImageManager *manager);
    void registerImageProvider(ImageProvider *provider);
    void registerCacheManager(CacheManager *cacheManager);
    void setLockManager(LockManager *lockManager);
    
    // Управление потоками (централизованное)
    void waitForBackgroundTasks();
    void runInBackground(std::function<void()> task) override;
    void setMaxThreadCount(int maxThreads) override;
    int maxThreadCount() const override;
    int activeThreadCount() const override;
    
    // Политики управления ресурсами
    Q_INVOKABLE void requestMemoryCleanup() override;
    Q_INVOKABLE void requestFullCleanup() override;
    Q_INVOKABLE void setAggressiveMode(bool enabled) override;
    Q_INVOKABLE bool aggressiveMode() const override { return m_aggressiveMode; }
    
    // Статистика
    Q_INVOKABLE QVariantMap getResourceStats() const override;
    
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
    double m_memoryLimitMB = Constants::DEFAULT_MEMORY_LIMIT_MB;  // Лимит по умолчанию
    double m_cpuUsagePercent = 0.0;
    int m_cacheSize = 0;
    bool m_isLowMemory = false;
    bool m_isHighCpu = false;
    bool m_aggressiveMode = false;
    
    // Константы вынесены в Constants.h
    
    // Зарегистрированные компоненты (QPointer для автоматической проверки валидности)
    QPointer<ImageManager> m_imageManager;
    QPointer<ImageProvider> m_imageProvider;
    bool m_cacheOverviewDirty = true;
    QPointer<CacheManager> m_cacheManager;  // Менеджер кэширования
    QPointer<LockManager> m_lockManager;  // Менеджер блокировок
    
    // Управление потоками
    QThreadPool *m_threadPool = nullptr;  // Централизованный пул потоков
    
    // История использования для расчета среднего CPU
    QList<double> m_cpuHistory;
    static constexpr int CPU_HISTORY_SIZE = 10;
};

#endif // RESOURCEMANAGER_H

