#ifndef APIPROVIDER_H
#define APIPROVIDER_H

#include <QString>
#include <QStringList>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUrl>
#include <QUrlQuery>
#include <QRegularExpression>
#include <QMap>
#include <QNetworkRequest>

/**
 * Тип аутентификации API
 */
enum class AuthType {
    None,           // Без аутентификации
    ApiKeyHeader,   // API ключ в заголовке (например "X-API-Key: xxx")
    ApiKeyQuery,    // API ключ в query параметре (например "?api_key=xxx")
    BearerToken,    // Bearer токен в Authorization заголовке
    BasicAuth,      // Basic аутентификация (username:password)
    CustomHeader    // Кастомный заголовок
};

/**
 * Конфигурация аутентификации
 */
struct AuthConfig {
    AuthType type = AuthType::None;
    
    // Для ApiKeyHeader / CustomHeader
    QString headerName;             // Имя заголовка (например "X-API-Key", "Authorization")
    QString headerValuePrefix;      // Префикс значения (например "Bearer ", "Token ")
    
    // Для ApiKeyQuery
    QString queryParamName;         // Имя query параметра (например "api_key", "token")
    
    // Идентификатор ключа/токена в системном хранилище
    QString settingsKey;            // Также используется для миграции из QSettings
    
    // Для BasicAuth
    QString usernameSettingsKey;    // Ключ в QSettings для username
    QString passwordSettingsKey;    // Идентификатор пароля в системном хранилище
    
    // Дополнительные заголовки (всегда отправляются)
    QMap<QString, QString> extraHeaders;  // Например {"Accept": "application/json"}
    
    /**
     * Проверить, требуется ли API ключ
     */
    bool requiresCredentials() const {
        return type != AuthType::None;
    }
    
    /**
     * Получить человекочитаемое описание типа аутентификации
     */
    QString getTypeDescription() const {
        switch (type) {
            case AuthType::None: return "No authentication";
            case AuthType::ApiKeyHeader: return "API Key (Header)";
            case AuthType::ApiKeyQuery: return "API Key (Query)";
            case AuthType::BearerToken: return "Bearer Token";
            case AuthType::BasicAuth: return "Basic Auth";
            case AuthType::CustomHeader: return "Custom Header";
        }
        return "Unknown";
    }
};

/**
 * Декларативная конфигурация API провайдера.
 * Для добавления нового API достаточно создать новую конфигурацию.
 */
struct ApiProvider {
    // Идентификация
    QString id;                     // Уникальный ID (например "waifu.pics")
    QString name;                   // Отображаемое имя
    QString baseUrl;                // Базовый URL API
    QString description;            // Описание API
    QString documentationUrl;       // Ссылка на документацию
    
    // Endpoint конфигурация
    QString imageEndpoint;          // Шаблон endpoint для изображений
                                    // Плейсхолдеры: {type}, {category}, {tag}, {count}
    QString tagsEndpoint;           // Endpoint для получения тегов (опционально)
    QString tagsListPath;           // JSON path для списка тегов в ответе
    QString tagNamePath;            // JSON path для названия тега (если теги - объекты)
    QString httpMethod = "GET";     // HTTP метод (GET, POST)
    
    // SFW/NSFW настройки
    bool supportsNsfw = false;      // Поддерживает ли NSFW
    QString sfwType = "sfw";        // Значение для SFW в endpoint
    QString nsfwType = "nsfw";      // Значение для NSFW в endpoint
    
    // Парсинг JSON ответа (JSON path с поддержкой массивов)
    QString imageUrlPath;           // Путь к URL изображения
    QString ratingPath;             // Путь к рейтингу (опционально)
    QString tagsPath;               // Путь к тегам в ответе (опционально)
    QStringList nsfwRatings;        // Какие значения рейтинга считать NSFW
    
    // Аутентификация
    AuthConfig auth;                // Конфигурация аутентификации
    
    // Теги/категории
    QStringList categories;         // Доступные категории/теги
    
    // Статус
    bool enabled = true;            // Включен ли провайдер
    bool isBuiltIn = true;          // Встроенный или пользовательский
    
    // Методы для работы с провайдером
    
