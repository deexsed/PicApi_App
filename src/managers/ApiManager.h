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
    QString urlHash;  // Кэшированный SHA256 хэш URL для производительности
};

/**
 * Менеджер API запросов.
 * Использует ApiProviderRegistry для работы с любым зарегистрированным API.
 */
class ResourceManager;

class ApiManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool isLoading READ isLoading NOTIFY isLoadingChanged)
    Q_PROPERTY(QString currentApi READ currentApi WRITE setCurrentApi NOTIFY currentApiChanged)
    Q_PROPERTY(QString currentTag READ currentTag WRITE setCurrentTag NOTIFY currentTagChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    
public:
    explicit ApiManager(QObject *parent = nullptr);
    ~ApiManager() override = default;
    
    // Установить ResourceManager для асинхронных операций
    void setResourceManager(ResourceManager *resourceManager);
    
    bool isLoading() const { return m_isLoading; }
    QString currentApi() const { return m_currentApi; }
    QString currentTag() const { return m_currentTag; }
    QString errorMessage() const { return m_errorMessage; }
    
    void setCurrentApi(const QString &api);
    void setCurrentTag(const QString &tag);
    
    // ========== Основные методы API ==========
    
    /**
     * Получить изображение из указанного API
     */
    Q_INVOKABLE void fetchImage(const QString &apiId, const QString &category = QString(), bool nsfw = false);
    
    /**
     * Получить несколько изображений из указанного API
     */
    Q_INVOKABLE void fetchImages(const QString &apiId, int count = 10, const QString &category = QString(), bool nsfw = false);
    
    /**
     * Получить изображения из всех включенных API
     */
    Q_INVOKABLE void fetchFromEnabledApis(const QStringList &enabledApis, int countPerApi = 5, bool nsfw = false);
    
    /**
     * Отменить все запросы
     */
    Q_INVOKABLE void cancelAllRequests();
    
    // ========== Информация о провайдерах ==========
    
    /**
     * Получить список всех доступных провайдеров
     */
    Q_INVOKABLE QVariantList getAvailableProviders() const;
    
    /**
     * Получить категории/теги для указанного API
     */
    Q_INVOKABLE QStringList getCategories(const QString &apiId) const;
    
    /**
     * Загрузить теги с API (если поддерживается)
     * Результат приходит через сигнал tagsReceived
     */
    Q_INVOKABLE void fetchTags(const QString &apiId);
    
    /**
     * Проверить, поддерживает ли API загрузку тегов
     */
    Q_INVOKABLE bool supportsTagsFetch(const QString &apiId) const;
    
    /**
     * Автоматический поиск тегов по базовому URL
     * Пробует стандартные эндпоинты: /tags, /endpoints, /categories и т.д.
     * Результат приходит через сигнал tagsDiscovered
     */
    Q_INVOKABLE void discoverTags(const QString &baseUrl);
    
    /**
     * Отменить поиск тегов
     */
    Q_INVOKABLE void cancelTagsDiscovery();
    
    /**
     * Получить информацию о провайдере
     */
    Q_INVOKABLE QVariantMap getProviderInfo(const QString &apiId) const;
    
    // ========== Управление API ключами ==========
    
    /**
     * Получить API ключ для указанного провайдера
     */
    Q_INVOKABLE QString getApiKey(const QString &apiId) const;
    
    /**
     * Установить API ключ для указанного провайдера
     */
    Q_INVOKABLE void setApiKey(const QString &apiId, const QString &apiKey);
    
    /**
     * Получить username для BasicAuth
     */
    Q_INVOKABLE QString getUsername(const QString &apiId) const;
    
    /**
     * Установить username для BasicAuth
     */
    Q_INVOKABLE void setUsername(const QString &apiId, const QString &username);
    
    /**
     * Получить password для BasicAuth
     */
    Q_INVOKABLE QString getPassword(const QString &apiId) const;
    
    /**
     * Установить password для BasicAuth
     */
    Q_INVOKABLE void setPassword(const QString &apiId, const QString &password);
    
    /**
     * Проверить, есть ли валидные credentials для API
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
    void apiKeyChanged(const QString &apiId);
    
private slots:
    void onNetworkReply(QNetworkReply *reply);
    
private:
    void setIsLoading(bool loading);
    void setErrorMessage(const QString &error);
    
    /**
     * Шифрование пароля для безопасного хранения
     */
    QByteArray encryptPassword(const QString &password) const;
    
    /**
     * Дешифрование пароля
     */
    QString decryptPassword(const QByteArray &encrypted) const;
    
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
        bool nsfw;
        RequestType type = RequestType::Image;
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
    int m_activeRequests = 0;
    
    // Очередь запросов для контроля параллельных запросов
    struct QueuedRequest {
        QString apiId;
        QString category;
        bool nsfw;
        RequestType type;
    };
    QList<QueuedRequest> m_requestQueue;
    static constexpr int MAX_CONCURRENT_REQUESTS = 10;  // Максимум параллельных запросов
    bool m_processingQueue = false;  // Защита от рекурсивных вызовов processRequestQueue
    
    /**
     * Обработать очередь запросов (запустить следующий запрос, если есть место)
     */
    void processRequestQueue();
};

Q_DECLARE_METATYPE(ImageInfo)

#endif // APIMANAGER_H
