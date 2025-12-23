#include "Profiler.h"
#include "Logger.h"
#include <QElapsedTimer>

Profiler::Profiler(const QString &operationName, 
                   const QString &category,
                   ILogger::LogLevel logLevel)
    : m_operationName(operationName)
    , m_category(category)
    , m_logLevel(logLevel)
    , m_cancelled(false)
{
    m_timer.start();
}

Profiler::~Profiler()
{
    if (m_cancelled) {
        return;
    }
    
    qint64 elapsed = m_timer.elapsed();
    
    if (Logger::instance()) {
        QString message = QString("%1: %2 ms").arg(m_operationName).arg(elapsed);
        
        switch (m_logLevel) {
            case ILogger::Debug:
                LOG_DEBUG(m_category, message);
                break;
            case ILogger::Info:
                LOG_INFO(m_category, message);
                break;
            case ILogger::Warning:
                // Для медленных операций логируем как Warning
                if (elapsed > 1000) {  // Более 1 секунды
                    LOG_WARNING(m_category, QString("%1: %2 ms (SLOW)").arg(m_operationName).arg(elapsed));
                } else {
                    LOG_INFO(m_category, message);
                }
                break;
            default:
                LOG_DEBUG(m_category, message);
                break;
        }
    }
}

void Profiler::cancel()
{
    m_cancelled = true;
}

qint64 Profiler::elapsedMs() const
{
    return m_timer.elapsed();
}

