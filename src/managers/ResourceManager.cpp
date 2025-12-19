#include "ResourceManager.h"
#include "ImageManager.h"
#include "ImageProvider.h"
#include "CacheManager.h"
#include "LockManager.h"
#include <QProcess>
#include <QStandardPaths>
#include <QDir>
#include <QFileInfo>
#include <QDebug>
#include <QMutexLocker>
#include <QDateTime>
#include <algorithm>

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
    : QObject(parent)
    , m_monitorTimer(new QTimer(this))
    , m_cleanupTimer(new QTimer(this))
    , m_periodicUnloadTimer(new QTimer(this))
{
    // Мониторинг каждые 2 секунды
    m_monitorTimer->setInterval(2000);
    m_monitorTimer->setSingleShot(false);
    connect(m_monitorTimer, &QTimer::timeout, this, &ResourceManager::onMonitorTimer);
    m_monitorTimer->start();
    
    // Автоматическая очистка каждые 30 секунд при необходимости
    m_cleanupTimer->setInterval(30000);
    m_cleanupTimer->setSingleShot(false);
    connect(m_cleanupTimer, &QTimer::timeout, this, &ResourceManager::performMemoryCleanup);
    m_cleanupTimer->start();
    
    // Периодическая принудительная выгрузка ОЗУ каждые 60 секунд
    // Это предотвращает постоянное накопление памяти
    m_periodicUnloadTimer->setInterval(60 * 1000);  // Каждую минуту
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
        m_memoryLimitMB = qMax(64.0, limitMB);  // Минимум 64 МБ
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
    
    // Очистить кэш через CacheManager (если доступен) или ImageManager
    if (m_cacheManager) {
        locker.unlock();
        m_cacheManager->clearAllCache();
        locker.relock();
    } else if (m_imageManager) {
        locker.unlock();
        m_imageManager->clearCache();
        locker.relock();
    }
    
    // Очистить кэш ImageProvider (через публичный API если есть)
    // ImageProvider очищается автоматически через QCache
    
    // Очистить кэш на диске (старые файлы)
    QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir dir(cacheDir + "/images");
    if (dir.exists()) {
        QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot, 
                                                QDir::Time | QDir::Reversed);
        // Удалить самые старые файлы, оставив последние 100
        int filesToRemove = files.size() - 100;
        for (int i = 0; i < filesToRemove && i < files.size(); ++i) {
            QFile::remove(files.at(i).absoluteFilePath());
        }
    }
    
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
            m_monitorTimer->setInterval(1000);
            m_cleanupTimer->setInterval(15000);
            m_periodicUnloadTimer->setInterval(30 * 1000);  // Каждые 30 секунд в агрессивном режиме
        } else {
            m_monitorTimer->setInterval(2000);
            m_cleanupTimer->setInterval(30000);
            m_periodicUnloadTimer->setInterval(60 * 1000);  // Каждую минуту в обычном режиме
        }
    }
}

