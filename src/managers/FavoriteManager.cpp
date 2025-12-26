#include "FavoriteManager.h"
#include "LockManager.h"
#include "ResourceManager.h"
#include "../core/Logger.h"
#include <QSettings>
#include <QMutexLocker>

FavoriteManager::FavoriteManager(QObject *parent)
    : IFavoriteManager(parent)
    , m_saveTimer(new QTimer(this))
{
    loadFavorites();
    
    // Настроить debounce таймер для отложенного сохранения
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(1000);  // 1 секунда задержка
    connect(m_saveTimer, &QTimer::timeout, this, &FavoriteManager::saveFavorites);
}

void FavoriteManager::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
    m_cachedMutex = nullptr;  // Сбросить кэш при изменении
}

void FavoriteManager::setResourceManager(ResourceManager *resourceManager)
{
    m_resourceManager = resourceManager;
}

QMutex* FavoriteManager::getMutex() const
{
    if (m_lockManager) {
        if (!m_cachedMutex) {
            m_cachedMutex = m_lockManager->getMutex("favorites");
        }
        return m_cachedMutex;
    }
    return const_cast<QMutex*>(&m_mutex);
}

void FavoriteManager::toggleFavorite(const QString &imageId)
{
    if (imageId.isEmpty()) {
        return;
    }
    
    QMutexLocker locker(getMutex());
    bool nowFavorite = false;
    
    if (m_favorites.contains(imageId)) {
        m_favorites.remove(imageId);
        nowFavorite = false;
    } else {
        m_favorites.insert(imageId);
        nowFavorite = true;
    }
    locker.unlock();
    
    // Логирование операции
    LOG_DEBUG(Logger::CATEGORY_GENERAL, 
        QString("Favorite %1: %2").arg(nowFavorite ? "added" : "removed", imageId));
    
    // Отложенное сохранение с debounce
    scheduleSave();
    
    emit favoriteToggled(imageId, nowFavorite);
    emit countChanged();
}

bool FavoriteManager::isFavorite(const QString &imageId) const
{
    QMutexLocker locker(getMutex());
    return m_favorites.contains(imageId);
}

QStringList FavoriteManager::getFavoriteIds() const
{
    QMutexLocker locker(getMutex());
    return m_favorites.values();
}

int FavoriteManager::count() const
{
    QMutexLocker locker(getMutex());
    return m_favorites.size();
}

void FavoriteManager::loadFavorites()
{
    QSettings settings;
    QStringList favList = settings.value("favorites").toStringList();
    
    QMutexLocker locker(getMutex());
    m_favorites = QSet<QString>(favList.begin(), favList.end());
}

void FavoriteManager::saveFavorites()
{
    QMutexLocker locker(getMutex());
    QSet<QString> favoritesCopy = m_favorites;
    locker.unlock();
    
    // Сохранить в фоновом потоке для избежания блокировки UI
    if (m_resourceManager) {
        m_resourceManager->runInBackground([favoritesCopy]() {
            QSettings settings;
            settings.setValue("favorites", QStringList(favoritesCopy.begin(), favoritesCopy.end()));
        });
    } else {
        QSettings settings;
        settings.setValue("favorites", QStringList(favoritesCopy.begin(), favoritesCopy.end()));
    }
}

void FavoriteManager::scheduleSave()
{
    // Перезапустить таймер (debounce)
    if (m_saveTimer) {
        m_saveTimer->stop();
        m_saveTimer->start();
    }
}

