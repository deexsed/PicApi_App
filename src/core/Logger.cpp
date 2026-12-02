#include "Logger.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGlobalStatic>
#include <QMutex>
#include <QString>

#include <cstdio>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

Q_LOGGING_CATEGORY(logApp, "picapi.app", QtInfoMsg)
Q_LOGGING_CATEGORY(logApi, "picapi.api", QtInfoMsg)
Q_LOGGING_CATEGORY(logCache, "picapi.cache", QtInfoMsg)
Q_LOGGING_CATEGORY(logDatabase, "picapi.database", QtInfoMsg)
Q_LOGGING_CATEGORY(logFavorites, "picapi.favorites", QtInfoMsg)
Q_LOGGING_CATEGORY(logHistory, "picapi.history", QtInfoMsg)
Q_LOGGING_CATEGORY(logImage, "picapi.image", QtInfoMsg)
Q_LOGGING_CATEGORY(logLock, "picapi.lock", QtInfoMsg)
Q_LOGGING_CATEGORY(logNetwork, "picapi.network", QtInfoMsg)
Q_LOGGING_CATEGORY(logProgress, "picapi.progress", QtInfoMsg)
Q_LOGGING_CATEGORY(logResource, "picapi.resources", QtInfoMsg)
Q_LOGGING_CATEGORY(logSettings, "picapi.settings", QtInfoMsg)
Q_LOGGING_CATEGORY(logTiming, "picapi.timing", QtInfoMsg)
Q_LOGGING_CATEGORY(logTranslations, "picapi.translations", QtInfoMsg)
Q_LOGGING_CATEGORY(logReports, "picapi.reports", QtInfoMsg)
Q_LOGGING_CATEGORY(logWatchdog, "picapi.watchdog", QtInfoMsg)

namespace {

struct LogOutput
{
    QMutex mutex;
    QFile file;
};

Q_GLOBAL_STATIC(LogOutput, logOutput)

QString levelName(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg: return QStringLiteral("DEBUG");
    case QtInfoMsg: return QStringLiteral("INFO");
    case QtWarningMsg: return QStringLiteral("WARN");
    case QtCriticalMsg: return QStringLiteral("ERROR");
    case QtFatalMsg: return QStringLiteral("FATAL");
    }
    return {};
}

QString oneLine(const QString &message)
{
    QString result;
    result.reserve(message.size());
    for (const QChar character : message) {
        switch (character.unicode()) {
        case '\n': result += QStringLiteral("\\n"); break;
        case '\r': result += QStringLiteral("\\r"); break;
        case '\t': result += QStringLiteral("\\t"); break;
        default:
            if (character.category() == QChar::Other_Control
                || character.category() == QChar::Separator_Line
                || character.category() == QChar::Separator_Paragraph) {
                result += QStringLiteral("\\u%1").arg(static_cast<unsigned>(character.unicode()), 4, 16, QLatin1Char('0'));
            } else {
                result += character;
            }
        }
    }
    return result;
}

#ifdef Q_OS_WIN
void attachParentConsole()
{
    const HANDLE handle = GetStdHandle(STD_ERROR_HANDLE);
    if (handle == nullptr || handle == INVALID_HANDLE_VALUE || GetFileType(handle) == FILE_TYPE_UNKNOWN) {
        AttachConsole(ATTACH_PARENT_PROCESS);
    }
}
#endif

void writeConsole(const QString &line)
{
#ifdef Q_OS_WIN
    const HANDLE handle = GetStdHandle(STD_ERROR_HANDLE);
    if (handle == nullptr || handle == INVALID_HANDLE_VALUE) {
        return;
    }

    DWORD written;
    DWORD mode;
    if (GetConsoleMode(handle, &mode)) {
        WriteConsoleW(handle, line.utf16(), static_cast<DWORD>(line.size()), &written, nullptr);
    } else {
        const QByteArray utf8 = line.toUtf8();
        WriteFile(handle, utf8.constData(), static_cast<DWORD>(utf8.size()), &written, nullptr);
    }
#else
    const QByteArray utf8 = line.toUtf8();
    std::fwrite(utf8.constData(), 1, utf8.size(), stderr);
    std::fflush(stderr);
#endif
}

void handleMessage(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const QLatin1StringView category(context.category ? context.category : "default");
    constexpr QLatin1StringView appPrefix("picapi.");
    const bool isApp = category.startsWith(appPrefix);
    const bool isDiagnostic = type != QtDebugMsg && type != QtInfoMsg;
    if (!isApp && !isDiagnostic) {
        return;
    }

    const QString channel = isApp ? category.sliced(appPrefix.size()).toString() : category.toString();
    const QString level = levelName(type).leftJustified(5);
    const QString text = oneLine(message);
    auto *output = logOutput();
    if (!output) {
        return;
    }

    const QMutexLocker lock(&output->mutex);
    const QDateTime now = QDateTime::currentDateTime();
    const QString entry = QStringLiteral("%1 [%2] %3\n").arg(level, channel, text);

    if (isDiagnostic || type == QtDebugMsg || category == "picapi.app") {
        writeConsole(now.toString(QStringLiteral("HH:mm:ss")) + QLatin1StringView("  ") + entry);
    }

    if (output->file.isOpen()) {
        const QByteArray line = (now.toUTC().toString(Qt::ISODateWithMs) + QLatin1Char(' ') + entry).toUtf8();
        if (output->file.write(line) != line.size()) {
            const QString error = oneLine(output->file.errorString());
            output->file.close();
            writeConsole(QStringLiteral("%1  WARN  [app] Log file write failed: %2\n")
                             .arg(now.toString(QStringLiteral("HH:mm:ss")), error));
        }
    }
}

} // namespace

Logger::Logger()
{
#ifdef Q_OS_WIN
    attachParentConsole();
#endif
    m_previousHandler = qInstallMessageHandler(handleMessage);
}

Logger::~Logger()
{
    qInstallMessageHandler(m_previousHandler);
    auto &output = *logOutput();
    const QMutexLocker lock(&output.mutex);
    output.file.close();
}

void Logger::openFile(const QString &directory)
{
    if (directory.isEmpty() || !QDir().mkpath(directory)) {
        qCWarning(logApp).noquote() << "Cannot create log directory" << directory;
        return;
    }

    QString error;
    const QString path = QDir(directory).filePath(QStringLiteral("picapi.log"));
    {
        auto &output = *logOutput();
        const QMutexLocker lock(&output.mutex);
        output.file.setFileName(path);
        if (!output.file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Unbuffered)) {
            error = output.file.errorString();
        }
    }

    if (!error.isEmpty()) {
        qCWarning(logApp).noquote() << "Cannot open log file" << path << "-" << error;
    }
}
