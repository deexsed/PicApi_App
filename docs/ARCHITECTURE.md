# Архитектура PicAPI App

## Обзор

Приложение использует **Clean Architecture** с разделением на слои:
- **Слой интерфейсов (Interfaces)** - контракты для всех основных компонентов
- **Слой менеджеров (Managers)** - бизнес-логика и управление ресурсами
- **Слой моделей (Models)** - адаптеры данных для QML
- **Слой провайдеров (Providers)** - интеграция с QML
- **Слой утилит (Utils)** - вспомогательные классы
- **QML слой** - пользовательский интерфейс

## Диаграмма классов

```mermaid
classDiagram
    class ServiceLocator {
        -QPointer~LockManager~ m_lockManager
        -QPointer~CacheManager~ m_cacheManager
        -QPointer~ResourceManager~ m_resourceManager
        -QPointer~ImageManager~ m_imageManager
        -QPointer~ApiManager~ m_apiManager
        -QPointer~SettingsManager~ m_settingsManager
        -QPointer~FavoriteManager~ m_favoriteManager
        -QPointer~HistoryManager~ m_historyManager
        +registerLockManager()
        +registerCacheManager()
        +registerResourceManager()
        +registerImageManager()
        +registerApiManager()
        +registerSettingsManager()
        +registerFavoriteManager()
        +registerHistoryManager()
        +initializeDependencies()
    }

    class IApiManager {
        <<interface>>
        +fetchImage()
        +fetchImages()
        +fetchFromEnabledApis()
        +cancelAllRequests()
        +getAvailableProviders()
        +getCategories()
        +fetchTags()
        +supportsTagsFetch()
        +discoverTags()
    }

    class IImageManager {
        <<interface>>
        +downloadImage()
        +downloadAllPending()
        +clearCache()
        +isImageCached()
        +getImageInfo()
        +saveImageToFile()
        +getImage()
        +getImageData()
        +addImage()
    }

    class ICacheManager {
        <<interface>>
        +saveToCache()
        +loadFromCache()
        +saveToTemporaryCache()
        +loadFromTemporaryCache()
        +isCached()
        +clearMemoryCache()
        +clearDiskCache()
    }

    class ILockManager {
        <<interface>>
        +getMutex()
        +getReadWriteLock()
        +lock()
        +unlock()
        +readLock()
        +writeLock()
    }

    class IResourceManager {
        <<interface>>
        +memoryUsageMB()
        +memoryLimitMB()
        +cpuUsagePercent()
        +requestMemoryCleanup()
        +runInBackground()
    }

    class ISettingsManager {
        <<interface>>
        +nsfwEnabled()
        +autoRefresh()
        +theme()
        +language()
        +isProviderEnabled()
        +getEnabledProviders()
    }

    class IFavoriteManager {
        <<interface>>
        +toggleFavorite()
        +isFavorite()
        +getFavoriteIds()
        +count()
    }

    class IHistoryManager {
        <<interface>>
        +addToHistory()
        +getHistoryIds()
        +clearHistory()
        +count()
    }

    class ApiManager {
        -QNetworkAccessManager* m_networkManager
        -QPointer~ResourceManager~ m_resourceManager
        -QMap~QNetworkReply*, RequestInfo~ m_pendingRequests
        -QList~QueuedRequest~ m_requestQueue
        +fetchImage()
        +fetchImages()
        +fetchFromEnabledApis()
        +getAvailableProviders()
        +fetchTags()
        +setApiKey()
        +setResourceManager()
        -parseResponse()
        -processRequestQueue()
    }

    class ImageManager {
        -QNetworkAccessManager* m_networkManager
        -QPointer~CacheManager~ m_cacheManager
        -QPointer~LockManager~ m_lockManager
        -QPointer~ResourceManager~ m_resourceManager
        -QPointer~FavoriteManager~ m_favoriteManager
        -QPointer~HistoryManager~ m_historyManager
        -QList~ImageInfo~ m_images
        -QMap~QString, int~ m_imageIndexMap
        +downloadImage()
        +downloadAllPending()
        +clearCache()
        +isImageCached()
        +getImageInfo()
        +saveImageToFile()
        +getImage()
        +addImage()
        +setCacheManager()
        +setLockManager()
        +setResourceManager()
        -cleanupOldImages()
    }

    class CacheManager {
        -QCache~QString, QByteArray~ m_memoryCache
        -QSqlDatabase m_database
        -QPointer~LockManager~ m_lockManager
        -QPointer~ResourceManager~ m_resourceManager
        +saveToCache()
        +loadFromCache()
        +saveToTemporaryCache()
        +loadFromTemporaryCache()
        +isCached()
        +clearMemoryCache()
        +clearDiskCache()
        +setLockManager()
        +setResourceManager()
        -saveToDatabase()
        -loadFromDatabase()
    }

    class LockManager {
        -std::map~QString, LockInfo~ m_locks
        -QMutex m_managerMutex
        +getMutex()
        +getReadWriteLock()
        +lock()
        +unlock()
        +readLock()
        +writeLock()
        +activeLocks()
        -checkDeadlock()
    }

    class ResourceManager {
        -QTimer* m_monitorTimer
        -QPointer~ImageManager~ m_imageManager
        -QPointer~ImageProvider~ m_imageProvider
        -QPointer~CacheManager~ m_cacheManager
        -QPointer~LockManager~ m_lockManager
        -QThreadPool* m_threadPool
        +memoryUsageMB()
        +memoryLimitMB()
        +cpuUsagePercent()
        +requestMemoryCleanup()
        +runInBackground()
        +registerImageManager()
        +registerImageProvider()
        +registerCacheManager()
    }

    class SettingsManager {
        -std::unique_ptr~QSettings~ m_settings
        +nsfwEnabled()
        +autoRefresh()
        +theme()
        +language()
        +isProviderEnabled()
        +getEnabledProviders()
        +addCustomApi()
        +updateCustomApi()
    }

    class FavoriteManager {
        -QPointer~LockManager~ m_lockManager
        -QPointer~ResourceManager~ m_resourceManager
        -QSet~QString~ m_favorites
        +toggleFavorite()
        +isFavorite()
        +getFavoriteIds()
        +loadFavorites()
        +saveFavorites()
    }

    class HistoryManager {
        -QPointer~LockManager~ m_lockManager
        -QPointer~ResourceManager~ m_resourceManager
        -QPointer~ImageManager~ m_imageManager
        -QStringList m_history
        +addToHistory()
        +getHistoryIds()
        +clearHistory()
        +loadHistory()
        +saveHistory()
    }

    class ImageModel {
        -QPointer~ImageManager~ m_imageManager
        -QPointer~FavoriteManager~ m_favoriteManager
        -QList~ImageInfo~ m_allImages
        -QList~ImageInfo~ m_filteredImages
        +rowCount()
        +data()
        +addImage()
        +clear()
        +refresh()
    }

    class ApiModel {
        -QPointer~SettingsManager~ m_settingsManager
        -QList~ApiEntry~ m_apis
        +rowCount()
        +data()
        +loadFromSettings()
        +addApi()
        +updateApi()
        +removeApi()
    }

    class TagModel {
        -QPointer~ApiManager~ m_apiManager
        -QList~TagEntry~ m_tags
        -QMap~QString, QStringList~ m_tagCache
        +rowCount()
        +data()
        +loadTags()
        +selectTag()
        +getSelectedTags()
    }

    class ImageProvider {
        -QPointer~ImageManager~ m_imageManager
        -LockManager* m_lockManager
        -QCache~QString, QImage~ m_imageCache
        +requestImage()
        +setLockManager()
    }

    class Logger {
        -ILogger::LogLevel m_minLevel
        -QMap~QString, QLoggingCategory*~ m_categories
        +instance()
        +log()
        +debug()
        +info()
        +warning()
        +error()
        +critical()
    }

    class Profiler {
        -QString m_operationName
        -QString m_category
        -QElapsedTimer m_timer
        -ILogger::LogLevel m_logLevel
        +elapsedMs()
        +cancel()
    }

    class ImageInfo {
        +QString id
        +QString url
        +QString sourceApi
        +QString tag
        +QStringList tags
        +bool isGif
        +bool isNsfw
        +int width
        +int height
        +qint64 timestamp
        +QString urlHash
    }

    %% Интерфейсы
    IApiManager <|.. ApiManager
    IImageManager <|.. ImageManager
    ICacheManager <|.. CacheManager
    ILockManager <|.. LockManager
    IResourceManager <|.. ResourceManager
    ISettingsManager <|.. SettingsManager
    IFavoriteManager <|.. FavoriteManager
    IHistoryManager <|.. HistoryManager

    %% Service Locator связи
    ServiceLocator --> LockManager
    ServiceLocator --> CacheManager
    ServiceLocator --> ResourceManager
    ServiceLocator --> ImageManager
    ServiceLocator --> ApiManager
    ServiceLocator --> SettingsManager
    ServiceLocator --> FavoriteManager
    ServiceLocator --> HistoryManager

    %% ImageManager зависимости
    ImageManager --> ICacheManager : uses
    ImageManager --> ILockManager : uses
    ImageManager --> IResourceManager : uses
    ImageManager --> IFavoriteManager : uses
    ImageManager --> IHistoryManager : uses
    ImageManager --> ImageInfo : contains

    %% ApiManager зависимости
    ApiManager --> IResourceManager : uses
    ApiManager --> ImageInfo : creates

    %% CacheManager зависимости
    CacheManager --> ILockManager : uses
    CacheManager --> IResourceManager : uses

    %% ResourceManager зависимости
    ResourceManager --> ImageManager : manages
    ResourceManager --> ImageProvider : manages
    ResourceManager --> CacheManager : manages
    ResourceManager --> ILockManager : uses

    %% FavoriteManager зависимости
    FavoriteManager --> ILockManager : uses
    FavoriteManager --> IResourceManager : uses

    %% HistoryManager зависимости
    HistoryManager --> ILockManager : uses
    HistoryManager --> IResourceManager : uses
    HistoryManager --> ImageManager : uses

    %% Models зависимости
    ImageModel --> ImageManager : uses
    ImageModel --> FavoriteManager : uses
    ImageModel --> ImageInfo : contains
    ApiModel --> SettingsManager : uses
    TagModel --> ApiManager : uses

    %% ImageProvider зависимости
    ImageProvider --> ImageManager : uses
    ImageProvider --> LockManager : uses
```

