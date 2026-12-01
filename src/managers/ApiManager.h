#ifndef APIMANAGER_H
#define APIMANAGER_H

#include <QObject>
#include <QTimer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QUrl>
#include <QPointer>
#include <memory>
#include "../providers/ApiProvider.h"
#include "../core/interfaces/IApiManager.h"
#include "../core/Constants.h"

/**
 * Информация об изображении
 */
struct ImageInfo {
    Q_GADGET
    Q_PROPERTY(QString id MEMBER id)
    Q_PROPERTY(QString url MEMBER url)
    Q_PROPERTY(QString sourceApi MEMBER sourceApi)
    Q_PROPERTY(QString tag MEMBER tag)
    Q_PROPERTY(QStringList tags MEMBER tags)
    Q_PROPERTY(bool isGif MEMBER isGif)
    Q_PROPERTY(bool isNsfw MEMBER isNsfw)
    Q_PROPERTY(bool isFavorite MEMBER isFavorite)
public:
    QString id;
    QString url;
    QString sourceApi;
    QString tag;
    QStringList tags;
    bool isGif = false;
    bool isNsfw = false;
    bool isFavorite = false;
    int width = 0;
    int height = 0;
    qint64 timestamp = 0;
    // urlHash удалён - вычисляется по требованию в ImageCollection для экономии памяти
};

/**
 * Менеджер API запросов.
 * Использует ApiProviderRegistry для работы с любым зарегистрированным API.
 */
class ResourceManager;

