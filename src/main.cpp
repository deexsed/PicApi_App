#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QtQml>
#include <QQuickStyle>
#include <QStandardPaths>
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
#include <QAccessibilityHints>
#include <QStyleHints>
#endif

#include "managers/ApiManager.h"
#include "managers/ImageManager.h"
#include "managers/ImageDownloader.h"
#include "managers/SettingsManager.h"
#include "managers/ResourceManager.h"
#include "managers/CacheManager.h"
#include "managers/LockManager.h"
#include "managers/FavoriteManager.h"
#include "managers/HistoryManager.h"
#include "core/ServiceLocator.h"
#include "core/JsonTranslator.h"
#include "core/Logger.h"
#include "core/UserActionTracker.h"
#include "core/CrashHandler.h"
#include "core/ProgressManager.h"
#include "core/NotificationManager.h"
#include "models/ApiModel.h"
#include "models/ImageModel.h"
#include "models/TagModel.h"
#include "providers/ImageProvider.h"
#include "providers/IconProvider.h"
#include "utils/WindowHelper.h"
#include "utils/NetworkAccessManagerFactory.h"

int main(int argc, char *argv[])
{
    Logger logger;
    QGuiApplication app(argc, argv);
    
    app.setOrganizationName("DeeTech");
    app.setOrganizationDomain("deetech.app");
    app.setApplicationName("PicAPI");
    app.setApplicationDisplayName(QStringLiteral("PicApi"));
    app.setApplicationVersion("1.0.0");
    app.setWindowIcon(QIcon(QStringLiteral(":/qt/qml/picapiApp/resources/picapi-icon.png")));
    
    QQuickStyle::setStyle("Basic");
    logger.openFile(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));

    SettingsManager settingsManager;
    
    JsonTranslator translator;
    const QString initialLanguage = translator.setLanguage(settingsManager.language());
    app.installTranslator(&translator);

    ServiceLocator serviceLocator;
    
    LockManager lockManager;
    ProgressManager progressManager;
    NotificationManager notificationManager;
    ApiManager apiManager(settingsManager);
    CacheManager cacheManager;
    ResourceManager resourceManager;
    FavoriteManager favoriteManager;
    HistoryManager historyManager;
    ImageDownloader imageDownloader;
    ImageManager imageManager;
    
    serviceLocator.registerSettingsManager(&settingsManager);
    serviceLocator.registerLockManager(&lockManager);
    serviceLocator.registerProgressManager(&progressManager);
    serviceLocator.registerNotificationManager(&notificationManager);
    serviceLocator.registerApiManager(&apiManager);
    serviceLocator.registerCacheManager(&cacheManager);
    serviceLocator.registerResourceManager(&resourceManager);
    serviceLocator.registerFavoriteManager(&favoriteManager);
    serviceLocator.registerHistoryManager(&historyManager);
    serviceLocator.registerImageDownloader(&imageDownloader);
    serviceLocator.registerImageManager(&imageManager);
    
    serviceLocator.initializeDependencies();
    
    ApiModel apiModel;
    ImageModel imageModel;
    TagModel tagModel;
    
    apiModel.setSettingsManager(serviceLocator.settingsManager());
    imageModel.setImageManager(serviceLocator.imageManager());
    imageModel.setFavoriteManager(serviceLocator.favoriteManager());
    imageModel.setNsfwAllowed(settingsManager.nsfwEnabled());
    QObject::connect(&settingsManager, &SettingsManager::nsfwEnabledChanged, &imageModel,
                     [&settingsManager, &imageModel] { imageModel.setNsfwAllowed(settingsManager.nsfwEnabled()); });
    tagModel.setApiManager(serviceLocator.apiManager());
    
    QObject::connect(&apiManager, &ApiManager::requestError, &notificationManager,
                     [&notificationManager](const QString &message) {
        notificationManager.showError(QCoreApplication::translate("ApiManager", "API request"), message);
    }, Qt::QueuedConnection);

    QObject::connect(&imageModel, &ImageModel::filterApiChanged, &apiManager, &ApiManager::cancelImageRequests);
    QObject::connect(&imageModel, &ImageModel::tagFilterChanged, &apiManager, &ApiManager::cancelImageRequests);
    QObject::connect(&settingsManager, &SettingsManager::nsfwEnabledChanged, &apiManager, &ApiManager::cancelImageRequests);
    QObject::connect(&apiManager, &ApiManager::prefetchedImageReceived, &imageModel, &ImageModel::prefetchImage);
    QObject::connect(&apiManager, &ApiManager::galleryPrefetchReset, &imageModel, &ImageModel::clearPrefetchedImages);
    QObject::connect(&apiManager, &ApiManager::imageReceived, &imageManager,
                     [&apiManager, &imageManager, &imageModel](const ImageInfo &image) {
        if (!imageModel.matchesFilters(image) || imageModel.containsImage(image.id))
            return;
        const auto generation = apiManager.imageGeneration();
        if (apiManager.takeGalleryReplacement())
            imageManager.clearAllImages();
        if (generation == apiManager.imageGeneration())
            imageManager.addImage(image);
    });
    QObject::connect(serviceLocator.apiManager(), &ApiManager::tagsReceived,
                     &tagModel, &TagModel::updateTags);
    
    QObject::connect(serviceLocator.imageManager(), &ImageManager::imageAdded,
                     &imageModel, &ImageModel::addImage);
    QObject::connect(serviceLocator.imageManager(), &ImageManager::imagesCleared,
                     &imageModel, &ImageModel::clear);
    
    QObject::connect(serviceLocator.imageManager(), &ImageManager::imageAdded,
                     &tagModel, [&tagModel](const ImageInfo &info) {
        if (!info.tag.isEmpty()) {
            tagModel.addTagFromImage(info.tag, info.sourceApi);
        }
        for (const QString &tag : info.tags) {
            if (!tag.isEmpty() && tag != info.tag) {
                tagModel.addTagFromImage(tag, info.sourceApi);
            }
        }
    }, Qt::QueuedConnection);
    QObject::connect(serviceLocator.imageManager(), &ImageManager::imagesCleared,
                     &tagModel, &TagModel::clearTags, Qt::QueuedConnection);
    
    imageManager.restoreCachedGallery(settingsManager.getEnabledProviderIds());
    cacheManager.enforceTemporaryCacheLimitsAsync();