    /**
     * Построить URL для запроса изображений
     */
    QUrl buildImageUrl(const QString &category = QString(), bool nsfw = false, int count = 1) const {
        QString endpoint = imageEndpoint;
        QString type = nsfw ? nsfwType : sfwType;
        
        endpoint.replace("{type}", type);
        endpoint.replace("{category}", category);
        endpoint.replace("{tag}", category);
        endpoint.replace("{count}", QString::number(count));
        
        return QUrl(baseUrl + endpoint);
    }
    
    /**
     * Применить аутентификацию к сетевому запросу
     * @param request - запрос для модификации
     * @param apiKey - значение API ключа/токена
     * @param username - имя пользователя (для BasicAuth)
     * @param password - пароль (для BasicAuth)
     */
    void applyAuth(QNetworkRequest &request, 
                   const QString &apiKey = QString(),
                   const QString &username = QString(),
                   const QString &password = QString()) const {
        
        // Добавляем дополнительные заголовки
        for (auto it = auth.extraHeaders.constBegin(); it != auth.extraHeaders.constEnd(); ++it) {
            request.setRawHeader(it.key().toUtf8(), it.value().toUtf8());
        }
        
        // Применяем основную аутентификацию
        switch (auth.type) {
            case AuthType::None:
                break;
                
            case AuthType::ApiKeyHeader:
                if (!apiKey.isEmpty()) {
                    QString value = auth.headerValuePrefix + apiKey;
                    request.setRawHeader(auth.headerName.toUtf8(), value.toUtf8());
                }
                break;
                
            case AuthType::ApiKeyQuery: {
                // Добавляем ключ в URL
                QUrl url = request.url();
                QUrlQuery query(url);
                query.addQueryItem(auth.queryParamName, apiKey);
                url.setQuery(query);
                request.setUrl(url);
                break;
            }
                
            case AuthType::BearerToken:
                if (!apiKey.isEmpty()) {
                    request.setRawHeader("Authorization", ("Bearer " + apiKey).toUtf8());
                }
                break;
                
            case AuthType::BasicAuth:
                if (!username.isEmpty()) {
                    QString credentials = username + ":" + password;
                    QByteArray encoded = credentials.toUtf8().toBase64();
                    request.setRawHeader("Authorization", "Basic " + encoded);
                }
                break;
                
            case AuthType::CustomHeader:
                if (!apiKey.isEmpty()) {
                    QString value = auth.headerValuePrefix + apiKey;
                    request.setRawHeader(auth.headerName.toUtf8(), value.toUtf8());
                }
                break;
        }
    }
    
    /**
     * Проверить, требуется ли аутентификация
     */
    bool requiresAuth() const {
        return auth.requiresCredentials();
    }
    
    /**
     * Получить ключ настроек для API ключа
     */
    QString getApiKeySettingsKey() const {
        if (!auth.settingsKey.isEmpty()) {
            return auth.settingsKey;
        }
        return "api/" + id + "/apiKey";
    }
    
    /**
     * Извлечь URL изображения из JSON ответа используя path
     */
    QString extractImageUrl(const QJsonDocument &doc) const {
        return extractJsonValue(doc, imageUrlPath).toString();
    }
    
    /**
     * Определить является ли изображение NSFW по рейтингу
     */
    bool isNsfwByRating(const QJsonDocument &doc) const {
        if (ratingPath.isEmpty() || nsfwRatings.isEmpty()) {
            return false;
        }
        QString rating = extractJsonValue(doc, ratingPath).toString();
        return nsfwRatings.contains(rating, Qt::CaseInsensitive);
    }
    
