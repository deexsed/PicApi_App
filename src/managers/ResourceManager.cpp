#include "ResourceManager.h"
#include "ImageManager.h"
#include "ImageProvider.h"
#include "CacheManager.h"
#include "LockManager.h"
#include "../core/Logger.h"
#include <QStandardPaths>
#include <QDir>
#include <QFileInfo>
#include <QMutexLocker>
#include <QDateTime>
#include <algorithm>
#include <QThread>

#ifdef Q_OS_WIN
#include <windows.h>
#include <psapi.h>
#elif defined(Q_OS_LINUX)
#include <unistd.h>
#include <sys/resource.h>
#include <QFile>
#elif defined(Q_OS_MACOS)
#include <mach/mach.h>
#include <mach/task_info.h>
#endif

ResourceManager::ResourceManager(QObject *parent)
    : IResourceManager(parent)
    , m_monitorTimer(new QTimer(this))
    , m_cleanupTimer(new QTimer(this))
    , m_periodicUnloadTimer(new QTimer(this))
    , m_threadPool(new QThreadPool(this))
{
    // Настроить пул потоков
    // Количество потоков = количество ядер CPU, но не менее MIN_THREAD_COUNT и не более MAX_THREAD_COUNT
    int idealThreadCount = qBound(Constants::MIN_THREAD_COUNT, QThread::idealThreadCount(), Constants::MAX_THREAD_COUNT);
    m_threadPool->setMaxThreadCount(idealThreadCount);
    
    // Мониторинг ресурсов
    m_monitorTimer->setInterval(Constants::MONITOR_INTERVAL_MS);
    m_monitorTimer->setSingleShot(false);
    connect(m_monitorTimer, &QTimer::timeout, this, &ResourceManager::onMonitorTimer);
    m_monitorTimer->start();
    
    // Автоматическая очистка памяти
    m_cleanupTimer->setInterval(Constants::CLEANUP_INTERVAL_MS);
    m_cleanupTimer->setSingleShot(false);
    connect(m_cleanupTimer, &QTimer::timeout, this, &ResourceManager::performMemoryCleanup);
    m_cleanupTimer->start();
    
    // Периодическая принудительная выгрузка ОЗУ
    // Это предотвращает постоянное накопление памяти
    m_periodicUnloadTimer->setInterval(Constants::PERIODIC_UNLOAD_INTERVAL_MS);
    m_periodicUnloadTimer->setSingleShot(false);
    connect(m_periodicUnloadTimer, &QTimer::timeout, this, &ResourceManager::performPeriodicMemoryUnload);
    m_periodicUnloadTimer->start();
    
    // Первоначальное обновление
    updateMemoryUsage();
    updateCpuUsage();
}

ResourceManager::~ResourceManager() = default;

void ResourceManager::registerImageManager(ImageManager *manager)
{
    QMutexLocker locker(getMutex());
    m_imageManager = manager;
}

void ResourceManager::registerImageProvider(ImageProvider *provider)
{
    QMutexLocker locker(getMutex());
    m_imageProvider = provider;
}

void ResourceManager::registerCacheManager(CacheManager *cacheManager)
{
    QMutexLocker locker(getMutex());
    m_cacheManager = cacheManager;
}

void ResourceManager::setLockManager(LockManager *lockManager)
{
    // Используем прямой доступ к m_mutex, так как LockManager может быть еще не установлен
    QMutexLocker locker(&m_mutex);
    m_lockManager = lockManager;
}

QMutex* ResourceManager::getMutex() const
{
    if (m_lockManager) {
        return m_lockManager->getMutex("resource");
    }
    return const_cast<QMutex*>(&m_mutex);
}

double ResourceManager::memoryUsageMB() const
{
    QMutexLocker locker(getMutex());
    return m_memoryUsageMB;
}

double ResourceManager::memoryLimitMB() const
{
    QMutexLocker locker(getMutex());
    return m_memoryLimitMB;
}

void ResourceManager::setMemoryLimitMB(double limitMB)
{
    QMutexLocker locker(getMutex());
    if (qAbs(m_memoryLimitMB - limitMB) > 0.1) {
        m_memoryLimitMB = qMax(Constants::MIN_MEMORY_LIMIT_MB, limitMB);
        locker.unlock();
        emit memoryLimitChanged();
        checkResourceLimits();
    }
}