QVariantMap ResourceManager::getResourceStats() const
{
    QMutexLocker locker(getMutex());
    QVariantMap stats;
    stats["memoryUsageMB"] = m_memoryUsageMB;
    stats["memoryLimitMB"] = m_memoryLimitMB;
    stats["memoryUsagePercent"] = m_memoryLimitMB > 0 ? (m_memoryUsageMB / m_memoryLimitMB * 100.0) : 0.0;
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
    if (m_isLowMemory || (m_aggressiveMode && m_memoryUsageMB > m_memoryLimitMB * 0.7)) {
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
        usageMB *= 2.0;  // Примерная оценка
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
        currentCpuTime = (kernel.QuadPart + user.QuadPart) / 10000;  // Конвертация в миллисекунды
    }
#elif defined(Q_OS_LINUX) || defined(Q_OS_MACOS)
    struct rusage usage;
    if (getrusage(RUSAGE_SELF, &usage) == 0) {
        currentCpuTime = (usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000 +
                         (usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1000;
    }
#else
    // Fallback: используем простую оценку на основе времени
    // Это не точное измерение CPU, но лучше чем ничего
    if (lastWallTime > 0) {
        currentCpuTime = currentWallTime - lastWallTime;
    } else {
        currentCpuTime = 0;
    }
#endif
    
    double cpuPercent = 0.0;
    if (lastWallTime > 0 && lastCpuTime >= 0) {
        qint64 wallDelta = currentWallTime - lastWallTime;
        qint64 cpuDelta = currentCpuTime - lastCpuTime;
        
        if (wallDelta > 0 && cpuDelta >= 0) {
            cpuPercent = (static_cast<double>(cpuDelta) / static_cast<double>(wallDelta)) * 100.0;
            cpuPercent = qBound(0.0, cpuPercent, 100.0);
        }
    }
    
    // Обновить значения для следующего вызова
    lastWallTime = currentWallTime;
    lastCpuTime = currentCpuTime;
    
    // Сглаживание через историю
    QMutexLocker locker(getMutex());
    m_cpuHistory.append(cpuPercent);
    if (m_cpuHistory.size() > CPU_HISTORY_SIZE) {
        m_cpuHistory.removeFirst();
    }
    
    // Среднее значение
    double avgCpu = 0.0;
    if (!m_cpuHistory.isEmpty()) {
        for (double value : m_cpuHistory) {
            avgCpu += value;
        }
        avgCpu /= m_cpuHistory.size();
    }
    
    if (qAbs(m_cpuUsagePercent - avgCpu) > 0.5) {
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
    m_isLowMemory = memoryPercent >= MEMORY_WARNING_THRESHOLD;
    
    // Проверка CPU
    m_isHighCpu = m_cpuUsagePercent >= CPU_WARNING_THRESHOLD;
    
    // Эмиссия сигналов при изменении статуса
    if (wasLowMemory != m_isLowMemory) {
        locker.unlock();
        emit memoryStatusChanged();
        if (m_isLowMemory) {
            if (memoryPercent >= MEMORY_CRITICAL_THRESHOLD) {
                emit resourceCritical(QString("Критическое использование памяти: %1%")
                                      .arg(memoryPercent * 100.0, 0, 'f', 1));
            } else {
                emit resourceWarning(QString("Высокое использование памяти: %1%")
                                     .arg(memoryPercent * 100.0, 0, 'f', 1));
            }
        }
        locker.relock();
    }
    
    if (wasHighCpu != m_isHighCpu) {
        locker.unlock();
        emit cpuStatusChanged();
        if (m_isHighCpu) {
            if (m_cpuUsagePercent >= CPU_CRITICAL_THRESHOLD) {
                emit resourceCritical(QString("Критическая нагрузка CPU: %1%")
                                      .arg(m_cpuUsagePercent, 0, 'f', 1));
            } else {
                emit resourceWarning(QString("Высокая нагрузка CPU: %1%")
                                     .arg(m_cpuUsagePercent, 0, 'f', 1));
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
    
    // В агрессивном режиме или при критическом использовании - полная очистка
    bool fullCleanup = aggressiveMode || (memoryUsageMB > memoryLimitMB * 0.9);
    
    if (fullCleanup) {
        if (m_cacheManager) {
            m_cacheManager->clearAllCache();
        } else if (m_imageManager) {
            m_imageManager->clearCache();
        }
    }
    // Иначе очистка происходит автоматически через ImageManager::enforceMemoryLimits()
    
    double cacheSizeAfter = m_imageManager->getCacheSizeMB();
    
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
    if (aggressiveMode && memoryUsageMB > memoryLimitMB * 0.8) {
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
    
    // Это будет реализовано через интеграцию с ImageManager
    // Пока просто логируем
    qDebug() << "CPU throttling active, CPU usage:" << cpuUsage << "%";
}

void ResourceManager::enforceMemoryLimits()
{
    QMutexLocker locker(getMutex());
    
    if (m_memoryUsageMB <= m_memoryLimitMB * 0.8) {
        return;  // В пределах нормы
    }
    
    locker.unlock();
    
    // Агрессивная очистка
    if (m_cacheManager) {
        // Очистить кэш через CacheManager
        m_cacheManager->clearMemoryCache();
        m_cacheManager->cleanupOldFiles(100, 150);  // Оставить меньше файлов
    } else if (m_imageManager) {
        // Очистить кэш через ImageManager (fallback)
        m_imageManager->clearCache();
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
    updateMemoryUsage();
    
    // 3. Очистить старые файлы на диске (если их много)
    QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir dir(cacheDir + "/images");
    if (dir.exists()) {
        QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot, 
                                                QDir::Time | QDir::Reversed);
        // Удалить самые старые файлы, оставив последние 200
        int filesToRemove = files.size() - 200;
        if (filesToRemove > 0) {
            for (int i = 0; i < filesToRemove && i < files.size(); ++i) {
                QFile::remove(files.at(i).absoluteFilePath());
            }
        }
    }
    
    // 4. Принудительная очистка миниатюр на диске
    QDir thumbDir(cacheDir + "/thumbnails");
    if (thumbDir.exists()) {
        QFileInfoList thumbFiles = thumbDir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot, 
                                                          QDir::Time | QDir::Reversed);
        // Удалить самые старые миниатюры, оставив последние 300
        int thumbsToRemove = thumbFiles.size() - 300;
        if (thumbsToRemove > 0) {
            for (int i = 0; i < thumbsToRemove && i < thumbFiles.size(); ++i) {
                QFile::remove(thumbFiles.at(i).absoluteFilePath());
            }
        }
    }
    
    // 5. Обновить статистику
    updateMemoryUsage();
    
    locker.relock();
    double memoryAfter = m_memoryUsageMB;
    double freedMB = memoryBefore - memoryAfter;
    
    if (freedMB > 5.0) {  // Если освобождено больше 5 МБ
        qDebug() << "Периодическая выгрузка ОЗУ: освобождено" << freedMB << "МБ памяти";
    }
    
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

