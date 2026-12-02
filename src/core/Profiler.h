#pragma once

#include "Logger.h"

#include <QElapsedTimer>
#include <QString>

class Profiler final
{
public:
    template <typename OperationName>
    explicit Profiler(OperationName operationName)
    {
        if (logTiming().isDebugEnabled()) {
            m_operationName = operationName();
            m_timer.start();
        }
    }

    ~Profiler();

    Profiler(const Profiler &) = delete;
    Profiler &operator=(const Profiler &) = delete;

private:
    QElapsedTimer m_timer;
    QString m_operationName;
};
