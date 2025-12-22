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
#include "managers/SettingsManager.h"
#include "managers/ResourceManager.h"
#include "managers/CacheManager.h"
#include "managers/LockManager.h"
#include "models/ApiModel.h"
#include "models/ImageModel.h"
#include "models/TagModel.h"
#include "providers/ImageProvider.h"
#include "utils/WindowHelper.h"
#include "utils/NetworkAccessManagerFactory.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    
    app.setOrganizationName("PicAPI");
    app.setOrganizationDomain("picapi.app");
    app.setApplicationName("PicAPI");
    app.setApplicationVersion("1.0.0");
    
    QQuickStyle::setStyle("Basic");
    
    // Cache directory will be created automatically by CacheManager
    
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
    
    // Initialize LockManager (должен быть создан первым для управления блокировками)
    LockManager lockManager;
    
    ApiManager apiManager;
    
    // Initialize CacheManager (должен быть создан до ImageManager, требует LockManager)
    CacheManager cacheManager;
    cacheManager.setLockManager(&lockManager);
    
    // Initialize ResourceManager (должен быть создан после CacheManager, требует LockManager)
    ResourceManager resourceManager;
    resourceManager.setLockManager(&lockManager);
    
    // Подключить ResourceManager к CacheManager и ApiManager для асинхронных операций
    cacheManager.setResourceManager(&resourceManager);
    apiManager.setResourceManager(&resourceManager);
    
    ImageManager imageManager;
    imageManager.setCacheManager(&cacheManager);
    imageManager.setLockManager(&lockManager);
    imageManager.setResourceManager(&resourceManager);
    
    // Initialize models
    ApiModel apiModel;
    ImageModel imageModel;
    TagModel tagModel;
    
    // Connect managers and models
    apiModel.setSettingsManager(&settingsManager);
    imageModel.setImageManager(&imageManager);
    tagModel.setApiManager(&apiManager);
    
    // Connect ApiManager to ImageManager (используем Qt::QueuedConnection для асинхронности)
    QObject::connect(&apiManager, &ApiManager::imageReceived,
                     &imageManager, &ImageManager::addImage, Qt::QueuedConnection);
    QObject::connect(&apiManager, &ApiManager::tagsReceived,
                     &tagModel, &TagModel::updateTags, Qt::QueuedConnection);
    
    // Connect ImageManager to ImageModel (используем Qt::QueuedConnection для асинхронности)
    QObject::connect(&imageManager, &ImageManager::imageAdded,
                     &imageModel, &ImageModel::addImage, Qt::QueuedConnection);
    QObject::connect(&imageManager, &ImageManager::imagesCleared,
                     &imageModel, &ImageModel::clear, Qt::QueuedConnection);
    
    // Connect ImageManager to TagModel for collecting tags from loaded images
    // This only adds tags to the model, does NOT trigger API requests
    // Используем Qt::QueuedConnection для асинхронности
    QObject::connect(&imageManager, &ImageManager::imageAdded,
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
    QObject::connect(&imageManager, &ImageManager::imagesCleared,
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
    ImageProvider *imageProvider = new ImageProvider(&imageManager);
    imageProvider->setLockManager(&lockManager);
    engine.addImageProvider("cached", imageProvider);
    
        // Register components with ResourceManager
        resourceManager.registerImageManager(&imageManager);
        resourceManager.registerImageProvider(imageProvider);
        resourceManager.registerCacheManager(&cacheManager);
    
    // Expose objects to QML
    engine.rootContext()->setContextProperty("apiManager", &apiManager);
    engine.rootContext()->setContextProperty("imageManager", &imageManager);
    engine.rootContext()->setContextProperty("settingsManager", &settingsManager);
    engine.rootContext()->setContextProperty("apiModel", &apiModel);
    engine.rootContext()->setContextProperty("imageModel", &imageModel);
    engine.rootContext()->setContextProperty("tagModel", &tagModel);
    engine.rootContext()->setContextProperty("resourceManager", &resourceManager);
    engine.rootContext()->setContextProperty("lockManager", &lockManager);
    engine.rootContext()->setContextProperty("cacheManager", &cacheManager);
    
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    
    engine.loadFromModule("picapiApp", "Main");
    
    // Connect language change to retranslate
    QObject::connect(&settingsManager, &SettingsManager::languageChanged, 
                     [&app, &engine, translator, loadTranslation](const QString &lang) {
        loadTranslation(lang);
        engine.retranslate();
    });
    
    // Load saved APIs and fetch initial data
    apiModel.loadFromSettings();
    
    // Очистка временного кэша при выходе из приложения
    QObject::connect(&app, &QGuiApplication::aboutToQuit, [&cacheManager]() {
        cacheManager.clearTemporaryCache();
    });
    
    return app.exec();
}

