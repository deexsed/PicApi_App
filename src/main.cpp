#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QtQml>
#include <QQuickStyle>
#include <QDir>
#include <QStandardPaths>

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
#include "utils/WindowHelper.h"
#include "utils/NetworkAccessManagerFactory.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    
    app.setOrganizationName("DeeTech");
    app.setOrganizationDomain("deetech.app");
    app.setApplicationName("PicAPI");
    app.setApplicationVersion("1.0.0");
    app.setWindowIcon(QIcon(QStringLiteral(":/qt/qml/picapiApp/resources/picapi-icon.png")));
    
    QQuickStyle::setStyle("Basic");
    
    
    Logger logger;
    Logger::setInstance(&logger);
    
    logger.setMinimumLevel(Logger::Debug);  // In production can be set to Warning or Error
    
    QString logDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(logDir);
    QString logFilePath = QDir(logDir).filePath("picapi.log");
    if (logger.setLogFile(logFilePath)) {
        qInfo() << "Logging to file:" << logFilePath;
    } else {
        qWarning() << "Failed to open log file:" << logFilePath;
    }
    
    SettingsManager settingsManager;
    
    JsonTranslator translator;
    const QString initialLanguage = translator.setLanguage(settingsManager.language());
    app.installTranslator(&translator);

    ServiceLocator serviceLocator;
    
    LockManager lockManager;
    ProgressManager progressManager;
    NotificationManager notificationManager;
    ApiManager apiManager;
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
    tagModel.setApiManager(serviceLocator.apiManager());
    
    QObject::connect(&apiManager, &ApiManager::credentialStorageError, &notificationManager,
                     [&notificationManager](const QString &message) {
        notificationManager.showError(QCoreApplication::translate("ApiManager", "API credentials"), message);
    }, Qt::QueuedConnection);

    QObject::connect(serviceLocator.apiManager(), &ApiManager::imageReceived,
                     serviceLocator.imageManager(), &ImageManager::addImage, Qt::QueuedConnection);
    QObject::connect(serviceLocator.apiManager(), &ApiManager::tagsReceived,
                     &tagModel, &TagModel::updateTags, Qt::QueuedConnection);
    
    QObject::connect(serviceLocator.imageManager(), &ImageManager::imageAdded,
                     &imageModel, &ImageModel::addImage, Qt::QueuedConnection);
    QObject::connect(serviceLocator.imageManager(), &ImageManager::imagesCleared,
                     &imageModel, &ImageModel::clear, Qt::QueuedConnection);
    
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
    
    QQmlApplicationEngine engine;
    
    // QQmlApplicationEngine takes ownership of the factory
    auto *factory = new NetworkAccessManagerFactory();
    engine.setNetworkAccessManagerFactory(factory);
    
    qmlRegisterType<WindowHelper>("picapiApp", 1, 0, "WindowHelper");
    
    ImageProvider *imageProvider = new ImageProvider(serviceLocator.imageManager());
    imageProvider->setLockManager(serviceLocator.lockManager());
    engine.addImageProvider("cached", imageProvider);
    
    if (serviceLocator.imageManager()) {
        serviceLocator.imageManager()->setImageProvider(imageProvider);
    }
    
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
    
    engine.setUiLanguage(initialLanguage);
    engine.loadFromModule("picapiApp", "Main");
    
    QObject::connect(&settingsManager, &SettingsManager::languageChanged, &engine,
                     [&engine, &translator](const QString &language) {
        engine.setUiLanguage(translator.setLanguage(language));
        engine.retranslate();
    });

    // Load saved APIs and fetch initial data
    apiModel.loadFromSettings();
    
    const int exitCode = app.exec();
    resourceManager.waitForBackgroundTasks();
    cacheManager.clearTemporaryCache();
    return exitCode;
}