#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
    const auto *accessibility = QGuiApplication::styleHints()->accessibility();
    const auto updateMotionPreference = [&settingsManager](Qt::MotionPreference preference) {
        settingsManager.setSystemReducedMotion(preference == Qt::MotionPreference::ReducedMotion);
    };
    updateMotionPreference(accessibility->motionPreference());
    QObject::connect(accessibility, &QAccessibilityHints::motionPreferenceChanged, &settingsManager, updateMotionPreference);
#endif
    QQmlApplicationEngine engine;
    
    // QQmlApplicationEngine takes ownership of the factory
    auto *factory = new NetworkAccessManagerFactory();
    engine.setNetworkAccessManagerFactory(factory);
    
    qmlRegisterType<WindowHelper>("picapiApp", 1, 0, "WindowHelper");
    
    ImageProvider *imageProvider = new ImageProvider(serviceLocator.imageManager());
    imageProvider->setLockManager(serviceLocator.lockManager());
    engine.addImageProvider("cached", imageProvider);
    engine.addImageProvider("icon", new IconProvider);
    
    if (serviceLocator.resourceManager()) {
        serviceLocator.resourceManager()->registerImageManager(serviceLocator.imageManager());
        serviceLocator.resourceManager()->registerImageProvider(imageProvider);
        serviceLocator.resourceManager()->registerCacheManager(serviceLocator.cacheManager());
    }
    
    // Expose objects to QML
    engine.rootContext()->setContextProperty("apiManager", serviceLocator.apiManager());
    engine.rootContext()->setContextProperty("imageManager", serviceLocator.imageManager());
    engine.rootContext()->setContextProperty("settingsManager", serviceLocator.settingsManager());
    engine.rootContext()->setContextProperty("apiModel", &apiModel);
    engine.rootContext()->setContextProperty("imageModel", &imageModel);
    engine.rootContext()->setContextProperty("tagModel", &tagModel);
    engine.rootContext()->setContextProperty("resourceManager", serviceLocator.resourceManager());
    engine.rootContext()->setContextProperty("lockManager", serviceLocator.lockManager());
    engine.rootContext()->setContextProperty("cacheManager", serviceLocator.cacheManager());
    engine.rootContext()->setContextProperty("favoriteManager", serviceLocator.favoriteManager());
    engine.rootContext()->setContextProperty("historyManager", serviceLocator.historyManager());
    engine.rootContext()->setContextProperty("userActionTracker", serviceLocator.userActionTracker());
    engine.rootContext()->setContextProperty("progressManager", serviceLocator.progressManager());
    engine.rootContext()->setContextProperty("notificationManager", serviceLocator.notificationManager());
    
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated, &app, [&apiModel](QObject *root) {
        if (root) {
            apiModel.loadFromSettings();
            qCInfo(logApp).noquote() << QGuiApplication::applicationDisplayName()
                                     << QCoreApplication::applicationVersion() << "ready";
        }
    });
    
    engine.setUiLanguage(initialLanguage);
    engine.loadFromModule("picapiApp", "Main");
    
    QObject::connect(&settingsManager, &SettingsManager::languageChanged, &engine,
                     [&engine, &translator](const QString &language) {
        engine.setUiLanguage(translator.setLanguage(language));
        engine.retranslate();
    });

    const int exitCode = app.exec();
    resourceManager.waitForBackgroundTasks();
    imageManager.saveCachedGallery();
    return exitCode;
}
