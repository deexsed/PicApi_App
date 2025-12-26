#include "ServiceLocator.h"
#include "../managers/LockManager.h"
#include "../managers/CacheManager.h"
#include "../managers/ResourceManager.h"
#include "../managers/ImageManager.h"
#include "../managers/ImageDownloader.h"
#include "../managers/ApiManager.h"
#include "../managers/SettingsManager.h"
#include "../managers/FavoriteManager.h"
#include "../managers/HistoryManager.h"
#include "UserActionTracker.h"
#include "CrashHandler.h"
#include "ProgressManager.h"
#include "NotificationManager.h"
#include "Logger.h"

ServiceLocator::ServiceLocator(QObject *parent)
    : QObject(parent)
{
}

void ServiceLocator::registerLockManager(LockManager *manager)
{
    m_lockManager = manager;
}

void ServiceLocator::registerCacheManager(CacheManager *manager)
{
    m_cacheManager = manager;
}

void ServiceLocator::registerResourceManager(ResourceManager *manager)
{
    m_resourceManager = manager;
}

void ServiceLocator::registerImageManager(ImageManager *manager)
{
    m_imageManager = manager;
}

void ServiceLocator::registerImageDownloader(ImageDownloader *downloader)
{
    m_imageDownloader = downloader;
}

void ServiceLocator::registerApiManager(ApiManager *manager)
{
    m_apiManager = manager;
}

void ServiceLocator::registerSettingsManager(SettingsManager *manager)
{
    m_settingsManager = manager;
}

void ServiceLocator::registerFavoriteManager(FavoriteManager *manager)
{
    m_favoriteManager = manager;
}

void ServiceLocator::registerHistoryManager(HistoryManager *manager)
{
    m_historyManager = manager;
}

void ServiceLocator::registerUserActionTracker(UserActionTracker *tracker)
{
    m_userActionTracker = tracker;
}

void ServiceLocator::registerCrashHandler(CrashHandler *handler)
{
    m_crashHandler = handler;
}

void ServiceLocator::registerProgressManager(ProgressManager *manager)
{
    m_progressManager = manager;
}

void ServiceLocator::registerNotificationManager(NotificationManager *manager)
{
    m_notificationManager = manager;
}

void ServiceLocator::initializeDependencies()
{
    if (!m_lockManager) {
        LOG_WARNING(Logger::CATEGORY_GENERAL, "ServiceLocator: LockManager not registered");
        return;
    }
    
    // Инициализация зависимостей в правильном порядке
    
    // 1. CacheManager требует LockManager, ResourceManager и ProgressManager
    if (m_cacheManager) {
        if (m_lockManager) {
            m_cacheManager->setLockManager(m_lockManager);
        }
        if (m_resourceManager) {
            m_cacheManager->setResourceManager(m_resourceManager);
        }
        if (m_progressManager) {
            m_cacheManager->setProgressManager(m_progressManager);
        }
    }
    
    // 2. ResourceManager требует LockManager
    if (m_resourceManager && m_lockManager) {
        m_resourceManager->setLockManager(m_lockManager);
    }
    
    // 3. ApiManager требует ResourceManager
    if (m_apiManager && m_resourceManager) {
        m_apiManager->setResourceManager(m_resourceManager);
    }
    
    // 4. FavoriteManager требует LockManager и ResourceManager
    if (m_favoriteManager) {
        if (m_lockManager) {
            m_favoriteManager->setLockManager(m_lockManager);
        }
        if (m_resourceManager) {
            m_favoriteManager->setResourceManager(m_resourceManager);
        }
    }
    
    // 5. HistoryManager требует LockManager, ResourceManager и ImageManager
    if (m_historyManager) {
        if (m_lockManager) {
            m_historyManager->setLockManager(m_lockManager);
        }
        if (m_resourceManager) {
            m_historyManager->setResourceManager(m_resourceManager);
        }
        if (m_imageManager) {
            m_historyManager->setImageManager(m_imageManager);
        }
    }
    
    // 6. ImageDownloader требует CacheManager, LockManager и ResourceManager
    if (m_imageDownloader) {
        if (m_cacheManager) {
            m_imageDownloader->setCacheManager(m_cacheManager);
        }
        if (m_lockManager) {
            m_imageDownloader->setLockManager(m_lockManager);
        }
        if (m_resourceManager) {
            m_imageDownloader->setResourceManager(m_resourceManager);
        }
    }
    
    // 7. ImageManager требует CacheManager, LockManager, ResourceManager, FavoriteManager, HistoryManager и ImageDownloader
    if (m_imageManager) {
        if (m_cacheManager) {
            m_imageManager->setCacheManager(m_cacheManager);
        }
        if (m_lockManager) {
            m_imageManager->setLockManager(m_lockManager);
        }
        if (m_resourceManager) {
            m_imageManager->setResourceManager(m_resourceManager);
        }
        if (m_favoriteManager) {
            m_imageManager->setFavoriteManager(m_favoriteManager);
        }
        if (m_historyManager) {
            m_imageManager->setHistoryManager(m_historyManager);
        }
        if (m_imageDownloader) {
            m_imageManager->setImageDownloader(m_imageDownloader);
        }
    }
    
    // 8. ResourceManager регистрирует компоненты для мониторинга
    if (m_resourceManager) {
        if (m_imageManager) {
            m_resourceManager->registerImageManager(m_imageManager);
        }
        if (m_cacheManager) {
            m_resourceManager->registerCacheManager(m_cacheManager);
        }
    }
    
    // 9. UserActionTracker требует LockManager, ResourceManager и Logger
    if (m_userActionTracker) {
        if (m_lockManager) {
            m_userActionTracker->setLockManager(m_lockManager);
        }
        if (m_resourceManager) {
            m_userActionTracker->setResourceManager(m_resourceManager);
        }
        if (Logger::instance()) {
            m_userActionTracker->setLogger(Logger::instance());
        }
    }
    
    // 10. CrashHandler требует UserActionTracker и Logger
    if (m_crashHandler) {
        if (m_userActionTracker) {
            m_crashHandler->setUserActionTracker(m_userActionTracker);
        }
        if (Logger::instance()) {
            m_crashHandler->setLogger(Logger::instance());
        }
        m_crashHandler->initialize();
    }
    
    // 11. ProgressManager требует LockManager
    if (m_progressManager && m_lockManager) {
        m_progressManager->setLockManager(m_lockManager);
    }
    
    emit servicesInitialized();
}

