#ifndef IHISTORYMANAGER_H
#define IHISTORYMANAGER_H

#include <QObject>
#include <QString>
#include <QStringList>

/**
 * @brief Интерфейс для менеджера истории
 * 
 * Определяет контракт для работы с историей просмотра изображений.
 * Позволяет легко подменять реализацию для тестирования.
 */
class IHistoryManager : public QObject
{
    Q_OBJECT
    
public:
    explicit IHistoryManager(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~IHistoryManager() = default;
    
    // Свойства
    virtual int count() const = 0;
    
    // Управление историей
    virtual void addToHistory(const QString &imageId) = 0;
    virtual QStringList getHistoryIds() const = 0;
    virtual void clearHistory() = 0;
    
signals:
    void historyChanged();
    void countChanged();
};

#endif // IHISTORYMANAGER_H

