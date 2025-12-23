#ifndef IPROFILER_H
#define IPROFILER_H

#include <QObject>
#include <QString>

/**
 * @brief Интерфейс для системы профилирования
 * 
 * Определяет контракт для измерения времени выполнения операций.
 * Позволяет легко подменять реализацию для тестирования.
 */
class IProfiler
{
public:
    explicit IProfiler() = default;
    virtual ~IProfiler() = default;
    
    /**
     * @brief Начать измерение времени выполнения операции
     * @param operationName Название операции
     * @param category Категория операции (для логирования)
     * @return Идентификатор измерения (для завершения)
     */
    virtual qint64 startMeasurement(const QString &operationName, const QString &category) = 0;
    
    /**
     * @brief Завершить измерение и получить результат
     * @param measurementId Идентификатор измерения
     * @return Время выполнения в миллисекундах
     */
    virtual qint64 endMeasurement(qint64 measurementId) = 0;
    
    /**
     * @brief Получить текущее время выполнения (без завершения измерения)
     * @param measurementId Идентификатор измерения
     * @return Время выполнения в миллисекундах
     */
    virtual qint64 elapsedMs(qint64 measurementId) const = 0;
    
    /**
     * @brief Отменить измерение (не логировать результат)
     * @param measurementId Идентификатор измерения
     */
    virtual void cancelMeasurement(qint64 measurementId) = 0;
    
    /**
     * @brief Проверить, активно ли измерение
     * @param measurementId Идентификатор измерения
     * @return true если измерение активно
     */
    virtual bool isMeasurementActive(qint64 measurementId) const = 0;
};

#endif // IPROFILER_H

