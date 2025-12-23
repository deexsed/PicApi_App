#include "UserActionTracker.h"
#include "../managers/LockManager.h"
#include "../managers/ResourceManager.h"
#include "../core/Logger.h"
#include "../core/Constants.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QDir>
#include <QStandardPaths>
#include <QDateTime>
#include <QDebug>
#include <QThread>
#include <QStack>
#include <QMetaEnum>

UserActionTracker::UserActionTracker(QObject *parent)
    : IUserActionTracker(parent)
    , m_cleanupTimer(new QTimer(this))
    , m_saveTimer(new QTimer(this))
{
    // Настроить таймеры
    m_cleanupTimer->setSingleShot(false);
    m_cleanupTimer->setInterval(Constants::ACTION_CLEANUP_INTERVAL_MS);
    connect(m_cleanupTimer, &QTimer::timeout, this, &UserActionTracker::onCleanupTimer);
    m_cleanupTimer->start();
    
    m_saveTimer->setSingleShot(false);
    m_saveTimer->setInterval(Constants::ACTION_SAVE_INTERVAL_MS);
    connect(m_saveTimer, &QTimer::timeout, this, &UserActionTracker::onSaveTimer);
    m_saveTimer->start();
    
    // Создать директорию для отчетов
    m_reportsDirectory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/reports";
    QDir().mkpath(m_reportsDirectory);
    
    // Путь к файлу с действиями
    m_actionsFilePath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/actions.json";
    
    // Загрузить сохраненные действия
    loadActionsFromDisk();
}

UserActionTracker::~UserActionTracker()
{
    // Сохранить действия перед уничтожением
    if (m_enabled) {
        saveActionsToDisk();
    }
}

QMutex* UserActionTracker::getMutex() const
{
    if (m_lockManager) {
        return m_lockManager->getMutex("userActions");
    }
    return const_cast<QMutex*>(&m_mutex);
}

qint64 UserActionTracker::recordAction(ActionType type, const QString &description, 
                                      const QVariantMap &details, ActionSeverity severity)
{
    if (!m_enabled) {
        return -1;
    }
    
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    ActionRecord record;
    record.id = m_nextActionId++;
    record.type = type;
    record.severity = severity;
    record.description = description;
    record.details = details;
    record.timestamp = QDateTime::currentDateTime();
    record.stackTrace = getStackTrace();
    record.contextInfo = QString::fromUtf8(QJsonDocument::fromVariant(getContextInfo()).toJson());
    
    m_actions.append(record);
    
    // Ограничить размер списка
    if (m_actions.size() > Constants::MAX_ACTION_RECORDS) {
        m_actions.removeFirst();
    }
    
    // Логировать все действия с деталями
    if (m_logger) {
        ILogger::LogLevel logLevel = ILogger::Debug;  // По умолчанию Debug для всех действий
        
        // Определить уровень логирования на основе типа и серьезности
        if (severity == Critical || type == Error || type == Crash) {
            logLevel = ILogger::Error;
        } else if (severity == High || type == Hang) {
            logLevel = ILogger::Warning;
        } else if (type == PageNavigation || type == ImageView || type == FavoriteToggle || 
                   type == ImageDownload || type == Search || type == FilterChange) {
            logLevel = ILogger::Info;  // Важные пользовательские действия
        }
        
        // Формировать детальное сообщение
        QString logMessage = QString("[%1] %2").arg(
            QMetaEnum::fromType<ActionType>().valueToKey(type),
            description
        );
        
        // Добавить детали, если они есть
        if (!details.isEmpty()) {
            QStringList detailParts;
            for (auto it = details.constBegin(); it != details.constEnd(); ++it) {
                detailParts << QString("%1=%2").arg(it.key(), it.value().toString());
            }
            if (!detailParts.isEmpty()) {
                logMessage += QString(" [%1]").arg(detailParts.join(", "));
            }
        }
        
        m_logger->log(logLevel, Logger::CATEGORY_GENERAL, logMessage);
    }
    
    emit actionRecorded(record.id, type);
    emit actionCountChanged();
    
    return record.id;
}

qint64 UserActionTracker::recordUserAction(const QString &description, 
                                          const QVariantMap &details, 
                                          ActionSeverity severity)
{
    // Автоматически определить тип действия по описанию
    ActionType type = PageNavigation;  // Значение по умолчанию
    QString lowerDesc = description.toLower();
    
    if (lowerDesc.contains("page") || lowerDesc.contains("navigate")) {
        type = PageNavigation;
    } else if (lowerDesc.contains("view") || lowerDesc.contains("image")) {
        type = ImageView;
    } else if (lowerDesc.contains("download")) {
        type = ImageDownload;
    } else if (lowerDesc.contains("favorite")) {
        type = FavoriteToggle;
    } else if (lowerDesc.contains("history")) {
        type = HistoryAdd;
    } else if (lowerDesc.contains("setting")) {
        type = SettingsChange;
    } else if (lowerDesc.contains("api") || lowerDesc.contains("request")) {
        type = ApiRequest;
    } else if (lowerDesc.contains("search")) {
        type = Search;
    } else if (lowerDesc.contains("filter")) {
        type = FilterChange;
    }
    
    return recordAction(type, description, details, severity);
}