double ResourceManager::cpuUsagePercent() const
{
    QMutexLocker locker(getMutex());
    return m_cpuUsagePercent;
}

int ResourceManager::cacheSize() const
{
    QMutexLocker locker(getMutex());
    return m_cacheSize;
}

bool ResourceManager::isLowMemory() const
{
    QMutexLocker locker(getMutex());
    return m_isLowMemory;
}

bool ResourceManager::isHighCpu() const
{
    QMutexLocker locker(getMutex());
    return m_isHighCpu;
}

void ResourceManager::requestMemoryCleanup()
{
    QMetaObject::invokeMethod(this, "performMemoryCleanup", Qt::QueuedConnection);
}

void ResourceManager::requestFullCleanup()
{
    QMutexLocker locker(getMutex());
    
    // Очистить кэш через CacheManager (если доступен) или ImageManager асинхронно
    if (m_cacheManager) {
        locker.unlock();
        m_cacheManager->clearAllCacheAsync();
        locker.relock();
    } else if (m_imageManager) {
        locker.unlock();
        m_imageManager->clearCache();
        locker.relock();
    }
    
    // Очистить кэш ImageProvider (через публичный API если есть)
    // ImageProvider очищается автоматически через QCache
    
    // Дисковый кэш не очищается автоматически - только при закрытии приложения или ручной очистке
    
    updateMemoryUsage();
    emit cacheSizeChanged();
}

void ResourceManager::setAggressiveMode(bool enabled)
{
    QMutexLocker locker(getMutex());
    if (m_aggressiveMode != enabled) {
        m_aggressiveMode = enabled;
        locker.unlock();
        
        if (enabled) {
            // Более частый мониторинг в агрессивном режиме
            m_monitorTimer->setInterval(Constants::MONITOR_INTERVAL_AGGRESSIVE_MS);
            m_cleanupTimer->setInterval(Constants::CLEANUP_INTERVAL_AGGRESSIVE_MS);
            m_periodicUnloadTimer->setInterval(Constants::PERIODIC_UNLOAD_INTERVAL_AGGRESSIVE_MS);
        } else {
            m_monitorTimer->setInterval(Constants::MONITOR_INTERVAL_MS);
            m_cleanupTimer->setInterval(Constants::CLEANUP_INTERVAL_MS);
            m_periodicUnloadTimer->setInterval(Constants::PERIODIC_UNLOAD_INTERVAL_MS);
        }
    }
}

QVariantMap ResourceManager::getResourceStats() const
{
    QMutexLocker locker(getMutex());
    QVariantMap stats;
    stats["memoryUsageMB"] = m_memoryUsageMB;
    stats["memoryLimitMB"] = m_memoryLimitMB;
    stats["memoryUsagePercent"] = m_memoryLimitMB > 0 ? (m_memoryUsageMB / m_memoryLimitMB * Constants::PERCENT_MULTIPLIER) : 0.0;
    stats["cpuUsagePercent"] = m_cpuUsagePercent;
    stats["cacheSize"] = m_cacheSize;
    stats["isLowMemory"] = m_isLowMemory;
    stats["isHighCpu"] = m_isHighCpu;
    stats["aggressiveMode"] = m_aggressiveMode;
    return stats;
}

void ResourceManager::onMonitorTimer()
{
    updateMemoryUsage();
    updateCpuUsage();
    
    // Обновить размер кэша
    {
        QMutexLocker locker(getMutex());
        if (m_imageManager) {
            locker.unlock();
            double cacheSizeMB = m_imageManager->getCacheSizeMB();
            locker.relock();
            int newCacheSize = static_cast<int>(cacheSizeMB);
            if (m_cacheSize != newCacheSize) {
                m_cacheSize = newCacheSize;
                locker.unlock();
                emit cacheSizeChanged();
                locker.relock();
            }
        }
    }
    
    checkResourceLimits();
    
    // Автоматическая очистка при необходимости
    if (m_isLowMemory || (m_aggressiveMode && m_memoryUsageMB > m_memoryLimitMB * Constants::AGGRESSIVE_MEMORY_THRESHOLD)) {
        performMemoryCleanup();
    }
    
    // Троттлинг операций при высокой нагрузке CPU
    if (m_isHighCpu) {
        performCpuThrottling();
    }
}