class ApiManager : public IApiManager
{
    Q_OBJECT
    Q_PROPERTY(bool isLoading READ isLoading NOTIFY isLoadingChanged)
    Q_PROPERTY(QString currentApi READ currentApi WRITE setCurrentApi NOTIFY currentApiChanged)
    Q_PROPERTY(QString currentTag READ currentTag WRITE setCurrentTag NOTIFY currentTagChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    
public:
    /**
     * @brief Конструктор менеджера API
     * @param parent Родительский объект
     */
    explicit ApiManager(QObject *parent = nullptr);
    ~ApiManager() override = default;
    
    /**
     * @brief Установить ResourceManager для асинхронных операций
     * @param resourceManager Указатель на ResourceManager
     */
    void setResourceManager(ResourceManager *resourceManager);
    
    // Реализация интерфейса IApiManager
    bool isLoading() const override { return m_isLoading; }
    QString currentApi() const override { return m_currentApi; }
    QString currentTag() const override { return m_currentTag; }
    QString errorMessage() const override { return m_errorMessage; }
    
    void setCurrentApi(const QString &api) override;
    void setCurrentTag(const QString &tag) override;
    
    // ========== Основные методы API ==========
    
    /**
     * @brief Получить изображение из указанного API
     * @param apiId ID провайдера API
     * @param category Категория/тег для запроса (опционально)
     * @param nsfw Включить NSFW контент
     * @note Результат приходит через сигнал imageReceived()
     */
    Q_INVOKABLE void fetchImage(const QString &apiId, const QString &category = QString(), bool nsfw = false) override;
    
    /**
     * @brief Получить несколько изображений из указанного API
     * @param apiId ID провайдера API
     * @param count Количество изображений для загрузки
     * @param category Категория/тег для запроса (опционально)
     * @param nsfw Включить NSFW контент
     * @note Результаты приходят через сигнал imageReceived()
     */
    Q_INVOKABLE void fetchImages(const QString &apiId, int count = Constants::DEFAULT_FETCH_IMAGES_COUNT, const QString &category = QString(), bool nsfw = false) override;
    
    /**
     * @brief Получить изображения из всех включенных API
     * @param enabledApis Список ID включенных провайдеров
     * @param countPerApi Количество изображений на каждый API
     * @param nsfw Включить NSFW контент
     * @note Результаты приходят через сигнал imageReceived()
     */
    Q_INVOKABLE void fetchFromEnabledApis(const QStringList &enabledApis, int countPerApi = Constants::DEFAULT_FETCH_PER_API_COUNT, bool nsfw = false) override;
    
    /**
     * @brief Отменить все активные запросы
     */
    Q_INVOKABLE void cancelAllRequests() override;
    
    // ========== Информация о провайдерах ==========
    
    /**
     * @brief Получить список всех доступных провайдеров
     * @return Список провайдеров с их метаданными
     */
    Q_INVOKABLE QVariantList getAvailableProviders() const override;
    
    /**
     * @brief Получить категории/теги для указанного API
     * @param apiId ID провайдера API
     * @return Список доступных категорий/тегов
     */
    Q_INVOKABLE QStringList getCategories(const QString &apiId) const override;
    
    /**
     * @brief Загрузить теги с API (если поддерживается)
     * @param apiId ID провайдера API
     * @note Результат приходит через сигнал tagsReceived()
     */
    Q_INVOKABLE void fetchTags(const QString &apiId) override;
    
    /**
     * @brief Проверить, поддерживает ли API загрузку тегов
     * @param apiId ID провайдера API
     * @return true если API поддерживает загрузку тегов
     */
    Q_INVOKABLE bool supportsTagsFetch(const QString &apiId) const override;
    
    /**
     * @brief Автоматический поиск тегов по базовому URL
     * @param baseUrl Базовый URL API для поиска
     * @note Пробует стандартные эндпоинты: /tags, /endpoints, /categories и т.д.
     * @note Результат приходит через сигнал tagsDiscovered()
     */
    Q_INVOKABLE void discoverTags(const QString &baseUrl) override;
    
    /**
     * @brief Отменить поиск тегов
     */
    Q_INVOKABLE void cancelTagsDiscovery() override;
    
    /**
     * @brief Получить информацию о провайдере
     * @param apiId ID провайдера API
     * @return Карта с метаданными провайдера
     */
    Q_INVOKABLE QVariantMap getProviderInfo(const QString &apiId) const;
    
    // ========== Управление API ключами ==========
    
    /**
     * @brief Получить API ключ для указанного провайдера
     * @param apiId ID провайдера API
     * @return API ключ или пустая строка
     */
    Q_INVOKABLE QString getApiKey(const QString &apiId) const;
    
    /**
     * @brief Установить API ключ для указанного провайдера
     * @param apiId ID провайдера API
     * @param apiKey API ключ для установки
     */
    Q_INVOKABLE bool setApiKey(const QString &apiId, const QString &apiKey);
    
    /**
     * @brief Получить username для BasicAuth
     * @param apiId ID провайдера API
     * @return Username или пустая строка
     */
    Q_INVOKABLE QString getUsername(const QString &apiId) const;
    
    /**
     * @brief Установить username для BasicAuth
     * @param apiId ID провайдера API
     * @param username Username для установки
     */
    Q_INVOKABLE void setUsername(const QString &apiId, const QString &username);
    
    /**
     * @brief Получить password для BasicAuth
     * @param apiId ID провайдера API
     * @return Password или пустая строка
     */
    Q_INVOKABLE QString getPassword(const QString &apiId) const;
    
    /**
     * @brief Установить password для BasicAuth
     * @param apiId ID провайдера API
     * @param password Password для установки
     */
    Q_INVOKABLE bool setPassword(const QString &apiId, const QString &password);
    
    /**
     * @brief Проверить, есть ли валидные credentials для API
     * @param apiId ID провайдера API
     * @return true если есть валидные credentials
     */
    Q_INVOKABLE bool hasValidCredentials(const QString &apiId) const;
    
signals:
    void isLoadingChanged();
    void currentApiChanged();
    void currentTagChanged();
    void errorMessageChanged();
    void imageReceived(const ImageInfo &image);
    void tagsReceived(const QString &apiId, const QStringList &tags);
    void tagsDiscovered(const QString &baseUrl, const QStringList &tags, const QString &endpoint);
    void tagsDiscoveryFailed(const QString &baseUrl);
    void tagsDiscoveryProgress(const QString &baseUrl, int current, int total);
    void requestStarted();
    void requestFinished();
    void requestError(const QString &error);
    void credentialStorageError(const QString &message) const;
    void apiKeyChanged(const QString &apiId);
    
private slots:
    void onNetworkReply(QNetworkReply *reply);
    
private:
    void setIsLoading(bool loading);
    void setErrorMessage(const QString &error);
    
    QString readCredential(const QString &key, bool legacyPassword = false) const;
    bool writeCredential(const QString &key, const QString &secret);
    static QString decodeLegacyPassword(const QByteArray &encrypted);

    /**
     * Универсальный метод запроса к любому API
     * Добавляет запрос в очередь, если достигнут лимит параллельных запросов
     */
    void fetchFromProvider(const QString &apiId, const QString &category, bool nsfw);
    
    /**
     * Выполнить реальный сетевой запрос (вызывается из processRequestQueue)
     */
    void executeRequest(const QString &apiId, const QString &category, bool nsfw);
    
    /**
     * Выполнить запрос тегов (вызывается из processRequestQueue)
     */
    void executeTagsRequest(const QString &apiId);
    
    /**
     * Парсинг ответа от API
     */
    ImageInfo parseResponse(const QJsonDocument &doc, const ApiProvider &provider, const QString &category, bool nsfw);
    
    /**
     * Парсинг ответа с тегами
     */
    QStringList parseTagsResponse(const QJsonDocument &doc, const ApiProvider &provider);
    
    /**
     * Универсальный парсинг тегов из JSON (для discovery)
     */
    QStringList parseTagsFromJson(const QJsonDocument &doc);
    
    /**
     * Генерация уникального ID для изображения
     */
    QString generateImageId(const QString &url);
    
    /**
     * Проверка валидности URL изображения
     */
    bool isValidImageUrl(const QString &url);
    
    /**
     * Продолжить поиск тегов (следующий эндпоинт)
     */
    void tryNextTagsEndpoint();
    
    std::unique_ptr<QNetworkAccessManager> m_networkManager;
    QPointer<ResourceManager> m_resourceManager;  // Менеджер ресурсов для асинхронных операций (QPointer для автоматической проверки валидности)
    
    // reply -> (apiId, category, nsfw, requestType)
    enum class RequestType { Image, Tags, TagsDiscovery };
    struct RequestInfo {
        QString apiId;
        QString category;
        bool nsfw = false;
        RequestType type = RequestType::Image;
        quint64 generation = 0;
        quint64 discoveryGeneration = 0;
        QString discoveryEndpoint;  // Для TagsDiscovery
    };
    QMap<QNetworkReply*, RequestInfo> m_pendingRequests;
    
    // Состояние discovery
    struct DiscoveryState {
        QString baseUrl;
        QStringList endpointsToTry;
        int currentIndex = 0;
        bool active = false;
    };
    DiscoveryState m_discoveryState;
    
    bool m_isLoading = false;
    QString m_currentApi;
    QString m_currentTag;
    QString m_errorMessage;
    quint64 m_requestGeneration = 0;
    quint64 m_discoveryGeneration = 0;
    
    // Очередь запросов для контроля параллельных запросов
    struct QueuedRequest {
        QString apiId;
        QString category;
        bool nsfw;
        RequestType type;
    };
    QList<QueuedRequest> m_requestQueue;
    // Константы вынесены в Constants.h
    bool m_processingQueue = false;  // Защита от рекурсивных вызовов processRequestQueue
    
    /**
     * Обработать очередь запросов (запустить следующий запрос, если есть место)
     */
    void processRequestQueue();
};

Q_DECLARE_METATYPE(ImageInfo)

#endif // APIMANAGER_H