## Диаграмма последовательности: Загрузка изображения из API

```mermaid
sequenceDiagram
    participant QML as QML (GalleryPage)
    participant ApiM as ApiManager
    participant Net as QNetworkAccessManager
    participant API as External API
    participant ImgM as ImageManager
    participant CacheM as CacheManager
    participant ResM as ResourceManager
    participant LockM as LockManager

    QML->>ApiM: fetchFromEnabledApis()
    ApiM->>ApiM: processRequestQueue()
    ApiM->>Net: get(request)
    Net->>API: HTTP GET
    API-->>Net: JSON Response
    Net-->>ApiM: QNetworkReply
    ApiM->>ApiM: parseResponse()
    ApiM->>ApiM: generateImageId()
    ApiM->>ImgM: addImage(ImageInfo)
    ApiM-->>QML: imageReceived(ImageInfo)
    
    ImgM->>LockM: lock("images")
    ImgM->>ImgM: isDuplicate()
    ImgM->>ImgM: add to m_images
    ImgM->>LockM: unlock("images")
    ImgM->>CacheM: saveToCacheAsync()
    ImgM-->>QML: imageAdded(ImageInfo)
    
    CacheM->>ResM: runInBackground()
    ResM->>ResM: execute in thread pool
    CacheM->>LockM: lock("cache")
    CacheM->>CacheM: saveToDatabase()
    CacheM->>CacheM: compressData()
    CacheM->>CacheM: SQL INSERT
    CacheM->>LockM: unlock("cache")
    CacheM-->>ImgM: cacheCleared()
```