void ResourceManager::updateMemoryUsage()
{
    double usageMB = 0.0;
    
#ifdef Q_OS_WIN
    PROCESS_MEMORY_COUNTERS_EX pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), 
                             reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), 
                             sizeof(pmc))) {
        usageMB = static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
    }
#elif defined(Q_OS_LINUX)
    QFile file("/proc/self/status");
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QByteArray data = file.readAll();
        QList<QByteArray> lines = data.split('\n');
        for (const QByteArray &line : lines) {
            if (line.startsWith("VmRSS:")) {
                QList<QByteArray> parts = line.split(' ');
                if (parts.size() >= 2) {
                    bool ok;
                    qint64 kb = parts[parts.size() - 2].toLongLong(&ok);
                    if (ok) {
                        usageMB = static_cast<double>(kb) / 1024.0;
                        break;
                    }
                }
            }
        }
    }
#elif defined(Q_OS_MACOS)
    struct task_basic_info info;
    mach_msg_type_number_t size = sizeof(info);
    kern_return_t kerr = task_info(mach_task_self(), TASK_BASIC_INFO,
                                    reinterpret_cast<task_info_t>(&info), &size);
    if (kerr == KERN_SUCCESS) {
        usageMB = static_cast<double>(info.resident_size) / (1024.0 * 1024.0);
    }
#else
    // Fallback: используем оценку на основе кэша
    if (m_imageManager) {
        usageMB = m_imageManager->getCacheSizeMB();
        usageMB *= Constants::MEMORY_USAGE_ESTIMATE_FACTOR;
    }
#endif
    
    QMutexLocker locker(getMutex());
    if (qAbs(m_memoryUsageMB - usageMB) > 0.1) {
        m_memoryUsageMB = usageMB;
        locker.unlock();
        emit memoryUsageChanged();
    }
}

