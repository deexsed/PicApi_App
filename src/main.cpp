#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QtQml>
#include <QQuickStyle>
#include <QDir>
#include <QStandardPaths>
#include <QTranslator>
#include <QLocale>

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
    
    QQuickStyle::setStyle("Basic");
    
    // Cache directory will be created automatically by CacheManager
    
    // Initialize Logger first for logging
    Logger logger;
    Logger::setInstance(&logger);
    
    // Set minimum log level (can be configured through settings)
    logger.setMinimumLevel(Logger::Debug);  // In production can be set to Warning or Error
    
    // Настроить запись логов в файл (в директории данных приложения)
    QString logDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(logDir);  // Создать директорию, если не существует
    QString logFilePath = QDir(logDir).filePath("picapi.log");
    if (logger.setLogFile(logFilePath)) {
        qInfo() << "Logging to file:" << logFilePath;
    } else {
        qWarning() << "Failed to open log file:" << logFilePath;
    }
    
    // Initialize managers
    SettingsManager settingsManager;
    
    // Setup translations
    QTranslator *translator = new QTranslator(&app);
    
    // Function to load translation (reusable)
    auto loadTranslation = [&app, translator](const QString &lang) -> bool {
        app.removeTranslator(translator);
        
        if (lang == "auto") {
            const QStringList uiLanguages = QLocale::system().uiLanguages();
            for (const QString &locale : uiLanguages) {
                const QString baseName = "picapiApp_" + QLocale(locale).name();
                if (translator->load(":/i18n/" + baseName)) {
                    app.installTranslator(translator);
                    return true;
                }
            }
            // Fallback to Russian
            if (translator->load(":/i18n/picapiApp_ru")) {
                app.installTranslator(translator);
                return true;
            }
        } else {
            const QString baseName = "picapiApp_" + lang;
            if (translator->load(":/i18n/" + baseName)) {
                app.installTranslator(translator);
                return true;
            }
        }
        return false;
    };
    
    // Load saved language or default
    QString savedLang = settingsManager.language();
    loadTranslation(savedLang);
    
    // Создать Service Locator для управления зависимостями
    ServiceLocator serviceLocator;
    
    // Создать все менеджеры (SettingsManager уже создан выше)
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
    
    // Зарегистрировать все менеджеры в Service Locator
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
    
    // Инициализировать все зависимости через Service Locator
    serviceLocator.initializeDependencies();
    
    // Initialize models
    ApiModel apiModel;
    ImageModel imageModel;
    TagModel tagModel;
    
    // Connect managers and models
    apiModel.setSettingsManager(serviceLocator.settingsManager());
    imageModel.setImageManager(serviceLocator.imageManager());
    imageModel.setFavoriteManager(serviceLocator.favoriteManager());
    tagModel.setApiManager(serviceLocator.apiManager());
    
    // Connect ApiManager to ImageManager (используем Qt::QueuedConnection для асинхронности)
    QObject::connect(serviceLocator.apiManager(), &ApiManager::imageReceived,
                     serviceLocator.imageManager(), &ImageManager::addImage, Qt::QueuedConnection);
    QObject::connect(serviceLocator.apiManager(), &ApiManager::tagsReceived,
                     &tagModel, &TagModel::updateTags, Qt::QueuedConnection);
    
    // Connect ImageManager to ImageModel (используем Qt::QueuedConnection для асинхронности)
    QObject::connect(serviceLocator.imageManager(), &ImageManager::imageAdded,
                     &imageModel, &ImageModel::addImage, Qt::QueuedConnection);
    QObject::connect(serviceLocator.imageManager(), &ImageManager::imagesCleared,
                     &imageModel, &ImageModel::clear, Qt::QueuedConnection);
    
    // Connect ImageManager to TagModel for collecting tags from loaded images
    // This only adds tags to the model, does NOT trigger API requests
    // Используем Qt::QueuedConnection для асинхронности
    QObject::connect(serviceLocator.imageManager(), &ImageManager::imageAdded,
                     &tagModel, [&tagModel](const ImageInfo &info) {
        // Add primary tag if exists
        if (!info.tag.isEmpty()) {
            tagModel.addTagFromImage(info.tag, info.sourceApi);
        }
        // Add all tags from tags array
        for (const QString &tag : info.tags) {
            if (!tag.isEmpty() && tag != info.tag) {
                tagModel.addTagFromImage(tag, info.sourceApi);
            }
        }
    }, Qt::QueuedConnection);
    QObject::connect(serviceLocator.imageManager(), &ImageManager::imagesCleared,
                     &tagModel, &TagModel::clearTags, Qt::QueuedConnection);
    
    // Create QML engine
    QQmlApplicationEngine engine;
    
    // Set custom network access manager factory for User-Agent headers
    // QQmlApplicationEngine takes ownership of the factory
    auto *factory = new NetworkAccessManagerFactory();
    engine.setNetworkAccessManagerFactory(factory);
    
    // Register WindowHelper for QML
    qmlRegisterType<WindowHelper>("picapiApp", 1, 0, "WindowHelper");
    
    // Register image provider
    ImageProvider *imageProvider = new ImageProvider(serviceLocator.imageManager());
    imageProvider->setLockManager(serviceLocator.lockManager());
    engine.addImageProvider("cached", imageProvider);
    
    // Установить ImageProvider в ImageManager для очистки кэша
    if (serviceLocator.imageManager()) {
        serviceLocator.imageManager()->setImageProvider(imageProvider);
    }
    
    // Register components with ResourceManager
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
    
    engine.loadFromModule("picapiApp", "Main");
    
    // Connect language change to retranslate
    QObject::connect(serviceLocator.settingsManager(), &SettingsManager::languageChanged, 
                     [&app, &engine, translator, loadTranslation](const QString &lang) {
        loadTranslation(lang);
        engine.retranslate();
    });
    
    // Load saved APIs and fetch initial data
    apiModel.loadFromSettings();
    
    // Очистка временного кэша при выходе из приложения
    QObject::connect(&app, &QGuiApplication::aboutToQuit, [&serviceLocator]() {
        if (serviceLocator.cacheManager()) {
            serviceLocator.cacheManager()->clearTemporaryCache();
        }
    });
    
    return app.exec();
}