## Диаграмма последовательности: Отображение изображения в QML

```mermaid
sequenceDiagram
    participant QML as QML (ImageCard)
    participant ImgP as ImageProvider
    participant ImgM as ImageManager
    participant CacheM as CacheManager
    participant LockM as LockManager

    QML->>ImgP: requestImage("cached://imageId")
    ImgP->>LockM: lock("cache")
    ImgP->>ImgP: check m_imageCache
    alt Image in memory cache
        ImgP->>ImgP: return cached QImage
    else Image not in cache
        ImgP->>ImgM: getImageData(imageId)
        ImgM->>CacheM: loadFromCache(imageId)
        CacheM->>LockM: lock("cache")
        CacheM->>CacheM: loadFromDatabase()
        CacheM->>CacheM: decompressData()
        CacheM->>LockM: unlock("cache")
        CacheM-->>ImgM: QByteArray
        ImgM->>ImgM: QImage::fromData()
        ImgM-->>ImgP: QImage
        ImgP->>ImgP: add to m_imageCache
    end
    ImgP->>LockM: unlock("cache")
    ImgP-->>QML: QImage
```

## Диаграмма последовательности: Добавление в избранное

```mermaid
sequenceDiagram
    participant QML as QML (ViewerPage)
    participant FavM as FavoriteManager
    participant LockM as LockManager
    participant ResM as ResourceManager
    participant ImgM as ImageManager
    participant ImgMod as ImageModel

    QML->>FavM: toggleFavorite(imageId)
    FavM->>LockM: lock("favorites")
    alt Image is favorite
        FavM->>FavM: remove from m_favorites
    else Image not favorite
        FavM->>FavM: add to m_favorites
    end
    FavM->>LockM: unlock("favorites")
    FavM->>ResM: runInBackground()
    ResM->>ResM: execute in thread pool
    FavM->>FavM: saveFavorites()
    FavM-->>QML: favoriteToggled(imageId, isFavorite)
    FavM-->>ImgMod: favoriteToggled(imageId, isFavorite)
    ImgMod->>ImgMod: update isFavorite role
    ImgMod-->>QML: dataChanged()
```