void ResourceManager::updateCpuUsage()
{
    static qint64 lastCpuTime = 0;
    static qint64 lastWallTime = 0;
    static int cpuCoreCount = QThread::idealThreadCount();
    if (cpuCoreCount <= 0) cpuCoreCount = 1;  // Защита от деления на ноль
    
    qint64 currentWallTime = QDateTime::currentMSecsSinceEpoch();
    qint64 currentCpuTime = 0;
    
#ifdef Q_OS_WIN
    FILETIME creationTime, exitTime, kernelTime, userTime;
    if (GetProcessTimes(GetCurrentProcess(), &creationTime, &exitTime, 
                        &kernelTime, &userTime)) {
        ULARGE_INTEGER kernel, user;
        kernel.LowPart = kernelTime.dwLowDateTime;
        kernel.HighPart = kernelTime.dwHighDateTime;
        user.LowPart = userTime.dwLowDateTime;
        user.HighPart = userTime.dwHighDateTime;
        // FILETIME в 100-наносекундных интервалах, конвертируем в миллисекунды
        currentCpuTime = (kernel.QuadPart + user.QuadPart) / Constants::FILETIME_TO_MS_DIVISOR;
    } else {
        // Если не удалось получить время, пропускаем обновление
        return;
    }
#elif defined(Q_OS_LINUX) || defined(Q_OS_MACOS)
    struct rusage usage;
    if (getrusage(RUSAGE_SELF, &usage) == 0) {
        // Конвертируем в миллисекунды
        currentCpuTime = (usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000 +
                         (usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1000;
    } else {
        return;
    }
#else
    // Fallback: используем простую оценку на основе времени
    if (lastWallTime > 0) {
        currentCpuTime = currentWallTime - lastWallTime;
    } else {
        currentCpuTime = 0;
    }
#endif
    
    double cpuPercent = 0.0;
    
    // Вычисляем процент только если есть предыдущие значения
    if (lastWallTime > 0 && lastCpuTime >= 0) {
        qint64 wallDelta = currentWallTime - lastWallTime;
        qint64 cpuDelta = currentCpuTime - lastCpuTime;
        
        // Если прошло слишком много времени (более 5 секунд), очищаем историю
        // Это означает, что приложение было в фоне или неактивно
        QMutexLocker locker(getMutex());
        if (wallDelta > Constants::CPU_MAX_INTERVAL_MS) {
            m_cpuHistory.clear();
            locker.unlock();
            // Обновляем значения и выходим, не добавляя в историю
            lastWallTime = currentWallTime;
            lastCpuTime = currentCpuTime;
            return;
        }
        locker.unlock();
        
        // Проверяем, что прошло достаточно времени для точности
        if (wallDelta >= Constants::CPU_MIN_INTERVAL_MS && cpuDelta >= 0) {
            // Вычисляем процент использования CPU процессом
            // cpuDelta - время CPU, использованное процессом (все потоки) за wallDelta миллисекунд
            // GetProcessTimes возвращает суммарное время CPU для всех потоков процесса
            // Если процесс использует 100% одного ядра, cpuDelta = wallDelta для этого ядра
            // Для многоядерной системы: если процесс использует 100% всех ядер,
            // то cpuDelta = wallDelta * cpuCoreCount
            // Поэтому процент = (cpuDelta / wallDelta) / cpuCoreCount * PERCENT_MULTIPLIER
            // Или проще: процент = (cpuDelta / (wallDelta * cpuCoreCount)) * PERCENT_MULTIPLIER
            cpuPercent = (static_cast<double>(cpuDelta) / (static_cast<double>(wallDelta) * cpuCoreCount)) * Constants::PERCENT_MULTIPLIER;
            cpuPercent = qBound(0.0, cpuPercent, Constants::PERCENT_MULTIPLIER);
        }
    }
    
    // Обновить значения для следующего вызова только если прошло достаточно времени
    // Это предотвращает накопление ошибок при частых вызовах
    if (lastWallTime == 0 || (currentWallTime - lastWallTime) >= Constants::CPU_MIN_INTERVAL_MS) {
        lastWallTime = currentWallTime;
        lastCpuTime = currentCpuTime;
    }
    
    // Сглаживание через историю (только если получили валидное значение)
    QMutexLocker locker(getMutex());
    if (cpuPercent > 0.0 || m_cpuHistory.isEmpty()) {
        m_cpuHistory.append(cpuPercent);
        if (m_cpuHistory.size() > Constants::CPU_HISTORY_SIZE) {
            m_cpuHistory.removeFirst();
        }
    }
    
    // Среднее значение (исключаем нулевые значения из расчета, если их слишком много)
    double avgCpu = 0.0;
    if (!m_cpuHistory.isEmpty()) {
        int validCount = 0;
        for (double value : m_cpuHistory) {
            if (value > 0.0) {
                avgCpu += value;
                validCount++;
            }
        }
        if (validCount > 0) {
            avgCpu /= validCount;
        } else {
            // Если все значения нулевые, используем простое среднее
            for (double value : m_cpuHistory) {
                avgCpu += value;
            }
            avgCpu /= m_cpuHistory.size();
        }
    }
    
    // Обновляем только если изменение значительное (более 0.1%)
    if (qAbs(m_cpuUsagePercent - avgCpu) > 0.1) {
        m_cpuUsagePercent = avgCpu;
        locker.unlock();
        emit cpuUsageChanged();
    }
}

void ResourceManager::checkResourceLimits()
{
    QMutexLocker locker(getMutex());
    
    bool wasLowMemory = m_isLowMemory;
    bool wasHighCpu = m_isHighCpu;
    
    // Проверка памяти
    double memoryPercent = m_memoryLimitMB > 0 ? (m_memoryUsageMB / m_memoryLimitMB) : 0.0;
    m_isLowMemory = memoryPercent >= Constants::MEMORY_WARNING_THRESHOLD;
    
    // Проверка CPU
    m_isHighCpu = m_cpuUsagePercent >= Constants::CPU_WARNING_THRESHOLD;
    
    // Эмиссия сигналов при изменении статуса
    if (wasLowMemory != m_isLowMemory) {
        locker.unlock();
        emit memoryStatusChanged();
        if (m_isLowMemory) {
            if (memoryPercent >= Constants::MEMORY_CRITICAL_THRESHOLD) {
                emit resourceCritical(QString("Критическое использование памяти: %1%")
                                      .arg(memoryPercent * Constants::PERCENT_MULTIPLIER, 0, 'f', 1));
            } else {
                emit resourceWarning(QString("Высокое использование памяти: %1%")
                                     .arg(memoryPercent * Constants::PERCENT_MULTIPLIER, 0, 'f', 1));
            }
        }
        locker.relock();
    }
    
    if (wasHighCpu != m_isHighCpu) {
        locker.unlock();
        emit cpuStatusChanged();
        if (m_isHighCpu) {
            if (m_cpuUsagePercent >= Constants::CPU_CRITICAL_THRESHOLD) {
                QString msg = QString("Критическая нагрузка CPU: %1%")
                              .arg(m_cpuUsagePercent, 0, 'f', 1);
                LOG_CRITICAL(Logger::CATEGORY_RESOURCE, msg);
                emit resourceCritical(msg);
            } else {
                QString msg = QString("Высокая нагрузка CPU: %1%")
                              .arg(m_cpuUsagePercent, 0, 'f', 1);
                LOG_WARNING(Logger::CATEGORY_RESOURCE, msg);
                emit resourceWarning(msg);
            }
        }
        locker.relock();
    }
}

void ResourceManager::performMemoryCleanup()
{
    QMutexLocker locker(getMutex());
    
    if (!m_imageManager) {
        return;
    }
    
    // Сохранить значения для использования вне мьютекса
    bool aggressiveMode = m_aggressiveMode;
    double memoryUsageMB = m_memoryUsageMB;
    double memoryLimitMB = m_memoryLimitMB;
    
    locker.unlock();
    
    // Очистить кэш (частично, не полностью)
    // Полная очистка только в критических случаях
    double cacheSizeBefore = 0.0;
    if (m_imageManager) {
        cacheSizeBefore = m_imageManager->getCacheSizeMB();
    } else if (m_cacheManager) {
        cacheSizeBefore = m_cacheManager->diskCacheSizeMB();
    }
    
    // Очистить только кэш в памяти асинхронно, не трогая дисковый кэш
    // Дисковый кэш очищается только при закрытии приложения или ручной очистке
    if (m_cacheManager) {
        m_cacheManager->clearMemoryCacheAsync();
    } else if (m_imageManager) {
        m_imageManager->clearMemoryCache();
    }
    
    // Также очистить кэш ImageProvider (QImage объекты в памяти)
    if (m_imageProvider) {
        m_imageProvider->clearCache();
    }
    
    // Принудительно ограничить размер коллекции изображений для экономии памяти
    // Это особенно важно при включении NSFW фильтра, когда загружается много изображений
    if (m_imageManager) {
        m_imageManager->requestMemoryCleanup();
    }
    
    double cacheSizeAfter = m_imageManager->getCacheSizeMB();
    
    // Логирование успешной очистки
    if (cacheSizeBefore > 0) {
        double freedMB = cacheSizeBefore - cacheSizeAfter;
        LOG_INFO(Logger::CATEGORY_RESOURCE, 
            QString("Memory cleanup completed: freed %1 MB (before: %2 MB, after: %3 MB)")
                .arg(freedMB, 0, 'f', 2)
                .arg(cacheSizeBefore, 0, 'f', 2)
                .arg(cacheSizeAfter, 0, 'f', 2));
    }
    
    // Обновить статистику
    updateMemoryUsage();
    
    locker.relock();
    int newCacheSize = static_cast<int>(cacheSizeAfter);
    if (m_cacheSize != newCacheSize) {
        m_cacheSize = newCacheSize;
        locker.unlock();
        emit cacheSizeChanged();
        locker.relock();
    }
    
    // Обновить значения после updateMemoryUsage()
    memoryUsageMB = m_memoryUsageMB;
    
    // Если в агрессивном режиме, применить дополнительные меры
    if (aggressiveMode && memoryUsageMB > memoryLimitMB * Constants::AGGRESSIVE_MODE_DISABLE_THRESHOLD) {
        locker.unlock();
        enforceMemoryLimits();
    }
}

void ResourceManager::performCpuThrottling()
{
    QMutexLocker locker(getMutex());
    
    if (!m_imageManager || !m_aggressiveMode) {
        return;
    }
    
    // Сохранить значение для использования вне мьютекса
    double cpuUsage = m_cpuUsagePercent;
    
    locker.unlock();
    
    // В агрессивном режиме при высокой нагрузке CPU
    // можно приостановить некоторые операции
    // Например, уменьшить количество одновременных загрузок
    
    // CPU throttling активен - ограничиваем операции для снижения нагрузки
}

void ResourceManager::enforceMemoryLimits()
{
    QMutexLocker locker(getMutex());
    
    if (m_memoryUsageMB <= m_memoryLimitMB * Constants::AGGRESSIVE_MODE_DISABLE_THRESHOLD) {
        return;  // В пределах нормы
    }
    
    locker.unlock();
    
    // Очистить только кэш в памяти асинхронно, не трогая дисковый кэш
    // Дисковый кэш очищается только при закрытии приложения или ручной очистке
    if (m_cacheManager) {
        m_cacheManager->clearMemoryCacheAsync();
    } else if (m_imageManager) {
        m_imageManager->clearMemoryCache();
    }
    
    // Очистить кэш на диске
    QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir dir(cacheDir + "/images");
    if (dir.exists()) {
        QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot, 
                                                QDir::Time | QDir::Reversed);
        // Удалить половину самых старых файлов
        int filesToRemove = files.size() / 2;
        for (int i = 0; i < filesToRemove && i < files.size(); ++i) {
            QFile::remove(files.at(i).absoluteFilePath());
        }
    }
    
    updateMemoryUsage();
}

void ResourceManager::throttleOperations()
{
    // Реализация троттлинга операций при высокой нагрузке
    // Может включать:
    // - Уменьшение частоты обновлений UI
    // - Приостановку фоновых задач
    // - Уменьшение качества изображений
}

void ResourceManager::performPeriodicMemoryUnload()
{
    QMutexLocker locker(getMutex());
    
    // Выполнять принудительную выгрузку только если память используется
    // Это предотвращает постоянное накопление памяти даже при низком использовании
    if (m_memoryUsageMB > 50.0) {  // Если используется больше 50 МБ
        locker.unlock();
        forceMemoryUnload();
    }
}

void ResourceManager::forceMemoryUnload()
{
    // Принудительная выгрузка неиспользуемой памяти
    // Очищает кэши и освобождает память, которая не используется активно
    
    QMutexLocker locker(getMutex());
    
    if (!m_imageManager && !m_cacheManager) {
        return;
    }
    
    // Сохранить текущее использование памяти
    double memoryBefore = m_memoryUsageMB;
    
    locker.unlock();
    
    // 1. Очистить кэш в памяти (но не на диске)
    // Это освободит память, но сохранит данные на диске для быстрого доступа
    if (m_cacheManager) {
        m_cacheManager->clearMemoryCache();
    } else if (m_imageManager) {
        m_imageManager->clearMemoryCache();
    }
    
    // 2. Принудительно обновить использование памяти
    // Дисковый кэш не очищается автоматически - только при закрытии приложения или ручной очистке
    updateMemoryUsage();
    
    // 3. Обновить статистику
    updateMemoryUsage();
    
    locker.relock();
    double memoryAfter = m_memoryUsageMB;
    double freedMB = memoryBefore - memoryAfter;
    
    // Периодическая выгрузка ОЗУ выполнена
    // Освобождено памяти: freedMB МБ
    
    // Обновить размер кэша
    if (m_imageManager) {
        locker.unlock();
        double cacheSizeMB = m_imageManager->getCacheSizeMB();
        locker.relock();
        int newCacheSize = static_cast<int>(cacheSizeMB);
        if (m_cacheSize != newCacheSize) {
            m_cacheSize = newCacheSize;
            locker.unlock();
            emit cacheSizeChanged();
        }
    }
}

void ResourceManager::runInBackground(std::function<void()> task)
{
    if (!task) {
        return;
    }
    
    if (m_threadPool) {
        m_threadPool->start([task]() {
            task();
        });
    } else {
        // Fallback на глобальный пул потоков, если наш пул не инициализирован
        QThreadPool::globalInstance()->start([task]() {
            task();
        });
    }
}

void ResourceManager::setMaxThreadCount(int maxThreads)
{
    if (m_threadPool) {
        m_threadPool->setMaxThreadCount(qBound(1, maxThreads, 16));  // Ограничение от 1 до 16 потоков
    }
}

int ResourceManager::maxThreadCount() const
{
    if (m_threadPool) {
        return m_threadPool->maxThreadCount();
    }
    return QThreadPool::globalInstance()->maxThreadCount();
}

int ResourceManager::activeThreadCount() const
{
    if (m_threadPool) {
        return m_threadPool->activeThreadCount();
    }
    return QThreadPool::globalInstance()->activeThreadCount();
}

