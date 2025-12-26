#ifndef SERVICELOCATOR_H
#define SERVICELOCATOR_H

#include <QObject>
#include <QPointer>

// Forward declarations
class LockManager;
class CacheManager;
class ResourceManager;
class ImageManager;
class ImageDownloader;
class ApiManager;
class SettingsManager;
class FavoriteManager;
class HistoryManager;
class UserActionTracker;
class CrashHandler;
class ProgressManager;
class NotificationManager;

/**
 * @brief Service Locator для централизованного управления зависимостями
 * 
 * Паттерн Service Locator позволяет:
 * - Устранить жесткую связанность между компонентами
 * - Упростить Dependency Injection
 * - Централизовать управление жизненным циклом сервисов
 * - Упростить тестирование (можно подменять сервисы)
 */
class ServiceLocator : public QObject
{
    Q_OBJECT
    
public:
    explicit ServiceLocator(QObject *parent = nullptr);
    ~ServiceLocator() override = default;
    
    // Регистрация сервисов
    void registerLockManager(LockManager *manager);
    void registerCacheManager(CacheManager *manager);
    void registerResourceManager(ResourceManager *manager);
    void registerImageManager(ImageManager *manager);
    void registerImageDownloader(ImageDownloader *downloader);
    void registerApiManager(ApiManager *manager);
    void registerSettingsManager(SettingsManager *manager);
    void registerFavoriteManager(FavoriteManager *manager);
    void registerHistoryManager(HistoryManager *manager);
    void registerUserActionTracker(UserActionTracker *tracker);
    void registerCrashHandler(CrashHandler *handler);
    void registerProgressManager(ProgressManager *manager);
    void registerNotificationManager(NotificationManager *manager);
    
    // Получение сервисов
    LockManager* lockManager() const { return m_lockManager; }
    CacheManager* cacheManager() const { return m_cacheManager; }
    ResourceManager* resourceManager() const { return m_resourceManager; }
    ImageManager* imageManager() const { return m_imageManager; }
    ImageDownloader* imageDownloader() const { return m_imageDownloader; }
    ApiManager* apiManager() const { return m_apiManager; }
    SettingsManager* settingsManager() const { return m_settingsManager; }
    FavoriteManager* favoriteManager() const { return m_favoriteManager; }
    HistoryManager* historyManager() const { return m_historyManager; }
    UserActionTracker* userActionTracker() const { return m_userActionTracker; }
    CrashHandler* crashHandler() const { return m_crashHandler; }
    ProgressManager* progressManager() const { return m_progressManager; }
    NotificationManager* notificationManager() const { return m_notificationManager; }
    
    // Инициализация всех зависимостей после регистрации всех сервисов
    void initializeDependencies();
    
signals:
    void servicesInitialized();
    
private:
    QPointer<LockManager> m_lockManager;
    QPointer<CacheManager> m_cacheManager;
    QPointer<ResourceManager> m_resourceManager;
    QPointer<ImageManager> m_imageManager;
    QPointer<ImageDownloader> m_imageDownloader;
    QPointer<ApiManager> m_apiManager;
    QPointer<SettingsManager> m_settingsManager;
    QPointer<FavoriteManager> m_favoriteManager;
    QPointer<HistoryManager> m_historyManager;
    QPointer<UserActionTracker> m_userActionTracker;
    QPointer<CrashHandler> m_crashHandler;
    QPointer<ProgressManager> m_progressManager;
    QPointer<NotificationManager> m_notificationManager;
};

#endif // SERVICELOCATOR_H