## Диаграмма последовательности: Очистка памяти при превышении лимита

```mermaid
sequenceDiagram
    participant ResM as ResourceManager
    participant ImgM as ImageManager
    participant CacheM as CacheManager
    participant FavM as FavoriteManager
    participant HistM as HistoryManager
    participant LockM as LockManager

    ResM->>ResM: onMonitorTimer()
    ResM->>ResM: updateMemoryUsage()
    alt Memory > Limit
        ResM->>ResM: requestMemoryCleanup()
        ResM->>ImgM: clearMemoryCache()
        ImgM->>LockM: lock("images")
        ImgM->>FavM: getFavoriteIds()
        ImgM->>HistM: getHistoryIds()
        ImgM->>ImgM: cleanupOldImages()
        loop For each old image
            alt Not favorite and not in history
                ImgM->>ImgM: remove from m_images
            end
        end
        ImgM->>LockM: unlock("images")
        ResM->>CacheM: clearMemoryCache()
        CacheM->>LockM: lock("cache")
        CacheM->>CacheM: clear m_memoryCache
        CacheM->>LockM: unlock("cache")
        ResM-->>ResM: memoryUsageChanged()
    end
```

## Диаграмма последовательности: Инициализация приложения

```mermaid
sequenceDiagram
    participant Main as main.cpp
    participant SL as ServiceLocator
    participant Log as Logger
    participant SetM as SettingsManager
    participant LockM as LockManager
    participant ApiM as ApiManager
    participant CacheM as CacheManager
    participant ResM as ResourceManager
    participant FavM as FavoriteManager
    participant HistM as HistoryManager
    participant ImgM as ImageManager
    participant ImgP as ImageProvider
    participant QML as QML Engine

    Main->>Log: Logger::setInstance()
    Main->>SetM: SettingsManager()
    Main->>SL: ServiceLocator()
    Main->>LockM: LockManager()
    Main->>ApiM: ApiManager()
    Main->>CacheM: CacheManager()
    Main->>ResM: ResourceManager()
    Main->>FavM: FavoriteManager()
    Main->>HistM: HistoryManager()
    Main->>ImgM: ImageManager()
    
    Main->>SL: registerSettingsManager()
    Main->>SL: registerLockManager()
    Main->>SL: registerApiManager()
    Main->>SL: registerCacheManager()
    Main->>SL: registerResourceManager()
    Main->>SL: registerFavoriteManager()
    Main->>SL: registerHistoryManager()
    Main->>SL: registerImageManager()
    
    Main->>SL: initializeDependencies()
    SL->>CacheM: setLockManager()
    SL->>CacheM: setResourceManager()
    SL->>ImgM: setCacheManager()
    SL->>ImgM: setLockManager()
    SL->>ImgM: setResourceManager()
    SL->>ImgM: setFavoriteManager()
    SL->>ImgM: setHistoryManager()
    SL->>ApiM: setResourceManager()
    SL->>ResM: registerImageManager()
    SL->>ResM: registerCacheManager()
    SL->>ResM: setLockManager()
    SL->>FavM: setLockManager()
    SL->>FavM: setResourceManager()
    SL->>HistM: setLockManager()
    SL->>HistM: setResourceManager()
    SL->>HistM: setImageManager()
    
    Main->>ImgP: ImageProvider(ImageManager)
    Main->>QML: registerImageProvider("cached", ImageProvider)
    Main->>QML: setContextProperty("apiManager", ...)
    Main->>QML: setContextProperty("imageManager", ...)
    Main->>QML: setContextProperty("favoriteManager", ...)
    Main->>QML: setContextProperty("historyManager", ...)
    Main->>QML: load("qrc:/Main.qml")
```

## Слои архитектуры

