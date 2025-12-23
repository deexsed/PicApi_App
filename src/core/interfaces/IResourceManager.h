#ifndef IRESOURCEMANAGER_H
#define IRESOURCEMANAGER_H

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <functional>

/**
 * @brief Интерфейс для менеджера ресурсов
 * 
 * Определяет контракт для управления ресурсами системы.
 * Позволяет легко подменять реализацию для тестирования.
 */
class IResourceManager : public QObject
{
    Q_OBJECT
    
public:
    explicit IResourceManager(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~IResourceManager() = default;
    
    // Мониторинг ресурсов
    virtual double memoryUsageMB() const = 0;
    virtual double memoryLimitMB() const = 0;
    virtual void setMemoryLimitMB(double limitMB) = 0;
    virtual double cpuUsagePercent() const = 0;
    virtual int cacheSize() const = 0;
    virtual bool isLowMemory() const = 0;
    virtual bool isHighCpu() const = 0;
    
    // Управление потоками
    virtual void runInBackground(std::function<void()> task) = 0;
    virtual void setMaxThreadCount(int maxThreads) = 0;
    virtual int maxThreadCount() const = 0;
    virtual int activeThreadCount() const = 0;
    
    // Политики управления ресурсами
    virtual void requestMemoryCleanup() = 0;
    virtual void requestFullCleanup() = 0;
    virtual void setAggressiveMode(bool enabled) = 0;
    virtual bool aggressiveMode() const = 0;
    
    // Статистика
    virtual QVariantMap getResourceStats() const = 0;
    
signals:
    void memoryUsageChanged();
    void memoryLimitChanged();
    void cpuUsageChanged();
    void cacheSizeChanged();
    void memoryStatusChanged();
    void cpuStatusChanged();
    void cleanupRequested();
};

#endif // IRESOURCEMANAGER_H

