#ifndef PROGRESSMANAGER_H
#define PROGRESSMANAGER_H

#include <QObject>
#include <QString>
#include <QMutex>
#include <QPointer>
#include <QMap>
#include "../managers/LockManager.h"

/**
 * @brief Менеджер для отслеживания прогресса долгих операций
 * 
 * Предоставляет централизованный способ отслеживания и отображения
 * прогресса операций, таких как:
 * - Очистка кэша
 * - Загрузка больших объемов данных
 * - Обработка изображений
 */
class ProgressManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString currentOperation READ currentOperation NOTIFY currentOperationChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(bool isActive READ isActive NOTIFY isActiveChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    
public:
    explicit ProgressManager(QObject *parent = nullptr);
    ~ProgressManager() override = default;
    
    /**
     * @brief Установить менеджер блокировок
     * @param lockManager Указатель на LockManager
     */
    void setLockManager(LockManager *lockManager);
    
    /**
     * @brief Начать отслеживание операции
     * @param operationId Уникальный идентификатор операции
     * @param operationName Название операции (для отображения)
     * @param totalSteps Общее количество шагов (0 = неопределенный прогресс)
     */
    Q_INVOKABLE void startOperation(const QString &operationId, const QString &operationName, int totalSteps = 0);
    
    /**
     * @brief Обновить прогресс операции
     * @param operationId Идентификатор операции
     * @param currentStep Текущий шаг
     * @param statusText Дополнительный текст статуса (опционально)
     */
    Q_INVOKABLE void updateProgress(const QString &operationId, int currentStep, const QString &statusText = QString());
    
    /**
     * @brief Обновить прогресс операции (в процентах)
     * @param operationId Идентификатор операции
     * @param percent Прогресс в процентах (0.0 - 100.0)
     * @param statusText Дополнительный текст статуса (опционально)
     */
    Q_INVOKABLE void updateProgressPercent(const QString &operationId, double percent, const QString &statusText = QString());
    
    /**
     * @brief Завершить операцию
     * @param operationId Идентификатор операции
     * @param success Успешно ли завершена операция
     * @param message Сообщение о результате (опционально)
     */
    Q_INVOKABLE void finishOperation(const QString &operationId, bool success = true, const QString &message = QString());
    
    /**
     * @brief Отменить операцию
     * @param operationId Идентификатор операции
     */
    Q_INVOKABLE void cancelOperation(const QString &operationId);
    
    /**
     * @brief Получить текущую активную операцию
     * @return Идентификатор текущей операции или пустая строка
     */
    QString currentOperation() const;
    
    /**
     * @brief Получить текущий прогресс (0.0 - 100.0)
     * @return Прогресс в процентах
     */
    double progress() const;
    
    /**
     * @brief Проверить, активна ли какая-либо операция
     * @return true если есть активная операция
     */
    bool isActive() const;
    
    /**
     * @brief Получить текст статуса текущей операции
     * @return Текст статуса
     */
    QString statusText() const;
    
signals:
    void currentOperationChanged();
    void progressChanged();
    void isActiveChanged();
    void statusTextChanged();
    void operationStarted(const QString &operationId, const QString &operationName);
    void operationFinished(const QString &operationId, bool success, const QString &message);
    void operationCancelled(const QString &operationId);
    
private:
    /**
     * @brief Структура для хранения информации об операции
     */
    struct OperationInfo {
        QString operationId;
        QString operationName;
        int totalSteps;
        int currentStep;
        double progressPercent;
        QString statusText;
        bool isActive;
    };
    
    /**
     * @brief Получить мьютекс через LockManager
     * @return Указатель на мьютекс
     */
    QMutex* getMutex() const;
    
    /**
     * @brief Обновить текущую активную операцию
     */
    void updateCurrentOperation();
    
    QPointer<LockManager> m_lockManager;
    mutable QMutex m_mutex;
    
    QMap<QString, OperationInfo> m_operations;
    QString m_currentOperationId;
    double m_currentProgress;
    bool m_isActive;
    QString m_statusText;
};

#endif // PROGRESSMANAGER_H