qint64 UserActionTracker::recordError(const QString &errorMessage, 
                                     const QString &errorCode,
                                     const QStringList &stackTrace,
                                     const QVariantMap &context)
{
    QVariantMap details = context;
    details["errorCode"] = errorCode;
    details["errorMessage"] = errorMessage;
    
    QStringList fullStackTrace = stackTrace;
    if (fullStackTrace.isEmpty()) {
        fullStackTrace = getStackTrace();
    }
    
    qint64 errorId = recordAction(Error, errorMessage, details, Critical);
    
    // Сохранить стек вызовов
    if (!fullStackTrace.isEmpty()) {
        QMutex* mutex = getMutex();
        QMutexLocker locker(mutex);
        
        for (auto it = m_actions.rbegin(); it != m_actions.rend(); ++it) {
            if (it->id == errorId) {
                it->stackTrace = fullStackTrace;
                break;
            }
        }
    }
    
    emit errorRecorded(errorId, errorMessage);
    
    // Автоматически сгенерировать отчет
    autoGenerateErrorReport(errorId);
    
    return errorId;
}

qint64 UserActionTracker::recordCrash(const QString &crashReason,
                                     const QStringList &stackTrace,
                                     const QVariantMap &context)
{
    QVariantMap details = context;
    details["crashReason"] = crashReason;
    
    QStringList fullStackTrace = stackTrace;
    if (fullStackTrace.isEmpty()) {
        fullStackTrace = getStackTrace();
    }
    
    qint64 crashId = recordAction(Crash, crashReason, details, Critical);
    
    // Сохранить стек вызовов
    if (!fullStackTrace.isEmpty()) {
        QMutex* mutex = getMutex();
        QMutexLocker locker(mutex);
        
        // Найти и обновить запись с аварийным завершением
        for (int i = m_actions.size() - 1; i >= 0; --i) {
            if (m_actions[i].id == crashId) {
                m_actions[i].stackTrace = fullStackTrace;
                break;
            }
        }
    }
    
    emit crashRecorded(crashId, crashReason);
    
    // Автоматически сгенерировать отчет
    QString reportPath = autoGenerateErrorReport(crashId);
    
    // Сохранить действия перед завершением
    saveActionsToDisk();
    
    return crashId;
}

qint64 UserActionTracker::recordHang(qint64 hangDuration, const QVariantMap &context)
{
    QVariantMap details = context;
    details["hangDuration"] = hangDuration;
    
    QString description = QString("Application hang detected: %1 ms").arg(hangDuration);
    
    return recordAction(Hang, description, details, High);
}

QList<QVariantMap> UserActionTracker::getRecentActions(int count) const
{
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    QList<QVariantMap> result;
    int startIndex = qMax(0, m_actions.size() - count);
    
    for (int i = startIndex; i < m_actions.size(); ++i) {
        result.append(actionRecordToMap(m_actions[i]));
    }
    
    return result;
}

QList<QVariantMap> UserActionTracker::getActionsInPeriod(const QDateTime &startTime, 
                                                         const QDateTime &endTime) const
{
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    QList<QVariantMap> result;
    
    for (const auto &action : m_actions) {
        if (action.timestamp >= startTime && action.timestamp <= endTime) {
            result.append(actionRecordToMap(action));
        }
    }
    
    return result;
}

QList<QVariantMap> UserActionTracker::getActionsByType(ActionType type, int count) const
{
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    QList<QVariantMap> result;
    
    // Итерируемся в обратном порядке для получения последних действий
    for (int i = m_actions.size() - 1; i >= 0 && result.size() < count; --i) {
        if (m_actions[i].type == type) {
            result.prepend(actionRecordToMap(m_actions[i]));
        }
    }
    
    return result;
}

