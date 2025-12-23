#include "Logger.h"
#include <QDebug>
#include <QMutexLocker>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QDir>
#include <QStandardPaths>
#include <QDateTime>
#include <QLoggingCategory>

// Предопределенные категории логирования
const QString Logger::CATEGORY_CACHE = "CacheManager";
const QString Logger::CATEGORY_IMAGE = "ImageManager";
const QString Logger::CATEGORY_API = "ApiManager";
const QString Logger::CATEGORY_LOCK = "LockManager";
const QString Logger::CATEGORY_RESOURCE = "ResourceManager";
const QString Logger::CATEGORY_SETTINGS = "SettingsManager";
const QString Logger::CATEGORY_NETWORK = "Network";
const QString Logger::CATEGORY_DATABASE = "Database";
const QString Logger::CATEGORY_GENERAL = "General";

Logger* Logger::s_instance = nullptr;

Logger::Logger(QObject *parent)
    : ILogger(parent)
    , m_minimumLevel(Debug)  // По умолчанию логируем все
    , m_logFile(nullptr)
{
    // Установить формат сообщений по умолчанию
    setMessagePattern("[%{time yyyy-MM-dd hh:mm:ss.zzz}] [%{category}] %{message}");
}

Logger::~Logger()
{
    QMutexLocker locker(&m_mutex);
    if (m_logFile) {
        if (m_logFile->isOpen()) {
            m_logFile->close();
        }
        delete m_logFile;
        m_logFile = nullptr;
    }
}

Logger* Logger::instance()
{
    return s_instance;
}

void Logger::setInstance(Logger *logger)
{
    s_instance = logger;
}

QLoggingCategory* Logger::getCategory(const QString &category)
{
    return getOrCreateCategory(category);
}

QLoggingCategory* Logger::getOrCreateCategory(const QString &category)
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_categories.find(category);
    if (it != m_categories.end()) {
        return it.value();
    }
    
    // Создать новую категорию (QLoggingCategory требует статическую строку)
    // Используем QByteArray для хранения данных категории
    QByteArray categoryData = category.toLocal8Bit();
    QLoggingCategory *cat = new QLoggingCategory(categoryData.constData());
    m_categories[category] = cat;
    return cat;
}

bool Logger::shouldLog(LogLevel level) const
{
    return level >= m_minimumLevel;
}

QtMsgType Logger::levelToMsgType(LogLevel level) const
{
    switch (level) {
        case Debug:
            return QtDebugMsg;
        case Info:
            return QtInfoMsg;
        case Warning:
            return QtWarningMsg;
        case Error:
        case Critical:
            return QtCriticalMsg;
        case Production:
            return QtInfoMsg;  // Production логи как Info
        default:
            return QtDebugMsg;
    }
}

void Logger::log(LogLevel level, const QString &category, const QString &message)
{
    if (!shouldLog(level)) {
        return;
    }
    
    QLoggingCategory *cat = getOrCreateCategory(category);
    if (!cat) {
        return;
    }
    
    QtMsgType msgType = levelToMsgType(level);
    QString formattedMessage = QString("[%1] %2").arg(category, message);
    
    // Записать в файл, если включено
    if (m_logFile && m_logFile->isOpen()) {
        QMutexLocker locker(&m_mutex);
        QTextStream stream(m_logFile);
        QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz");
        QString levelStr;
        switch (level) {
            case Debug: levelStr = "DEBUG"; break;
            case Info: levelStr = "INFO"; break;
            case Warning: levelStr = "WARNING"; break;
            case Error: levelStr = "ERROR"; break;
            case Critical: levelStr = "CRITICAL"; break;
            case Production: levelStr = "PRODUCTION"; break;
            default: levelStr = "UNKNOWN"; break;
        }
        stream << QString("[%1] [%2] [%3] %4\n")
                  .arg(timestamp, levelStr, category, message);
        stream.flush();
    }
    
    // Используем стандартные функции Qt для логирования
    // QLoggingCategory используется для проверки, нужно ли логировать
    switch (msgType) {
        case QtDebugMsg:
            if (cat->isDebugEnabled()) {
                qDebug().noquote() << formattedMessage;
            }
            break;
        case QtInfoMsg:
            if (cat->isInfoEnabled()) {
                qInfo().noquote() << formattedMessage;
            }
            break;
        case QtWarningMsg:
            if (cat->isWarningEnabled()) {
                qWarning().noquote() << formattedMessage;
            }
            break;
        case QtCriticalMsg:
            if (cat->isCriticalEnabled()) {
                qCritical().noquote() << formattedMessage;
            }
            break;
        default:
            break;
    }
}

