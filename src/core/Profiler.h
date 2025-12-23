#ifndef PROFILER_H
#define PROFILER_H

#include <QElapsedTimer>
#include <QString>
#include "Logger.h"
#include "interfaces/IProfiler.h"

/**
 * @brief RAII класс для профилирования времени выполнения операций
 * 
 * Автоматически измеряет время выполнения блока кода и логирует результат.
 * Использует RAII для автоматического завершения измерения при выходе из области видимости.
 */
class Profiler
{
public:
    /**
     * @brief Конструктор - начинает измерение времени
     * @param operationName Название операции для логирования
     * @param category Категория для логирования (из Logger::CATEGORY_*)
     * @param logLevel Уровень логирования (по умолчанию Debug)
     */
    explicit Profiler(const QString &operationName, 
                     const QString &category = Logger::CATEGORY_GENERAL,
                     ILogger::LogLevel logLevel = ILogger::Debug);
    
    /**
     * @brief Деструктор - завершает измерение и логирует результат
     */
    ~Profiler();
    
    /**
     * @brief Отменить профилирование (не логировать результат)
     */
    void cancel();
    
    /**
     * @brief Получить прошедшее время в миллисекундах
     */
    qint64 elapsedMs() const;
    
    // Запретить копирование и перемещение
    Profiler(const Profiler&) = delete;
    Profiler& operator=(const Profiler&) = delete;
    Profiler(Profiler&&) = delete;
    Profiler& operator=(Profiler&&) = delete;

private:
    QString m_operationName;
    QString m_category;
    ILogger::LogLevel m_logLevel;
    QElapsedTimer m_timer;
    bool m_cancelled;
};

// Вспомогательные макросы для создания уникальных имен переменных
#define PROFILE_CONCAT(a, b) PROFILE_CONCAT_INNER(a, b)
#define PROFILE_CONCAT_INNER(a, b) a##b
#define PROFILE_UNIQUE_NAME(base) PROFILE_CONCAT(base, __LINE__)

/**
 * @brief Макрос для быстрого создания профилера
 * 
 * Пример использования:
 * @code
 * void someFunction() {
 *     PROFILE_OPERATION("Image download", Logger::CATEGORY_IMAGE);
 *     // ... код операции ...
 * } // Автоматически залогирует время выполнения
 * @endcode
 * 
 * ВАЖНО: Использует уникальные имена переменных на основе номера строки для поддержки вложенных вызовов.
 */
#define PROFILE_OPERATION(operationName, category) \
    Profiler PROFILE_UNIQUE_NAME(_profiler_)(operationName, category, ILogger::Debug)

/**
 * @brief Макрос для профилирования с уровнем Info
 */
#define PROFILE_OPERATION_INFO(operationName, category) \
    Profiler PROFILE_UNIQUE_NAME(_profiler_info_)(operationName, category, ILogger::Info)

/**
 * @brief Макрос для профилирования с уровнем Warning (для медленных операций)
 */
#define PROFILE_OPERATION_WARNING(operationName, category) \
    Profiler PROFILE_UNIQUE_NAME(_profiler_warn_)(operationName, category, ILogger::Warning)

#endif // PROFILER_H