QString UserActionTracker::generateErrorReport(qint64 errorId, 
                                              bool includeActions,
                                              int actionCount) const
{
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    // Найти действие с ошибкой
    const ActionRecord* errorAction = nullptr;
    for (const auto &action : m_actions) {
        if (action.id == errorId) {
            errorAction = &action;
            break;
        }
    }
    
    if (!errorAction) {
        return QString();
    }
    
    QVariantMap metadata;
    metadata["reportType"] = "error";
    metadata["errorId"] = errorId;
    metadata["generatedAt"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    metadata["applicationVersion"] = "1.0.0";
    metadata["platform"] = QSysInfo::prettyProductName();
    
    QList<ActionRecord> actionsForReport;
    actionsForReport.append(*errorAction);
    
    if (includeActions) {
        // Добавить последние действия перед ошибкой
        int errorIndex = -1;
        for (int i = 0; i < m_actions.size(); ++i) {
            if (m_actions[i].id == errorId) {
                errorIndex = i;
                break;
            }
        }
        
        if (errorIndex >= 0) {
            int startIndex = qMax(0, errorIndex - actionCount);
            for (int i = startIndex; i < errorIndex; ++i) {
                actionsForReport.append(m_actions[i]);
            }
        }
    }
    
    return createJsonReport(actionsForReport, metadata);
}

QString UserActionTracker::generateFullReport(int actionCount) const
{
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    QVariantMap metadata;
    metadata["reportType"] = "full";
    metadata["generatedAt"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    metadata["applicationVersion"] = "1.0.0";
    metadata["platform"] = QSysInfo::prettyProductName();
    metadata["totalActions"] = m_actions.size();
    
    // Получить последние действия напрямую из m_actions
    QList<ActionRecord> actionsForReport;
    int startIndex = qMax(0, m_actions.size() - actionCount);
    for (int i = startIndex; i < m_actions.size(); ++i) {
        actionsForReport.append(m_actions[i]);
    }
    
    return createJsonReport(actionsForReport, metadata);
}

bool UserActionTracker::saveReportToFile(const QString &report, const QString &filePath) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (m_logger) {
            m_logger->error("UserActionTracker", 
                          QString("Failed to save report to %1: %2").arg(filePath, file.errorString()));
        }
        return false;
    }
    
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << report;
    file.close();
    
    if (m_logger) {
        m_logger->info("UserActionTracker", QString("Report saved to %1").arg(filePath));
    }
    
    return true;
}

void UserActionTracker::cleanupOldRecords(int keepCount)
{
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    if (m_actions.size() > keepCount) {
        int removeCount = m_actions.size() - keepCount;
        m_actions.erase(m_actions.begin(), m_actions.begin() + removeCount);
        emit actionCountChanged();
        
        if (m_logger) {
            m_logger->debug("UserActionTracker", 
                          QString("Cleaned up %1 old action records").arg(removeCount));
        }
    }
}

int UserActionTracker::actionCount() const
{
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    return m_actions.size();
}

void UserActionTracker::setEnabled(bool enabled)
{
    if (m_enabled != enabled) {
        m_enabled = enabled;
        emit enabledChanged();
        
        if (m_logger) {
            m_logger->info("UserActionTracker", 
                          QString("User action tracking %1").arg(enabled ? "enabled" : "disabled"));
        }
    }
}

bool UserActionTracker::isEnabled() const
{
    return m_enabled;
}

void UserActionTracker::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
}

void UserActionTracker::setResourceManager(ResourceManager *resourceManager)
{
    m_resourceManager = resourceManager;
}

void UserActionTracker::setLogger(ILogger *logger)
{
    m_logger = logger;
}

QString UserActionTracker::getReportsDirectory() const
{
    return m_reportsDirectory;
}

QString UserActionTracker::autoGenerateErrorReport(qint64 errorId)
{
    QString report = generateErrorReport(errorId, true, Constants::ERROR_REPORT_ACTION_COUNT);
    
    if (report.isEmpty()) {
        return QString();
    }
    
    QString fileName = QString("error_report_%1_%2.json")
                      .arg(errorId)
                      .arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
    QString filePath = m_reportsDirectory + "/" + fileName;
    
    if (saveReportToFile(report, filePath)) {
        return filePath;
    }
    
    return QString();
}

void UserActionTracker::onCleanupTimer()
{
    cleanupOldRecords(Constants::MAX_ACTION_RECORDS);
}

void UserActionTracker::onSaveTimer()
{
    if (m_enabled) {
        saveActionsToDisk();
    }
}

QStringList UserActionTracker::getStackTrace(int skipFrames) const
{
    QStringList stack;
    // В Qt нет стандартного способа получить стек вызовов
    // Используем упрощенную версию через QDebug
    // В production можно использовать библиотеки типа backward-cpp
    
    // Для Windows можно использовать CaptureStackBackTrace
    // Для Linux - backtrace()
    // Пока возвращаем пустой список, можно расширить позже
    
    return stack;
}

