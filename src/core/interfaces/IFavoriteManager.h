#ifndef IFAVORITEMANAGER_H
#define IFAVORITEMANAGER_H

#include <QObject>
#include <QString>
#include <QStringList>

/**
 * @brief Интерфейс для менеджера избранного
 * 
 * Определяет контракт для работы с избранными изображениями.
 * Позволяет легко подменять реализацию для тестирования.
 */
class IFavoriteManager : public QObject
{
    Q_OBJECT
    
public:
    explicit IFavoriteManager(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~IFavoriteManager() = default;
    
    // Свойства
    virtual int count() const = 0;
    
    // Управление избранным
    virtual void toggleFavorite(const QString &imageId) = 0;
    virtual bool isFavorite(const QString &imageId) const = 0;
    virtual QStringList getFavoriteIds() const = 0;
    
signals:
    void favoriteToggled(const QString &imageId, bool isFavorite);
    void countChanged();
};

#endif // IFAVORITEMANAGER_H