    /**
     * Извлечь значение из JSON по пути
     * Поддерживает: "key", "key.subkey", "key[0]", "key[0].subkey"
     */
    static QJsonValue extractJsonValue(const QJsonDocument &doc, const QString &path) {
        if (path.isEmpty()) return QJsonValue();
        
        QJsonValue current;
        if (doc.isObject()) {
            current = doc.object();
        } else if (doc.isArray()) {
            current = doc.array();
        } else {
            return QJsonValue();
        }
        
        QStringList parts = path.split('.');
        
        for (const QString &part : parts) {
            // Проверяем на индекс массива: key[0]
            static QRegularExpression arrayPattern(R"((\w+)\[(\d+)\])");
            QRegularExpressionMatch match = arrayPattern.match(part);
            
            if (match.hasMatch()) {
                QString key = match.captured(1);
                int index = match.captured(2).toInt();
                
                if (!key.isEmpty() && current.isObject()) {
                    current = current.toObject().value(key);
                }
                
                if (current.isArray()) {
                    QJsonArray arr = current.toArray();
                    if (index < arr.size()) {
                        current = arr.at(index);
                    } else {
                        return QJsonValue();
                    }
                }
            } else {
                // Просто ключ или индекс
                bool isIndex = false;
                int index = part.toInt(&isIndex);
                
                if (isIndex && part == QString::number(index) && current.isArray()) {
                    QJsonArray arr = current.toArray();
                    if (index < arr.size()) {
                        current = arr.at(index);
                    } else {
                        return QJsonValue();
                    }
                } else if (current.isObject()) {
                    current = current.toObject().value(part);
                } else {
                    return QJsonValue();
                }
            }
        }
        
        return current;
    }
};

/**
 * Реестр всех API провайдеров.
 * Singleton для доступа к конфигурациям провайдеров.
 */
class ApiProviderRegistry {
public:
    static ApiProviderRegistry& instance() {
        static ApiProviderRegistry registry;
        return registry;
    }
    
    /**
     * Получить провайдер по ID
     */
    const ApiProvider* getProvider(const QString &id) const {
        auto it = m_providers.find(id);
        return (it != m_providers.end()) ? &it.value() : nullptr;
    }
    
    /**
     * Получить все провайдеры
     */
    QList<ApiProvider> getAllProviders() const {
        return m_providers.values();
    }
    
    /**
     * Получить ID всех провайдеров
     */
    QStringList getProviderIds() const {
        return m_providers.keys();
    }
    
    /**
     * Зарегистрировать провайдер
     */
    void registerProvider(const ApiProvider &provider) {
        m_providers[provider.id] = provider;
    }
    
private:
    ApiProviderRegistry() {
        initializeBuiltInProviders();
    }
    