QVariantMap UserActionTracker::getContextInfo() const
{
    QVariantMap context;
    context["threadId"] = reinterpret_cast<qint64>(QThread::currentThreadId());
    context["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    
    if (m_resourceManager) {
        context["memoryUsageMB"] = m_resourceManager->memoryUsageMB();
        context["cpuUsagePercent"] = m_resourceManager->cpuUsagePercent();
    }
    
    return context;
}

void UserActionTracker::saveActionsToDisk()
{
    if (m_actions.isEmpty()) {
        return;
    }
    
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    QJsonArray actionsArray;
    for (const auto &action : m_actions) {
        QJsonObject actionObj;
        actionObj["id"] = static_cast<qint64>(action.id);
        actionObj["type"] = QMetaEnum::fromType<ActionType>().valueToKey(action.type);
        actionObj["severity"] = QMetaEnum::fromType<ActionSeverity>().valueToKey(action.severity);
        actionObj["description"] = action.description;
        actionObj["details"] = QJsonObject::fromVariantMap(action.details);
        actionObj["timestamp"] = action.timestamp.toString(Qt::ISODate);
        actionObj["stackTrace"] = QJsonArray::fromStringList(action.stackTrace);
        actionObj["contextInfo"] = action.contextInfo;
        
        actionsArray.append(actionObj);
    }
    
    QJsonObject root;
    root["version"] = "1.0";
    root["savedAt"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    root["nextActionId"] = static_cast<qint64>(m_nextActionId);
    root["actions"] = actionsArray;
    
    QJsonDocument doc(root);
    
    QFile file(m_actionsFilePath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&file);
        out.setEncoding(QStringConverter::Utf8);
        out << doc.toJson();
        file.close();
    }
}

void UserActionTracker::loadActionsFromDisk()
{
    QFile file(m_actionsFilePath);
    if (!file.exists() || !file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }
    
    QByteArray data = file.readAll();
    file.close();
    
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    
    if (error.error != QJsonParseError::NoError) {
        if (m_logger) {
            m_logger->warning("UserActionTracker", 
                            QString("Failed to parse actions file: %1").arg(error.errorString()));
        }
        return;
    }
    
    QJsonObject root = doc.object();
    m_nextActionId = root["nextActionId"].toInt(1);
    
    QJsonArray actionsArray = root["actions"].toArray();
    
    QMutex* mutex = getMutex();
    QMutexLocker locker(mutex);
    
    m_actions.clear();
    for (const QJsonValue &value : actionsArray) {
        QJsonObject actionObj = value.toObject();
        
        ActionRecord record;
        record.id = actionObj["id"].toInt();
        record.type = static_cast<ActionType>(
            QMetaEnum::fromType<ActionType>().keyToValue(actionObj["type"].toString().toLatin1().constData())
        );
        record.severity = static_cast<ActionSeverity>(
            QMetaEnum::fromType<ActionSeverity>().keyToValue(actionObj["severity"].toString().toLatin1().constData())
        );
        record.description = actionObj["description"].toString();
        record.details = actionObj["details"].toObject().toVariantMap();
        record.timestamp = QDateTime::fromString(actionObj["timestamp"].toString(), Qt::ISODate);
        
        QJsonArray stackArray = actionObj["stackTrace"].toArray();
        for (const QJsonValue &stackValue : stackArray) {
            record.stackTrace.append(stackValue.toString());
        }
        
        record.contextInfo = actionObj["contextInfo"].toString();
        
        m_actions.append(record);
    }
    
    emit actionCountChanged();
}

QVariantMap UserActionTracker::actionRecordToMap(const ActionRecord &record) const
{
    QVariantMap map;
    map["id"] = record.id;
    map["type"] = QMetaEnum::fromType<ActionType>().valueToKey(record.type);
    map["severity"] = QMetaEnum::fromType<ActionSeverity>().valueToKey(record.severity);
    map["description"] = record.description;
    map["details"] = record.details;
    map["timestamp"] = record.timestamp.toString(Qt::ISODate);
    map["stackTrace"] = record.stackTrace;
    map["contextInfo"] = record.contextInfo;
    return map;
}

QString UserActionTracker::createJsonReport(const QList<ActionRecord> &actions, 
                                           const QVariantMap &metadata) const
{
    QJsonObject report;
    
    // Метаданные
    QJsonObject metaObj = QJsonObject::fromVariantMap(metadata);
    report["metadata"] = metaObj;
    
    // Действия
    QJsonArray actionsArray;
    for (const auto &action : actions) {
        QJsonObject actionObj;
        actionObj["id"] = static_cast<qint64>(action.id);
        actionObj["type"] = QMetaEnum::fromType<ActionType>().valueToKey(action.type);
        actionObj["severity"] = QMetaEnum::fromType<ActionSeverity>().valueToKey(action.severity);
        actionObj["description"] = action.description;
        actionObj["details"] = QJsonObject::fromVariantMap(action.details);
        actionObj["timestamp"] = action.timestamp.toString(Qt::ISODate);
        actionObj["stackTrace"] = QJsonArray::fromStringList(action.stackTrace);
        actionObj["contextInfo"] = action.contextInfo;
        
        actionsArray.append(actionObj);
    }
    report["actions"] = actionsArray;
    
    QJsonDocument doc(report);
    return QString::fromUtf8(doc.toJson(QJsonDocument::Indented));
}

