#ifndef ILOGGER_H
#define ILOGGER_H

#include <QObject>
#include <QString>
#include <QLoggingCategory>

/**
 * @brief Интерфейс для системы логирования
 * 
 * Определяет контракт для работы с логированием.
 * Позволяет легко подменять реализацию для тестирования.
 */
class ILogger : public QObject
{
    Q_OBJECT
    
public:
    /**
     * @brief Уровни логирования
     */
    enum LogLevel {
        Debug = 0,      // Отладочная информация
        Info = 1,       // Информационные сообщения
        Warning = 2,    // Предупреждения
        Error = 3,      // Ошибки
        Critical = 4,   // Критические ошибки
        Production = 5 // Production логи (только важные события)
    };
    Q_ENUM(LogLevel)
    
    explicit ILogger(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~ILogger() = default;
    
    /**
     * @brief Логирование с указанием уровня и категории
     * @param level Уровень логирования
     * @param category Категория лога (например, "CacheManager", "ImageManager")
     * @param message Сообщение для логирования
     */
    virtual void log(LogLevel level, const QString &category, const QString &message) = 0;
    
    /**
     * @brief Логирование отладочной информации
     */
    virtual void debug(const QString &category, const QString &message) = 0;
    
    /**
     * @brief Логирование информационного сообщения
     */
    virtual void info(const QString &category, const QString &message) = 0;
    
    /**
     * @brief Логирование предупреждения
     */
    virtual void warning(const QString &category, const QString &message) = 0;
    
    /**
     * @brief Логирование ошибки
     */
    virtual void error(const QString &category, const QString &message) = 0;
    
    /**
     * @brief Логирование критической ошибки
     */
    virtual void critical(const QString &category, const QString &message) = 0;
    
    /**
     * @brief Логирование для production (только важные события)
     */
    virtual void production(const QString &category, const QString &message) = 0;
    
    /**
     * @brief Установить минимальный уровень логирования
     * @param level Минимальный уровень (сообщения ниже этого уровня не будут логироваться)
     */
    virtual void setMinimumLevel(LogLevel level) = 0;
    
    /**
     * @brief Получить минимальный уровень логирования
     */
    virtual LogLevel minimumLevel() const = 0;
    
    /**
     * @brief Включить/выключить логирование для категории
     * @param category Категория
     * @param enabled true для включения, false для выключения
     */
    virtual void setCategoryEnabled(const QString &category, bool enabled) = 0;
    
    /**
     * @brief Проверить, включено ли логирование для категории
     */
    virtual bool isCategoryEnabled(const QString &category) const = 0;
};

#endif // ILOGGER_H

