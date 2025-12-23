#ifndef USERACTIONTRACKER_H
#define USERACTIONTRACKER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QDateTime>
#include <QList>
#include <QMutex>
#include <QTimer>
#include <QPointer>
#include <memory>
#include "../core/interfaces/IUserActionTracker.h"
#include "../core/interfaces/ILogger.h"
#include "../core/Constants.h"

class LockManager;
class ResourceManager;

/**
 * @brief Реализация отслеживания действий пользователя
 * 
 * Отвечает за:
 * - Запись всех действий пользователя в интерфейсе
 * - Сохранение контекста действий (код, параметры, стек вызовов)
 * - Генерацию отчетов об ошибках
 * - Обработку аварийных завершений и зависаний
 * - Автоматическую очистку старых записей
 */
class UserActionTracker : public IUserActionTracker
{
    Q_OBJECT
    Q_PROPERTY(int actionCount READ actionCount NOTIFY actionCountChanged)
    Q_PROPERTY(bool enabled READ isEnabled WRITE setEnabled NOTIFY enabledChanged)
    
public:
    /**
     * @brief Конструктор
     * @param parent Родительский объект
     */
    explicit UserActionTracker(QObject *parent = nullptr);
    ~UserActionTracker() override;
    
    // Реализация интерфейса IUserActionTracker
    qint64 recordAction(ActionType type, const QString &description, 
                       const QVariantMap &details = QVariantMap(),
                       ActionSeverity severity = Normal) override;
    
    qint64 recordUserAction(const QString &description, 
                           const QVariantMap &details = QVariantMap(),
                           ActionSeverity severity = Normal) override;
    
    qint64 recordError(const QString &errorMessage, 
                      const QString &errorCode = QString(),
                      const QStringList &stackTrace = QStringList(),
                      const QVariantMap &context = QVariantMap()) override;
    
    qint64 recordCrash(const QString &crashReason,
                      const QStringList &stackTrace = QStringList(),
                      const QVariantMap &context = QVariantMap()) override;
    
    qint64 recordHang(qint64 hangDuration,
                     const QVariantMap &context = QVariantMap()) override;
    
    QList<QVariantMap> getRecentActions(int count = 100) const override;
    QList<QVariantMap> getActionsInPeriod(const QDateTime &startTime, 
                                         const QDateTime &endTime) const override;
    QList<QVariantMap> getActionsByType(ActionType type, int count = 100) const override;
    
    QString generateErrorReport(qint64 errorId, 
                               bool includeActions = true,
                               int actionCount = 50) const override;
    
    QString generateFullReport(int actionCount = 100) const override;
    bool saveReportToFile(const QString &report, const QString &filePath) const override;
    void cleanupOldRecords(int keepCount = 1000) override;
    
    int actionCount() const override;
    void setEnabled(bool enabled) override;
    bool isEnabled() const override;
    
    /**
     * @brief Установить менеджеры
     */
    void setLockManager(LockManager *lockManager);
    void setResourceManager(ResourceManager *resourceManager);
    void setLogger(ILogger *logger);
    
    /**
     * @brief Получить путь к директории для отчетов
     */
    QString getReportsDirectory() const;
    
    /**
     * @brief Автоматически сгенерировать и сохранить отчет при ошибке
     * @param errorId ID ошибки
     * @return Путь к сохраненному файлу отчета
     */
    QString autoGenerateErrorReport(qint64 errorId);
    
signals:
    void actionCountChanged();
    void enabledChanged();
    
private slots:
    void onCleanupTimer();
    void onSaveTimer();
    
private:
    /**
     * @brief Структура для хранения действия
     */
    struct ActionRecord {
        qint64 id;
        ActionType type;
        ActionSeverity severity;
        QString description;
        QVariantMap details;
        QDateTime timestamp;
        QStringList stackTrace;
        QString contextInfo;  // Дополнительная информация о контексте
    };
    
    /**
     * @brief Вспомогательный метод для получения мьютекса
     */
    QMutex* getMutex() const;
    
    /**
     * @brief Получить стек вызовов
     * @param skipFrames Количество кадров для пропуска
     * @return Список строк стека вызовов
     */
    QStringList getStackTrace(int skipFrames = 2) const;
    
    /**
     * @brief Получить информацию о контексте выполнения
     * @return Карта с информацией о контексте
     */
    QVariantMap getContextInfo() const;
    
    /**
     * @brief Сохранить действия на диск
     */
    void saveActionsToDisk();
    
    /**
     * @brief Загрузить действия с диска
     */
    void loadActionsFromDisk();
    
    /**
     * @brief Преобразовать ActionRecord в QVariantMap
     */
    QVariantMap actionRecordToMap(const ActionRecord &record) const;
    
    /**
     * @brief Создать JSON отчет
     */
    QString createJsonReport(const QList<ActionRecord> &actions, 
                            const QVariantMap &metadata) const;
    
    QList<ActionRecord> m_actions;
    qint64 m_nextActionId = 1;
    bool m_enabled = true;
    
    QPointer<LockManager> m_lockManager;
    QPointer<ResourceManager> m_resourceManager;
    QPointer<ILogger> m_logger;
    
    mutable QMutex m_mutex;
    mutable QMutex *m_cachedMutex = nullptr;
    
    QTimer *m_cleanupTimer;
    QTimer *m_saveTimer;
    
    QString m_reportsDirectory;
    QString m_actionsFilePath;
    
    // Константы вынесены в Constants.h
};

#endif // USERACTIONTRACKER_H