```mermaid
graph TB
    subgraph "QML Layer"
        QML[QML Pages & Components]
    end
    
    subgraph "Models Layer"
        ImgMod[ImageModel]
        ApiMod[ApiModel]
        TagMod[TagModel]
    end
    
    subgraph "Providers Layer"
        ImgProv[ImageProvider]
    end
    
    subgraph "Managers Layer"
        ApiM[ApiManager]
        ImgM[ImageManager]
        CacheM[CacheManager]
        ResM[ResourceManager]
        SetM[SettingsManager]
        LockM[LockManager]
        FavM[FavoriteManager]
        HistM[HistoryManager]
    end
    
    subgraph "Interfaces Layer"
        IApi[IApiManager]
        IImg[IImageManager]
        ICache[ICacheManager]
        IRes[IResourceManager]
        ISet[ISettingsManager]
        ILock[ILockManager]
        IFav[IFavoriteManager]
        IHist[IHistoryManager]
    end
    
    subgraph "Core Layer"
        SL[ServiceLocator]
        Log[Logger]
        Prof[Profiler]
        Const[Constants]
    end
    
    QML --> ImgMod
    QML --> ApiMod
    QML --> TagMod
    QML --> ImgProv
    
    ImgMod --> ImgM
    ImgMod --> FavM
    ApiMod --> SetM
    TagMod --> ApiM
    
    ImgProv --> ImgM
    
    ImgM --> IImg
    ApiM --> IApi
    CacheM --> ICache
    ResM --> IRes
    SetM --> ISet
    LockM --> ILock
    FavM --> IFav
    HistM --> IHist
    
    ImgM --> CacheM
    ImgM --> LockM
    ImgM --> ResM
    ImgM --> FavM
    ImgM --> HistM
    
    ApiM --> ResM
    CacheM --> LockM
    CacheM --> ResM
    ResM --> LockM
    FavM --> LockM
    FavM --> ResM
    HistM --> LockM
    HistM --> ResM
    HistM --> ImgM
    
    SL --> ImgM
    SL --> ApiM
    SL --> CacheM
    SL --> ResM
    SL --> SetM
    SL --> LockM
    SL --> FavM
    SL --> HistM
    
    ImgM --> Log
    ApiM --> Log
    CacheM --> Log
    ResM --> Log
    
    ImgM --> Prof
    ApiM --> Prof
    CacheM --> Prof
```

## Ключевые паттерны

### 1. Service Locator
Централизованное управление зависимостями через `ServiceLocator`. Все менеджеры регистрируются в Service Locator, который затем инициализирует зависимости между ними.

### 2. Dependency Injection
Менеджеры получают зависимости через методы `set*Manager()`, что позволяет легко подменять реализации для тестирования.

### 3. Interface Segregation
Все менеджеры реализуют интерфейсы (`I*Manager`), что позволяет легко подменять реализации и улучшает тестируемость.

### 4. RAII
Все ресурсы управляются через конструкторы/деструкторы. Используются умные указатели (`QPointer`, `std::unique_ptr`) для автоматического управления памятью.

### 5. Thread Safety
Используется `LockManager` для централизованного управления блокировками. Все критические секции защищены мьютексами.

### 6. Async Operations
Асинхронные операции выполняются через `ResourceManager::runInBackground()`, который использует `QThreadPool` для управления потоками.

## Порядок инициализации

1. **Logger** - первый, для логирования
2. **SettingsManager** - не зависит ни от кого
3. **LockManager** - должен быть создан первым для управления блокировками
4. **ApiManager** - независимый
5. **CacheManager** - требует LockManager
6. **ResourceManager** - требует LockManager
7. **FavoriteManager** - требует LockManager и ResourceManager
8. **HistoryManager** - требует LockManager, ResourceManager и ImageManager
9. **ImageManager** - требует CacheManager, LockManager, ResourceManager, FavoriteManager, HistoryManager
10. **ServiceLocator** - регистрирует все менеджеры и инициализирует зависимости
11. **ImageProvider** - требует ImageManager
12. **Models** - требуют соответствующих менеджеров
13. **QML Engine** - регистрирует все компоненты

## Зависимости между компонентами

```
SettingsManager (независимый)
    ↓
LockManager (независимый)
    ↓
CacheManager → LockManager
    ↓
ResourceManager → LockManager
    ↓
ApiManager → ResourceManager
    ↓
FavoriteManager → LockManager, ResourceManager
    ↓
HistoryManager → LockManager, ResourceManager, ImageManager
    ↓
ImageManager → CacheManager, LockManager, ResourceManager, FavoriteManager, HistoryManager
```

