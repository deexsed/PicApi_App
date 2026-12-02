#include "Profiler.h"

Profiler::~Profiler()
{
    if (m_timer.isValid()) {
        qCDebug(logTiming).noquote() << m_operationName << "-" << m_timer.elapsed() << "ms";
    }
}