void Logger::debug(const QString &category, const QString &message)
{
    log(Debug, category, message);
}

void Logger::info(const QString &category, const QString &message)
{
    log(Info, category, message);
}

void Logger::warning(const QString &category, const QString &message)
{
    log(Warning, category, message);
}

void Logger::error(const QString &category, const QString &message)
{
    log(Error, category, message);
}

void Logger::critical(const QString &category, const QString &message)
{
    log(Critical, category, message);
}

void Logger::production(const QString &category, const QString &message)
{
    log(Production, category, message);
}

void Logger::setMinimumLevel(LogLevel level)
{
    QMutexLocker locker(&m_mutex);
    m_minimumLevel = level;
}

ILogger::LogLevel Logger::minimumLevel() const
{
    QMutexLocker locker(&m_mutex);
    return m_minimumLevel;
}

void Logger::setCategoryEnabled(const QString &category, bool enabled)
{
    QLoggingCategory *cat = getOrCreateCategory(category);
    if (cat) {
        cat->setEnabled(QtDebugMsg, enabled);
        cat->setEnabled(QtInfoMsg, enabled);
        cat->setEnabled(QtWarningMsg, enabled);
        cat->setEnabled(QtCriticalMsg, enabled);
    }
}

bool Logger::isCategoryEnabled(const QString &category) const
{
    QLoggingCategory *cat = const_cast<Logger*>(this)->getOrCreateCategory(category);
    if (cat) {
        return cat->isDebugEnabled() || cat->isInfoEnabled() || 
               cat->isWarningEnabled() || cat->isCriticalEnabled();
    }
    return false;
}

bool Logger::setLogFile(const QString &filePath)
{
    QMutexLocker locker(&m_mutex);
    
    // Закрыть текущий файл, если открыт
    if (m_logFile) {
        if (m_logFile->isOpen()) {
            m_logFile->close();
        }
        delete m_logFile;
        m_logFile = nullptr;
    }
    
    if (filePath.isEmpty()) {
        m_logFilePath.clear();
        return true;
    }
    
    // Создать директорию, если не существует
    QFileInfo fileInfo(filePath);
    QDir dir = fileInfo.absoluteDir();
    if (!dir.exists()) {
        if (!dir.mkpath(".")) {
            qWarning() << "Logger: Failed to create log directory:" << dir.absolutePath();
            return false;
        }
    }
    
    // Открыть файл для записи (append mode)
    m_logFile = new QFile(filePath);
    if (!m_logFile->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        qWarning() << "Logger: Failed to open log file:" << filePath << m_logFile->errorString();
        delete m_logFile;
        m_logFile = nullptr;
        m_logFilePath.clear();
        return false;
    }
    
    m_logFilePath = filePath;
    return true;
}

QString Logger::logFile() const
{
    QMutexLocker locker(&m_mutex);
    return m_logFilePath;
}

void Logger::setMessagePattern(const QString &pattern)
{
    if (pattern.isEmpty()) {
        // Формат по умолчанию: [timestamp] [category] message
        qSetMessagePattern("[%{time yyyy-MM-dd hh:mm:ss.zzz}] [%{category}] %{message}");
    } else {
        qSetMessagePattern(pattern);
    }
}

