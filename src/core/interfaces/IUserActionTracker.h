#ifndef IUSERACTIONTRACKER_H
#define IUSERACTIONTRACKER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QDateTime>

/**
 * @brief Интерфейс для отслеживания действий пользователя
 * 
 * Определяет контракт для записи действий пользователя в интерфейсе.
 * Позволяет легко подменять реализацию для тестирования.
 */
class IUserActionTracker : public QObject
{
    Q_OBJECT
    
public:
    /**
     * @brief Типы действий пользователя
     */
    enum ActionType {
        PageNavigation,      // Переход между страницами
        ImageView,          // Просмотр изображения
        ImageDownload,      // Загрузка изображения
        FavoriteToggle,     // Добавление/удаление из избранного
        HistoryAdd,         // Добавление в историю
        SettingsChange,     // Изменение настроек
        ApiRequest,         // Запрос к API
        Search,             // Поиск
        FilterChange,       // Изменение фильтров
        Error,              // Ошибка
        Crash,              // Аварийное завершение
        Hang                // Зависание
    };
    Q_ENUM(ActionType)
    
    /**
     * @brief Уровень важности действия
     */
    enum ActionSeverity {
        Low = 0,            // Низкая важность
        Normal = 1,         // Обычная важность
        High = 2,           // Высокая важность
        Critical = 3        // Критическая важность
    };
    Q_ENUM(ActionSeverity)
    
    explicit IUserActionTracker(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~IUserActionTracker() = default;
    
    /**
     * @brief Записать действие пользователя
     * @param type Тип действия
     * @param description Описание действия
     * @param details Дополнительные детали (ключ-значение)
     * @param severity Уровень важности
     * @return ID записанного действия
     */
    virtual qint64 recordAction(ActionType type, const QString &description, 
                                const QVariantMap &details = QVariantMap(),
                                ActionSeverity severity = Normal) = 0;
    
    /**
     * @brief Записать действие с автоматическим определением контекста
     * @param description Описание действия
     * @param details Дополнительные детали
     * @param severity Уровень важности
     * @return ID записанного действия
     */
    virtual qint64 recordUserAction(const QString &description, 
                                    const QVariantMap &details = QVariantMap(),
                                    ActionSeverity severity = Normal) = 0;
    
    /**
     * @brief Записать ошибку
     * @param errorMessage Сообщение об ошибке
     * @param errorCode Код ошибки (опционально)
     * @param stackTrace Стек вызовов (опционально)
     * @param context Контекст ошибки
     * @return ID записанной ошибки
     */
    virtual qint64 recordError(const QString &errorMessage, 
                               const QString &errorCode = QString(),
                               const QStringList &stackTrace = QStringList(),
                               const QVariantMap &context = QVariantMap()) = 0;
    
    /**
     * @brief Записать аварийное завершение
     * @param crashReason Причина аварийного завершения
     * @param stackTrace Стек вызовов
     * @param context Контекст аварийного завершения
     * @return ID записанного события
     */
    virtual qint64 recordCrash(const QString &crashReason,
                               const QStringList &stackTrace = QStringList(),
                               const QVariantMap &context = QVariantMap()) = 0;
    
    /**
     * @brief Записать зависание
     * @param hangDuration Длительность зависания в миллисекундах
     * @param context Контекст зависания
     * @return ID записанного события
     */
    virtual qint64 recordHang(qint64 hangDuration,
                              const QVariantMap &context = QVariantMap()) = 0;
    
    /**
     * @brief Получить последние N действий
     * @param count Количество действий
     * @return Список последних действий
     */
    virtual QList<QVariantMap> getRecentActions(int count = 100) const = 0;
    
    /**
     * @brief Получить действия за период времени
     * @param startTime Начало периода
     * @param endTime Конец периода
     * @return Список действий за период
     */
    virtual QList<QVariantMap> getActionsInPeriod(const QDateTime &startTime, 
                                                   const QDateTime &endTime) const = 0;
    
    /**
     * @brief Получить действия определенного типа
     * @param type Тип действия
     * @param count Максимальное количество
     * @return Список действий
     */
    virtual QList<QVariantMap> getActionsByType(ActionType type, int count = 100) const = 0;
    
    /**
     * @brief Сгенерировать отчет об ошибке
     * @param errorId ID ошибки
     * @param includeActions Включить последние действия
     * @param actionCount Количество последних действий для включения
     * @return Отчет в формате JSON
     */
    virtual QString generateErrorReport(qint64 errorId, 
                                       bool includeActions = true,
                                       int actionCount = 50) const = 0;
    
    /**
     * @brief Сгенерировать полный отчет о последних действиях
     * @param actionCount Количество действий
     * @return Отчет в формате JSON
     */
    virtual QString generateFullReport(int actionCount = 100) const = 0;
    
    /**
     * @brief Сохранить отчет в файл
     * @param report Отчет для сохранения
     * @param filePath Путь к файлу
     * @return true если успешно сохранено
     */
    virtual bool saveReportToFile(const QString &report, const QString &filePath) const = 0;
    
    /**
     * @brief Очистить старые записи
     * @param keepCount Количество записей для сохранения
     */
    virtual void cleanupOldRecords(int keepCount = 1000) = 0;
    
    /**
     * @brief Получить количество записанных действий
     */
    virtual int actionCount() const = 0;
    
    /**
     * @brief Включить/выключить отслеживание
     * @param enabled true для включения
     */
    virtual void setEnabled(bool enabled) = 0;
    
    /**
     * @brief Проверить, включено ли отслеживание
     */
    virtual bool isEnabled() const = 0;
    
signals:
    /**
     * @brief Сигнал о новом действии
     * @param actionId ID действия
     * @param type Тип действия
     */
    void actionRecorded(qint64 actionId, ActionType type);
    
    /**
     * @brief Сигнал об ошибке
     * @param errorId ID ошибки
     * @param errorMessage Сообщение об ошибке
     */
    void errorRecorded(qint64 errorId, const QString &errorMessage);
    
    /**
     * @brief Сигнал об аварийном завершении
     * @param crashId ID аварийного завершения
     * @param crashReason Причина
     */
    void crashRecorded(qint64 crashId, const QString &crashReason);
};

#endif // IUSERACTIONTRACKER_H

