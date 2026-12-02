#pragma once

#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(logApp)
Q_DECLARE_LOGGING_CATEGORY(logApi)
Q_DECLARE_LOGGING_CATEGORY(logCache)
Q_DECLARE_LOGGING_CATEGORY(logDatabase)
Q_DECLARE_LOGGING_CATEGORY(logFavorites)
Q_DECLARE_LOGGING_CATEGORY(logHistory)
Q_DECLARE_LOGGING_CATEGORY(logImage)
Q_DECLARE_LOGGING_CATEGORY(logLock)
Q_DECLARE_LOGGING_CATEGORY(logNetwork)
Q_DECLARE_LOGGING_CATEGORY(logProgress)
Q_DECLARE_LOGGING_CATEGORY(logResource)
Q_DECLARE_LOGGING_CATEGORY(logSettings)
Q_DECLARE_LOGGING_CATEGORY(logTiming)
Q_DECLARE_LOGGING_CATEGORY(logTranslations)
Q_DECLARE_LOGGING_CATEGORY(logReports)
Q_DECLARE_LOGGING_CATEGORY(logWatchdog)

class Logger final
{
public:
    Logger();
    ~Logger();

    Logger(const Logger &) = delete;
    Logger &operator=(const Logger &) = delete;

    void openFile(const QString &directory);

private:
    QtMessageHandler m_previousHandler;
};