    void initializeBuiltInProviders() {
        // ========== WAIFU.PICS ==========
        {
            ApiProvider p;
            p.id = "waifu.pics";
            p.name = "Waifu.pics";
            p.baseUrl = "https://api.waifu.pics";
            p.imageEndpoint = "/{type}/{category}";
            p.supportsNsfw = true;
            p.sfwType = "sfw";
            p.nsfwType = "nsfw";
            p.imageUrlPath = "url";
            p.categories = {
                // SFW
                "waifu", "neko", "shinobu", "megumin", "bully", "cuddle", "cry", 
                "hug", "awoo", "kiss", "lick", "pat", "smug", "bonk", "yeet", 
                "blush", "smile", "wave", "highfive", "handhold", "nom", "bite", 
                "glomp", "slap", "kill", "kick", "happy", "wink", "poke", "dance", "cringe"
            };
            registerProvider(p);
        }
        
        // ========== NEKOS.BEST ==========
        {
            ApiProvider p;
            p.id = "nekos.best";
            p.name = "Nekos.best";
            p.baseUrl = "https://nekos.best/api/v2";
            p.imageEndpoint = "/{category}";
            p.tagsEndpoint = "/endpoints";
            p.tagsListPath = "";  // Ключи корневого объекта = названия эндпоинтов
            p.supportsNsfw = false;
            p.imageUrlPath = "results[0].url";
            p.categories = {
                "neko", "husbando", "kitsune", "waifu",
                "baka", "bite", "blush", "bored", "cry", "cuddle", "dance",
                "facepalm", "feed", "handhold", "handshake", "happy", "highfive",
                "hug", "kick", "kiss", "laugh", "lurk", "nod", "nom", "nope",
                "pat", "peck", "poke", "pout", "punch", "shoot", "shrug",
                "slap", "sleep", "smile", "smug", "stare", "think", "thumbsup",
                "tickle", "wave", "wink", "yawn", "yeet"
            };
            registerProvider(p);
        }
        
        // ========== NEKOS API (v4) ==========
        {
            ApiProvider p;
            p.id = "nekos.api";
            p.name = "Nekos API";
            p.baseUrl = "https://api.nekosapi.com/v4";
            p.imageEndpoint = "/images/random?limit=1&rating={type}";
            p.tagsEndpoint = "/tags";
            p.tagsListPath = "items";
            p.tagNamePath = "name";
            p.supportsNsfw = true;
            p.sfwType = "safe";
            p.nsfwType = "explicit";
            p.imageUrlPath = "value[0].url";
            p.ratingPath = "value[0].rating";
            p.nsfwRatings = {"explicit", "suggestive", "borderline"};
            p.categories = {
                "girl", "boy", "neko", "catgirl", "foxgirl", "waifu",
                "dress", "school_uniform", "maid", "swimsuit", "bikini",
                "pink_hair", "blue_hair", "brown_hair", "black_hair", "white_hair",
                "flowers", "beach", "rain", "night", "cute"
            };
            registerProvider(p);
        }
        
        // ========== NEKOSIA ==========
        {
            ApiProvider p;
            p.id = "nekosia";
            p.name = "Nekosia";
            p.baseUrl = "https://api.nekosia.cat/api/v1";
            p.imageEndpoint = "/images/{category}";
            p.tagsEndpoint = "/tags";
            p.tagsListPath = "tags";
            p.supportsNsfw = false;
            p.imageUrlPath = "image.original.url";
            p.ratingPath = "rating";
            p.nsfwRatings = {"nsfw", "questionable"};
            p.categories = {
                "catgirl", "foxgirl", "wolf-girl", "animal-ears",
                "nekomimi", "kemonomimi", "cute", "kawaii"
            };
            registerProvider(p);
        }
        
        // ========== WAIFU.IT (пример API с аутентификацией) ==========
        // Закомментировано, так как требует API ключ
        /*
        {
            ApiProvider p;
            p.id = "waifu.it";
            p.name = "Waifu.it";
            p.baseUrl = "https://waifu.it/api";
            p.imageEndpoint = "/v4/{category}";
            p.documentationUrl = "https://docs.waifu.it";
            p.supportsNsfw = false;
            p.imageUrlPath = "url";
            
            // Аутентификация через заголовок
            p.auth.type = AuthType::ApiKeyHeader;
            p.auth.headerName = "Authorization";
            p.auth.headerValuePrefix = "";  // Ключ передается напрямую
            p.auth.settingsKey = "api/waifu.it/apiKey";
            
            p.categories = {"angry", "baka", "bite", "blush", "cry", "hug", "kiss", "waifu"};
            p.enabled = false;  // Отключен по умолчанию
            registerProvider(p);
        }
        */
        
        // ========== ЛЕГКО ДОБАВИТЬ НОВЫЙ API ==========
        // Просто скопируй блок выше и измени параметры!
        // 
        // ПРИМЕРЫ АУТЕНТИФИКАЦИИ:
        //
        // 1. API ключ в заголовке:
        //    p.auth.type = AuthType::ApiKeyHeader;
        //    p.auth.headerName = "X-API-Key";
        //    p.auth.settingsKey = "api/myapi/apiKey";
        //
        // 2. API ключ в query параметре:
        //    p.auth.type = AuthType::ApiKeyQuery;
        //    p.auth.queryParamName = "api_key";
        //    p.auth.settingsKey = "api/myapi/apiKey";
        //
        // 3. Bearer токен:
        //    p.auth.type = AuthType::BearerToken;
        //    p.auth.settingsKey = "api/myapi/token";
        //
        // 4. Basic аутентификация:
        //    p.auth.type = AuthType::BasicAuth;
        //    p.auth.usernameSettingsKey = "api/myapi/username";
        //    p.auth.passwordSettingsKey = "api/myapi/password";
        //
        // 5. Дополнительные заголовки (для любого типа):
        //    p.auth.extraHeaders["Accept"] = "application/json";
        //    p.auth.extraHeaders["User-Agent"] = "MyApp/1.0";
        //
        // Никаких других изменений в коде не требуется!
    }
    
    QMap<QString, ApiProvider> m_providers;
};

#endif // APIPROVIDER_H

