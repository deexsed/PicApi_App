#ifndef CRASHHANDLER_H
#define CRASHHANDLER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QPointer>
#include <QSysInfo>

class IUserActionTracker;
class ILogger;

/**
 * @brief Обработчик аварийных завершений и зависаний
 * 
 * Отвечает за:
 * - Перехват сигналов аварийного завершения (SIGSEGV, SIGABRT и т.д.)
 * - Обнаружение зависаний приложения
 * - Генерацию отчетов при аварийных завершениях
 * - Сохранение состояния перед завершением
 */
class CrashHandler : public QObject
{
    Q_OBJECT
    
public:
    /**
     * @brief Конструктор
     * @param parent Родительский объект
     */
    explicit CrashHandler(QObject *parent = nullptr);
    ~CrashHandler() override;
    
    /**
     * @brief Установить UserActionTracker
     * @param tracker Указатель на UserActionTracker
     */
    void setUserActionTracker(IUserActionTracker *tracker);
    
    /**
     * @brief Установить Logger
     * @param logger Указатель на Logger
     */
    void setLogger(ILogger *logger);
    
    /**
     * @brief Инициализировать обработчик аварийных завершений
     * @return true если успешно инициализирован
     */
    bool initialize();
    
    /**
     * @brief Включить/выключить обнаружение зависаний
     * @param enabled true для включения
     */
    void setHangDetectionEnabled(bool enabled);
    
    /**
     * @brief Проверить, включено ли обнаружение зависаний
     */
    bool isHangDetectionEnabled() const;
    
    /**
     * @brief Установить интервал проверки зависаний
     * @param intervalMs Интервал в миллисекундах
     */
    void setHangDetectionInterval(int intervalMs);
    
    /**
     * @brief Отметить активность приложения (для обнаружения зависаний)
     */
    void markActivity();
    
signals:
    /**
     * @brief Сигнал об обнаружении зависания
     * @param duration Длительность зависания в миллисекундах
     */
    void hangDetected(qint64 duration);
    
    /**
     * @brief Сигнал об аварийном завершении
     * @param signal Номер сигнала
     */
    void crashDetected(int signal);

private slots:
    void onHangDetectionTimer();
    void onWatchdogTimer();

private:
    /**
     * @brief Обработчик сигналов аварийного завершения
     * @param signal Номер сигнала
     */
    static void crashSignalHandler(int signal);
    
    /**
     * @brief Получить стек вызовов
     * @return Список строк стека вызовов
     */
    QStringList getStackTrace() const;
    
    /**
     * @brief Создать отчет об аварийном завершении
     * @param signal Номер сигнала
     * @param stackTrace Стек вызовов
     */
    void generateCrashReport(int signal, const QStringList &stackTrace);
    
    QPointer<IUserActionTracker> m_userActionTracker;
    QPointer<ILogger> m_logger;
    
    QTimer *m_hangDetectionTimer;
    QTimer *m_watchdogTimer;
    
    qint64 m_lastActivityTime;
    bool m_hangDetectionEnabled;
    int m_hangDetectionInterval;
    
    static CrashHandler* s_instance;
};

#endif // CRASHHANDLER_H

