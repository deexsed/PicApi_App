#include "CrashHandler.h"
#include "../core/interfaces/IUserActionTracker.h"
#include "../core/interfaces/ILogger.h"
#include "../core/Constants.h"
#include <QDateTime>
#include <QDebug>
#include <QCoreApplication>
#include <QTimer>
#include <QElapsedTimer>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dbghelp.h>
#elif defined(Q_OS_LINUX)
#include <execinfo.h>
#include <signal.h>
#include <unistd.h>
#endif

CrashHandler* CrashHandler::s_instance = nullptr;

CrashHandler::CrashHandler(QObject *parent)
    : QObject(parent)
    , m_hangDetectionTimer(new QTimer(this))
    , m_watchdogTimer(new QTimer(this))
    , m_lastActivityTime(0)
    , m_hangDetectionEnabled(true)
    , m_hangDetectionInterval(Constants::HANG_DETECTION_THRESHOLD_MS)
{
    s_instance = this;
    
    // Настроить таймер обнаружения зависаний
    m_hangDetectionTimer->setSingleShot(false);
    m_hangDetectionTimer->setInterval(m_hangDetectionInterval);
    connect(m_hangDetectionTimer, &QTimer::timeout, this, &CrashHandler::onHangDetectionTimer);
    
    // Настроить watchdog таймер (проверка каждые 5 секунд)
    m_watchdogTimer->setSingleShot(false);
    m_watchdogTimer->setInterval(5000);
    connect(m_watchdogTimer, &QTimer::timeout, this, &CrashHandler::onWatchdogTimer);
    
    markActivity();
}

CrashHandler::~CrashHandler()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

void CrashHandler::setUserActionTracker(IUserActionTracker *tracker)
{
    m_userActionTracker = tracker;
}

void CrashHandler::setLogger(ILogger *logger)
{
    m_logger = logger;
}

bool CrashHandler::initialize()
{
#ifdef Q_OS_WIN
    // Установить обработчик необработанных исключений для Windows
    SetUnhandledExceptionFilter([](EXCEPTION_POINTERS* ExceptionInfo) -> LONG {
        if (CrashHandler::s_instance) {
            QStringList stackTrace;
            // Получить стек вызовов через StackWalk64
            // Упрощенная версия - в production можно использовать более полную реализацию
            stackTrace.append("Windows exception occurred");
            
            CrashHandler::s_instance->generateCrashReport(
                ExceptionInfo->ExceptionRecord->ExceptionCode,
                stackTrace
            );
        }
        return EXCEPTION_EXECUTE_HANDLER;
    });
#elif defined(Q_OS_LINUX)
    // Установить обработчики сигналов для Linux
    signal(SIGSEGV, CrashHandler::crashSignalHandler);
    signal(SIGABRT, CrashHandler::crashSignalHandler);
    signal(SIGFPE, CrashHandler::crashSignalHandler);
    signal(SIGILL, CrashHandler::crashSignalHandler);
    signal(SIGBUS, CrashHandler::crashSignalHandler);
#endif
    
    if (m_hangDetectionEnabled) {
        m_hangDetectionTimer->start();
        m_watchdogTimer->start();
    }
    
    if (m_logger) {
        m_logger->info("CrashHandler", "Crash handler initialized");
    }
    
    return true;
}

void CrashHandler::setHangDetectionEnabled(bool enabled)
{
    m_hangDetectionEnabled = enabled;
    
    if (enabled) {
        m_hangDetectionTimer->start();
        m_watchdogTimer->start();
        markActivity();
    } else {
        m_hangDetectionTimer->stop();
        m_watchdogTimer->stop();
    }
}

bool CrashHandler::isHangDetectionEnabled() const
{
    return m_hangDetectionEnabled;
}

void CrashHandler::setHangDetectionInterval(int intervalMs)
{
    m_hangDetectionInterval = intervalMs;
    m_hangDetectionTimer->setInterval(intervalMs);
}

void CrashHandler::markActivity()
{
    m_lastActivityTime = QDateTime::currentMSecsSinceEpoch();
}

void CrashHandler::onHangDetectionTimer()
{
    if (!m_hangDetectionEnabled) {
        return;
    }
    
    qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
    qint64 timeSinceLastActivity = currentTime - m_lastActivityTime;
    
    if (timeSinceLastActivity >= m_hangDetectionInterval) {
        // Обнаружено зависание
        if (m_userActionTracker) {
            QVariantMap context;
            context["timeSinceLastActivity"] = timeSinceLastActivity;
            m_userActionTracker->recordHang(timeSinceLastActivity, context);
        }
        
        emit hangDetected(timeSinceLastActivity);
        
        if (m_logger) {
            m_logger->warning("CrashHandler", 
                            QString("Application hang detected: %1 ms").arg(timeSinceLastActivity));
        }
    }
}

void CrashHandler::onWatchdogTimer()
{
    // Просто обновляем время последней активности, если приложение отвечает
    // Это означает, что таймер работает и приложение не зависло
    markActivity();
}

void CrashHandler::crashSignalHandler(int signal)
{
    if (s_instance) {
        QStringList stackTrace = s_instance->getStackTrace();
        s_instance->generateCrashReport(signal, stackTrace);
    }
    
    // Вызвать стандартный обработчик
    ::signal(signal, SIG_DFL);  // Используем :: для явного указания глобальной функции
    raise(signal);
}

QStringList CrashHandler::getStackTrace() const
{
    QStringList stack;
    
#ifdef Q_OS_WIN
    // Для Windows можно использовать StackWalk64 из dbghelp.h
    // Упрощенная версия
    stack.append("Windows stack trace (simplified)");
#elif defined(Q_OS_LINUX)
    void *array[50];
    int size = backtrace(array, 50);
    char **strings = backtrace_symbols(array, size);
    
    for (int i = 0; i < size; ++i) {
        stack.append(QString::fromUtf8(strings[i]));
    }
    
    free(strings);
#else
    stack.append("Stack trace not available on this platform");
#endif
    
    return stack;
}

void CrashHandler::generateCrashReport(int signal, const QStringList &stackTrace)
{
    QString signalName;
    switch (signal) {
#ifdef Q_OS_LINUX
        case SIGSEGV: signalName = "SIGSEGV (Segmentation fault)"; break;
        case SIGABRT: signalName = "SIGABRT (Abort)"; break;
        case SIGFPE: signalName = "SIGFPE (Floating point exception)"; break;
        case SIGILL: signalName = "SIGILL (Illegal instruction)"; break;
        case SIGBUS: signalName = "SIGBUS (Bus error)"; break;
#endif
        default: signalName = QString("Signal %1").arg(signal); break;
    }
    
    QString crashReason = QString("Application crashed with signal: %1").arg(signalName);
    
    if (m_userActionTracker) {
        QVariantMap context;
        context["signal"] = signal;
        context["signalName"] = signalName;
        context["platform"] = QSysInfo::prettyProductName();
        
        m_userActionTracker->recordCrash(crashReason, stackTrace, context);
    }
    
    if (m_logger) {
        m_logger->critical("CrashHandler", crashReason);
        for (const QString &frame : stackTrace) {
            m_logger->critical("CrashHandler", frame);
        }
    }
    
    emit crashDetected(signal);
}

