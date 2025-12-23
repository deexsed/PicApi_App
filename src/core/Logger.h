#ifndef LOGGER_H
#define LOGGER_H

#include "interfaces/ILogger.h"
#include <QLoggingCategory>
#include <QMap>
#include <QMutex>
#include <QFile>

/**
 * @brief Реализация системы логирования с использованием QLoggingCategory
 * 
 * Поддерживает:
 * - Уровни логирования (Debug, Info, Warning, Error, Critical, Production)
 * - Категории логирования для разных компонентов
 * - Настройку минимального уровня логирования
 * - Включение/выключение категорий
 */
class Logger : public ILogger
{
    Q_OBJECT
    
public:
    explicit Logger(QObject *parent = nullptr);
    ~Logger() override;
    
    // Реализация интерфейса ILogger
    void log(LogLevel level, const QString &category, const QString &message) override;
    void debug(const QString &category, const QString &message) override;
    void info(const QString &category, const QString &message) override;
    void warning(const QString &category, const QString &message) override;
    void error(const QString &category, const QString &message) override;
    void critical(const QString &category, const QString &message) override;
    void production(const QString &category, const QString &message) override;
    
    void setMinimumLevel(LogLevel level) override;
    LogLevel minimumLevel() const override;
    
    void setCategoryEnabled(const QString &category, bool enabled) override;
    bool isCategoryEnabled(const QString &category) const override;
    
    /**
     * @brief Получить QLoggingCategory для категории (для прямого использования)
     */
    QLoggingCategory* getCategory(const QString &category);
    
    /**
     * @brief Статический метод для получения глобального экземпляра логгера
     */
    static Logger* instance();
    
    /**
     * @brief Установить глобальный экземпляр логгера
     */
    static void setInstance(Logger *logger);
    
    /**
     * @brief Включить запись логов в файл
     * @param filePath Путь к файлу логов (если пустой, запись в файл отключается)
     * @return true если файл успешно открыт, false в случае ошибки
     */
    bool setLogFile(const QString &filePath);
    
    /**
     * @brief Получить путь к файлу логов
     * @return Путь к файлу или пустая строка, если запись в файл отключена
     */
    QString logFile() const;
    
    /**
     * @brief Установить формат сообщений Qt (через qSetMessagePattern)
     * @param pattern Паттерн форматирования (если пустой, используется формат по умолчанию)
     */
    static void setMessagePattern(const QString &pattern = QString());
    
    // Предопределенные категории логирования (публичные константы)
    static const QString CATEGORY_CACHE;
    static const QString CATEGORY_IMAGE;
    static const QString CATEGORY_API;
    static const QString CATEGORY_LOCK;
    static const QString CATEGORY_RESOURCE;
    static const QString CATEGORY_SETTINGS;
    static const QString CATEGORY_NETWORK;
    static const QString CATEGORY_DATABASE;
    static const QString CATEGORY_GENERAL;
    
private:
    /**
     * @brief Получить или создать QLoggingCategory для категории
     */
    QLoggingCategory* getOrCreateCategory(const QString &category);
    
    /**
     * @brief Проверить, должен ли уровень логироваться
     */
    bool shouldLog(LogLevel level) const;
    
    /**
     * @brief Преобразовать LogLevel в QtMsgType
     */
    QtMsgType levelToMsgType(LogLevel level) const;
    
    LogLevel m_minimumLevel;
    QMap<QString, QLoggingCategory*> m_categories;
    mutable QMutex m_mutex;
    QString m_logFilePath;
    QFile *m_logFile;
    
    static Logger* s_instance;
};

// Удобные макросы для логирования
#define LOG_DEBUG(category, message) \
    do { \
        if (Logger::instance()) { \
            Logger::instance()->debug(category, message); \
        } \
    } while(0)

#define LOG_INFO(category, message) \
    do { \
        if (Logger::instance()) { \
            Logger::instance()->info(category, message); \
        } \
    } while(0)

#define LOG_WARNING(category, message) \
    do { \
        if (Logger::instance()) { \
            Logger::instance()->warning(category, message); \
        } \
    } while(0)

#define LOG_ERROR(category, message) \
    do { \
        if (Logger::instance()) { \
            Logger::instance()->error(category, message); \
        } \
    } while(0)

#define LOG_CRITICAL(category, message) \
    do { \
        if (Logger::instance()) { \
            Logger::instance()->critical(category, message); \
        } \
    } while(0)

#define LOG_PRODUCTION(category, message) \
    do { \
        if (Logger::instance()) { \
            Logger::instance()->production(category, message); \
        } \
    } while(0)

#endif // LOGGER_H

