#ifndef FAVORITEMANAGER_H
#define FAVORITEMANAGER_H

#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QMutex>
#include <QPointer>
#include <QTimer>
#include "../core/interfaces/IFavoriteManager.h"

class LockManager;
class ResourceManager;

/**
 * @brief Менеджер для управления избранными изображениями
 * 
 * Отвечает за:
 * - Добавление/удаление изображений из избранного
 * - Сохранение/загрузку избранного из настроек
 * - Предоставление списка избранных изображений
 */
class FavoriteManager : public IFavoriteManager
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    
public:
    explicit FavoriteManager(QObject *parent = nullptr);
    ~FavoriteManager() override = default;
    
    // Установить менеджеры
    void setLockManager(LockManager *lockManager);
    void setResourceManager(ResourceManager *resourceManager);
    
    // Управление избранным
    Q_INVOKABLE void toggleFavorite(const QString &imageId) override;
    Q_INVOKABLE bool isFavorite(const QString &imageId) const override;
    Q_INVOKABLE QStringList getFavoriteIds() const override;
    int count() const override;
    
    // Загрузка/сохранение
    void loadFavorites();
    void saveFavorites();
    
signals:
    void favoriteToggled(const QString &imageId, bool isFavorite);
    void countChanged();
    
private:
    QMutex* getMutex() const;
    void scheduleSave();  // Отложенное сохранение с debounce
    
    QPointer<LockManager> m_lockManager;
    QPointer<ResourceManager> m_resourceManager;
    QSet<QString> m_favorites;
    
    // Debounce таймер для отложенного сохранения
    QTimer *m_saveTimer = nullptr;
    
    // Внутренний мьютекс (fallback если LockManager не установлен)
    mutable QMutex m_mutex;
    mutable QMutex *m_cachedMutex = nullptr;
};

#endif // FAVORITEMANAGER_H

