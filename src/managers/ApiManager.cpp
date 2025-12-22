#include "ApiManager.h"
#include "ResourceManager.h"
#include <QCryptographicHash>
#include <QRegularExpression>
#include <QSettings>
#include <QRandomGenerator>
#include <QTimer>
#include <QStandardPaths>
#include <QSysInfo>

ApiManager::ApiManager(QObject *parent)
    : QObject(parent)
    , m_networkManager(std::make_unique<QNetworkAccessManager>(this))
{
    connect(m_networkManager.get(), &QNetworkAccessManager::finished,
            this, &ApiManager::onNetworkReply);
}

void ApiManager::setCurrentApi(const QString &api)
{
    if (m_currentApi != api) {
        m_currentApi = api;
        emit currentApiChanged();
    }
}

void ApiManager::setCurrentTag(const QString &tag)
{
    if (m_currentTag != tag) {
        m_currentTag = tag;
        emit currentTagChanged();
    }
}

void ApiManager::setIsLoading(bool loading)
{
    if (m_isLoading != loading) {
        m_isLoading = loading;
        emit isLoadingChanged();
    }
}

void ApiManager::setErrorMessage(const QString &error)
{
    m_errorMessage = error;
    emit errorMessageChanged();
    if (!error.isEmpty()) {
        emit requestError(error);
    }
}

// ========== Основные методы API ==========

void ApiManager::fetchImage(const QString &apiId, const QString &category, bool nsfw)
{
    fetchFromProvider(apiId, category, nsfw);
}

void ApiManager::fetchImages(const QString &apiId, int count, const QString &category, bool nsfw)
{
    for (int i = 0; i < count; ++i) {
        fetchFromProvider(apiId, category, nsfw);
    }
}

void ApiManager::fetchFromEnabledApis(const QStringList &enabledApis, int countPerApi, bool nsfw)
{
    if (enabledApis.isEmpty()) {
        setErrorMessage("No API sources enabled");
        return;
    }
    
    for (int i = 0; i < countPerApi; ++i) {
        for (const QString &apiId : enabledApis) {
            fetchFromProvider(apiId, QString(), nsfw);
        }
    }
}

void ApiManager::setResourceManager(ResourceManager *resourceManager)
{
    m_resourceManager = resourceManager;
}

void ApiManager::cancelAllRequests()
{
    for (auto it = m_pendingRequests.begin(); it != m_pendingRequests.end(); ++it) {
        it.key()->abort();
    }
    m_pendingRequests.clear();
    m_requestQueue.clear();  // Очистить очередь запросов
    m_activeRequests = 0;
    setIsLoading(false);
}

// ========== Информация о провайдерах ==========

QVariantList ApiManager::getAvailableProviders() const
{
    QVariantList result;
    
    for (const ApiProvider &provider : ApiProviderRegistry::instance().getAllProviders()) {
        QVariantMap info;
        info["id"] = provider.id;
        info["name"] = provider.name;
        info["baseUrl"] = provider.baseUrl;
        info["description"] = provider.description;
        info["documentationUrl"] = provider.documentationUrl;
        info["supportsNsfw"] = provider.supportsNsfw;
        info["requiresAuth"] = provider.requiresAuth();
        info["authType"] = provider.auth.getTypeDescription();
        info["apiKeySettingsKey"] = provider.getApiKeySettingsKey();
        info["categories"] = provider.categories;
        info["isBuiltIn"] = provider.isBuiltIn;
        info["enabled"] = provider.enabled;
        result.append(info);
    }
    
    return result;
}

QStringList ApiManager::getCategories(const QString &apiId) const
{
    // Сначала проверяем кастомные теги (загруженные с API)
    QSettings settings;
    QString key = QString("api/%1/customTags").arg(apiId);
    if (settings.contains(key)) {
        QStringList customTags = settings.value(key).toStringList();
        if (!customTags.isEmpty()) {
            return customTags;
        }
    }
    
    // Иначе возвращаем хардкоженные
    const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(apiId);
    if (provider) {
        return provider->categories;
    }
    return {};
}

bool ApiManager::supportsTagsFetch(const QString &apiId) const
{
    const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(apiId);
    return provider && !provider->tagsEndpoint.isEmpty();
}

void ApiManager::fetchTags(const QString &apiId)
{
    const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(apiId);
    if (!provider) {
        setErrorMessage(QString("Unknown API provider: %1").arg(apiId));
        return;
    }
    
    if (provider->tagsEndpoint.isEmpty()) {
        // Провайдер не поддерживает загрузку тегов, возвращаем хардкоженные
        emit tagsReceived(apiId, provider->categories);
        return;
    }
    
    // Запросы тегов также используют очередь для контроля параллельных запросов
    if (m_activeRequests >= MAX_CONCURRENT_REQUESTS) {
        QueuedRequest queued;
        queued.apiId = apiId;
        queued.category = QString();
        queued.nsfw = false;
        queued.type = RequestType::Tags;
        m_requestQueue.append(queued);
        setIsLoading(true);
        return;
    }
    
    // Выполнить запрос тегов сразу
    executeTagsRequest(apiId);
}

void ApiManager::discoverTags(const QString &baseUrl)
{
    if (baseUrl.isEmpty()) {
        emit tagsDiscoveryFailed(baseUrl);
        return;
    }
    
    // Отменяем предыдущий поиск
    cancelTagsDiscovery();
    
    // Стандартные эндпоинты для поиска тегов
    m_discoveryState.endpointsToTry = {
        "/tags",
        "/api/tags",
        "/api/v1/tags",
        "/api/v2/tags",
        "/api/v3/tags",
        "/api/v4/tags",
        "/endpoints",
        "/api/endpoints",
        "/categories",
        "/api/categories",
        "/api/v1/categories",
        "/api/v2/categories",
        "/types",
        "/api/types",
        "/list",
        "/api/list",
        "/sfw",           // waifu.pics style
        "/img/sfw",
        "/images/tags",
        "/images/categories",
        ""                // Попробовать корень API
    };
    
    m_discoveryState.baseUrl = baseUrl.endsWith('/') ? baseUrl.chopped(1) : baseUrl;
    m_discoveryState.currentIndex = 0;
    m_discoveryState.active = true;
    
    emit tagsDiscoveryProgress(baseUrl, 0, m_discoveryState.endpointsToTry.size());
    
    tryNextTagsEndpoint();
}

void ApiManager::cancelTagsDiscovery()
{
    m_discoveryState.active = false;
    
    // Отменяем все discovery запросы
    for (auto it = m_pendingRequests.begin(); it != m_pendingRequests.end(); ) {
        if (it.value().type == RequestType::TagsDiscovery) {
            it.key()->abort();
            it = m_pendingRequests.erase(it);
        } else {
            ++it;
        }
    }
}

void ApiManager::tryNextTagsEndpoint()
{
    if (!m_discoveryState.active) {
        return;
    }
    
    if (m_discoveryState.currentIndex >= m_discoveryState.endpointsToTry.size()) {
        // Все эндпоинты проверены, ничего не найдено
        m_discoveryState.active = false;
        emit tagsDiscoveryFailed(m_discoveryState.baseUrl);
        return;
    }
    
    QString endpoint = m_discoveryState.endpointsToTry.at(m_discoveryState.currentIndex);
    QString fullUrl = m_discoveryState.baseUrl + endpoint;
    
    emit tagsDiscoveryProgress(m_discoveryState.baseUrl, 
                               m_discoveryState.currentIndex + 1, 
                               m_discoveryState.endpointsToTry.size());
    
    QUrl url(fullUrl);
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, "PicAPI/1.0");
    request.setRawHeader("Accept", "application/json");
    
    QNetworkReply *reply = m_networkManager->get(request);
    
    RequestInfo info;
    info.apiId = m_discoveryState.baseUrl;
    info.type = RequestType::TagsDiscovery;
    info.discoveryEndpoint = endpoint;
    m_pendingRequests[reply] = info;
    
    ++m_activeRequests;
    setIsLoading(true);
}

QVariantMap ApiManager::getProviderInfo(const QString &apiId) const
{
    const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(apiId);
    if (!provider) {
        return {};
    }
    
    QVariantMap info;
    info["id"] = provider->id;
    info["name"] = provider->name;
    info["baseUrl"] = provider->baseUrl;
    info["description"] = provider->description;
    info["documentationUrl"] = provider->documentationUrl;
    info["imageEndpoint"] = provider->imageEndpoint;
    info["imageUrlPath"] = provider->imageUrlPath;
    info["supportsNsfw"] = provider->supportsNsfw;
    info["sfwType"] = provider->sfwType;
    info["nsfwType"] = provider->nsfwType;
    info["requiresAuth"] = provider->requiresAuth();
    info["authType"] = provider->auth.getTypeDescription();
    info["apiKeySettingsKey"] = provider->getApiKeySettingsKey();
    info["categories"] = provider->categories;
    info["isBuiltIn"] = provider->isBuiltIn;
    info["enabled"] = provider->enabled;
    info["supportsTagsFetch"] = !provider->tagsEndpoint.isEmpty();
    info["tagsEndpoint"] = provider->tagsEndpoint;
    
    return info;
}

// ========== Внутренние методы ==========

void ApiManager::fetchFromProvider(const QString &apiId, const QString &category, bool nsfw)
{
    // Если достигнут лимит параллельных запросов, добавить в очередь
    if (m_activeRequests >= MAX_CONCURRENT_REQUESTS) {
        QueuedRequest queued;
        queued.apiId = apiId;
        queued.category = category;
        queued.nsfw = nsfw;
        queued.type = RequestType::Image;
        m_requestQueue.append(queued);
        setIsLoading(true);
        return;
    }
    
    // Иначе выполнить запрос сразу
    executeRequest(apiId, category, nsfw);
}

void ApiManager::executeRequest(const QString &apiId, const QString &category, bool nsfw)
{
    const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(apiId);
    if (!provider) {
        setErrorMessage(QString("Unknown API provider: %1").arg(apiId));
        // Уменьшаем счетчик активных запросов, так как запрос не был выполнен
        if (m_activeRequests > 0) {
            --m_activeRequests;
        }
        processRequestQueue();
        return;
    }
    
    if (!provider->enabled) {
        // Уменьшаем счетчик активных запросов, так как запрос не был выполнен
        if (m_activeRequests > 0) {
            --m_activeRequests;
        }
        processRequestQueue();
        return;
    }
    
    // Проверяем аутентификацию если требуется
    QString apiKey;
    QString username, password;
    
    if (provider->requiresAuth()) {
        apiKey = getApiKey(apiId);
        
        if (provider->auth.type == AuthType::BasicAuth) {
            username = getUsername(apiId);
            password = getPassword(apiId);
            if (username.isEmpty()) {
                setErrorMessage(QString("API %1 requires authentication. Please set credentials in settings.").arg(provider->name));
                // Уменьшаем счетчик активных запросов, так как запрос не был выполнен
                if (m_activeRequests > 0) {
                    --m_activeRequests;
                }
                processRequestQueue();
                return;
            }
        } else if (apiKey.isEmpty()) {
            setErrorMessage(QString("API %1 requires an API key. Please set it in settings.").arg(provider->name));
            // Уменьшаем счетчик активных запросов, так как запрос не был выполнен
            if (m_activeRequests > 0) {
                --m_activeRequests;
            }
            processRequestQueue();
            return;
        }
    }
    
    // Проверяем NSFW настройки для этого API
    QSettings settings;
    bool apiNsfwEnabled = settings.value(QString("api/%1/nsfwEnabled").arg(apiId), false).toBool();
    bool actualNsfw = provider->supportsNsfw && nsfw && apiNsfwEnabled;
    
    // Получаем включенные категории для API
    QStringList enabledCategories = settings.value(QString("api/%1/enabledCategories").arg(apiId)).toStringList();
    
    // Фильтруем категории
    QStringList availableCategories = provider->categories;
    
    // Если список пуст - все включены
    // Если содержит "__none__" - используем все (нет выбора = все)
    if (!enabledCategories.isEmpty() && !enabledCategories.contains("__none__")) {
        availableCategories.clear();
        for (const QString &cat : provider->categories) {
            if (enabledCategories.contains(cat)) {
                availableCategories.append(cat);
            }
        }
        // Если после фильтрации нет категорий - используем все
        if (availableCategories.isEmpty()) {
            availableCategories = provider->categories;
        }
    }
    
    // Если категория не указана и endpoint требует категорию - выбираем случайную из включенных
    QString actualCategory = category;
    if (actualCategory.isEmpty() && !availableCategories.isEmpty()) {
        // Проверяем, требует ли endpoint категорию
        if (provider->imageEndpoint.contains("{category}") || provider->imageEndpoint.contains("{tag}")) {
            int randomIndex = QRandomGenerator::global()->bounded(availableCategories.size());
            actualCategory = availableCategories.at(randomIndex);
        }
    }
    
    QUrl url = provider->buildImageUrl(actualCategory, actualNsfw);
    
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Accept", "application/json");
    request.setRawHeader("User-Agent", "PicapiApp/1.0");
    
    // Применяем аутентификацию
    provider->applyAuth(request, apiKey, username, password);
    
    QNetworkReply *reply = m_networkManager->get(request);
    
    RequestInfo info;
    info.apiId = apiId;
    info.category = actualCategory;
    info.nsfw = actualNsfw;
    m_pendingRequests.insert(reply, info);
    
    ++m_activeRequests;
    setIsLoading(true);
    emit requestStarted();
}

void ApiManager::processRequestQueue()
{
    // Защита от рекурсивных вызовов
    if (m_processingQueue) {
        return;
    }
    m_processingQueue = true;
    
    // Обработать очередь запросов, пока есть место и запросы в очереди
    // Ограничиваем количество обрабатываемых запросов за один вызов, чтобы не блокировать поток
    int processed = 0;
    const int MAX_PROCESS_PER_CALL = 5;  // Максимум запросов за один вызов
    
    while (m_activeRequests < MAX_CONCURRENT_REQUESTS && !m_requestQueue.isEmpty() && processed < MAX_PROCESS_PER_CALL) {
        QueuedRequest queued = m_requestQueue.takeFirst();
        if (queued.type == RequestType::Tags) {
            executeTagsRequest(queued.apiId);
        } else {
            executeRequest(queued.apiId, queued.category, queued.nsfw);
        }
        ++processed;
    }
    
    m_processingQueue = false;
    
    // Если очередь пуста и нет активных запросов, сбросить флаг загрузки
    if (m_activeRequests == 0 && m_requestQueue.isEmpty()) {
        setIsLoading(false);
    }
    
    // Если в очереди еще есть запросы, запланировать следующую обработку через QTimer::singleShot
    // Это предотвратит блокировку потока и рекурсивные вызовы
    if (!m_requestQueue.isEmpty() && m_activeRequests < MAX_CONCURRENT_REQUESTS) {
        QTimer::singleShot(10, this, [this]() {
            processRequestQueue();
        });
    }
}

void ApiManager::executeTagsRequest(const QString &apiId)
{
    const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(apiId);
    if (!provider) {
        setErrorMessage(QString("Unknown API provider: %1").arg(apiId));
        // Уменьшаем счетчик активных запросов, так как запрос не был выполнен
        if (m_activeRequests > 0) {
            --m_activeRequests;
        }
        processRequestQueue();
        return;
    }
    
    if (provider->tagsEndpoint.isEmpty()) {
        // Провайдер не поддерживает загрузку тегов, возвращаем хардкоженные
        emit tagsReceived(apiId, provider->categories);
        // Уменьшаем счетчик активных запросов, так как запрос не был выполнен
        if (m_activeRequests > 0) {
            --m_activeRequests;
        }
        processRequestQueue();
        return;
    }
    
    // Выполнить запрос тегов
    QUrl url(provider->baseUrl + provider->tagsEndpoint);
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, "PicAPI/1.0");
    
    // Применяем аутентификацию если требуется
    if (provider->requiresAuth()) {
        QString apiKey = getApiKey(apiId);
        QString username = getUsername(apiId);
        QString password = getPassword(apiId);
        provider->applyAuth(request, apiKey, username, password);
    }
    
    QNetworkReply *reply = m_networkManager->get(request);
    
    RequestInfo info;
    info.apiId = apiId;
    info.type = RequestType::Tags;
    m_pendingRequests[reply] = info;
    
    ++m_activeRequests;
    setIsLoading(true);
    emit requestStarted();
}

void ApiManager::onNetworkReply(QNetworkReply *reply)
{
    try {
        // Сохранить данные и ошибку до deleteLater
        QNetworkReply::NetworkError error = QNetworkReply::NoError;
        QString errorString;
        QByteArray data;
        
        try {
            if (reply) {
                error = reply->error();
                errorString = reply->errorString();
                data = reply->readAll();
            }
        } catch (const std::exception &e) {
            qWarning() << "Exception reading network reply:" << e.what();
            error = QNetworkReply::UnknownNetworkError;
            errorString = QString("Exception: %1").arg(e.what());
        } catch (...) {
            qWarning() << "Unknown exception reading network reply";
            error = QNetworkReply::UnknownNetworkError;
            errorString = "Unknown exception";
        }
        
        if (reply) {
            reply->deleteLater();
        }
        
        --m_activeRequests;
        if (m_activeRequests < 0) {
            m_activeRequests = 0;
        }
        
        // Попробовать обработать очередь после завершения запроса
        try {
            processRequestQueue();
        } catch (const std::exception &e) {
            qWarning() << "Exception in processRequestQueue:" << e.what();
        } catch (...) {
            qWarning() << "Unknown exception in processRequestQueue";
        }
        
        auto it = m_pendingRequests.find(reply);
        if (it == m_pendingRequests.end()) {
            return;
        }
        
        RequestInfo reqInfo = it.value();
        m_pendingRequests.erase(it);
    
    // Обработка TagsDiscovery - отдельная логика (синхронная, так как быстрая)
    if (reqInfo.type == RequestType::TagsDiscovery) {
        if (error != QNetworkReply::NoError) {
            // Пробуем следующий эндпоинт
            m_discoveryState.currentIndex++;
            tryNextTagsEndpoint();
            return;
        }
        
        if (data.isEmpty()) {
            m_discoveryState.currentIndex++;
            tryNextTagsEndpoint();
            return;
        }
        
        // Парсинг JSON в фоновом потоке для TagsDiscovery
        if (m_resourceManager) {
            m_resourceManager->runInBackground([this, data, reqInfo]() {
                try {
                    QJsonParseError parseError;
                    QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
                    
                    if (parseError.error != QJsonParseError::NoError) {
                        // Не JSON - пробуем следующий
                        QTimer::singleShot(0, this, [this]() {
                            m_discoveryState.currentIndex++;
                            tryNextTagsEndpoint();
                        });
                        return;
                    }
                    
                    // Пробуем распарсить теги
                    QStringList tags;
                    try {
                        tags = parseTagsFromJson(doc);
                    } catch (const std::exception &e) {
                        qWarning() << "Exception in parseTagsFromJson:" << e.what();
                        tags = QStringList();
                    } catch (...) {
                        qWarning() << "Unknown exception in parseTagsFromJson";
                        tags = QStringList();
                    }
                    
                    QString discoveryEndpoint = reqInfo.discoveryEndpoint;
                    QString baseUrl = m_discoveryState.baseUrl;
                    
                    // Вернуться в главный поток для эмиссии сигналов
                    QTimer::singleShot(0, this, [this, tags, discoveryEndpoint, baseUrl]() {
                        if (tags.size() >= 3) {  // Минимум 3 тега для валидного результата
                            m_discoveryState.active = false;
                            emit tagsDiscovered(baseUrl, tags, discoveryEndpoint);
                        } else {
                            // Недостаточно тегов - пробуем следующий
                            m_discoveryState.currentIndex++;
                            tryNextTagsEndpoint();
                        }
                    });
                } catch (const std::exception &e) {
                    qWarning() << "Exception in TagsDiscovery handler:" << e.what();
                    QTimer::singleShot(0, this, [this]() {
                        m_discoveryState.currentIndex++;
                        tryNextTagsEndpoint();
                    });
                } catch (...) {
                    qWarning() << "Unknown exception in TagsDiscovery handler";
                    QTimer::singleShot(0, this, [this]() {
                        m_discoveryState.currentIndex++;
                        tryNextTagsEndpoint();
                    });
                }
            });
        } else {
            // Fallback на синхронный парсинг
            try {
                QJsonParseError parseError;
                QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
                
                if (parseError.error != QJsonParseError::NoError) {
                    m_discoveryState.currentIndex++;
                    tryNextTagsEndpoint();
                    return;
                }
                
                QStringList tags;
                try {
                    tags = parseTagsFromJson(doc);
                } catch (const std::exception &e) {
                    qWarning() << "Exception in parseTagsFromJson:" << e.what();
                    tags = QStringList();
                } catch (...) {
                    qWarning() << "Unknown exception in parseTagsFromJson";
                    tags = QStringList();
                }
                
                if (tags.size() >= 3) {
                    m_discoveryState.active = false;
                    emit tagsDiscovered(m_discoveryState.baseUrl, tags, reqInfo.discoveryEndpoint);
                } else {
                    m_discoveryState.currentIndex++;
                    tryNextTagsEndpoint();
                }
            } catch (const std::exception &e) {
                qWarning() << "Exception in TagsDiscovery handler (sync):" << e.what();
                m_discoveryState.currentIndex++;
                tryNextTagsEndpoint();
            } catch (...) {
                qWarning() << "Unknown exception in TagsDiscovery handler (sync)";
                m_discoveryState.currentIndex++;
                tryNextTagsEndpoint();
            }
        }
        return;
    }
    
    if (error != QNetworkReply::NoError) {
        setErrorMessage(QString("Network error (%1): %2").arg(reqInfo.apiId, errorString));
        emit requestFinished();
        return;
    }
    
    // Проверяем, что данные не пустые
    if (data.isEmpty()) {
        setErrorMessage(QString("Empty response from %1").arg(reqInfo.apiId));
        emit requestFinished();
        return;
    }
    
    // Парсинг JSON в фоновом потоке
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this, data, reqInfo]() {
            try {
                QJsonParseError parseError;
                QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
                
                if (parseError.error != QJsonParseError::NoError) {
                    // Вернуться в главный поток для установки ошибки
                    QString apiId = reqInfo.apiId;
                    QString errorStr = parseError.errorString();
                    int offset = parseError.offset;
                    QTimer::singleShot(0, this, [this, apiId, errorStr, offset]() {
                        setErrorMessage(QString("JSON parse error (%1): %2 at position %3")
                                        .arg(apiId, errorStr)
                                        .arg(offset));
                        emit requestFinished();
                    });
                    return;
                }
                
                // Проверяем, что документ не пустой
                if (doc.isNull() || (doc.isObject() && doc.object().isEmpty() && !doc.isArray())) {
                    QString apiId = reqInfo.apiId;
                    QTimer::singleShot(0, this, [this, apiId]() {
                        setErrorMessage(QString("Empty JSON document from %1").arg(apiId));
                        emit requestFinished();
                    });
                    return;
                }
                
                const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(reqInfo.apiId);
                if (!provider) {
                    QString apiId = reqInfo.apiId;
                    QTimer::singleShot(0, this, [this, apiId]() {
                        setErrorMessage(QString("Unknown provider: %1").arg(apiId));
                        emit requestFinished();
                    });
                    return;
                }
                
                // Обработка запроса тегов
                if (reqInfo.type == RequestType::Tags) {
                    QStringList tags;
                    try {
                        tags = parseTagsResponse(doc, *provider);
                    } catch (const std::exception &e) {
                        qWarning() << "Exception in parseTagsResponse:" << e.what();
                        tags = QStringList();
                    } catch (...) {
                        qWarning() << "Unknown exception in parseTagsResponse";
                        tags = QStringList();
                    }
                    
                    QString apiId = reqInfo.apiId;
                    // Вернуться в главный поток для эмиссии сигналов
                    QTimer::singleShot(0, this, [this, apiId, tags]() {
                        emit tagsReceived(apiId, tags);
                        emit requestFinished();
                    });
                    return;
                }
                
                // Обработка запроса изображений
                ImageInfo image;
                try {
                    image = parseResponse(doc, *provider, reqInfo.category, reqInfo.nsfw);
                } catch (const std::exception &e) {
                    qWarning() << "Exception in parseResponse:" << e.what();
                    image = ImageInfo();  // Пустая структура при ошибке
                } catch (...) {
                    qWarning() << "Unknown exception in parseResponse";
                    image = ImageInfo();
                }
                
                // Вернуться в главный поток для эмиссии сигналов
                QTimer::singleShot(0, this, [this, image]() {
                    if (!image.url.isEmpty() && isValidImageUrl(image.url)) {
                        emit imageReceived(image);
                    }
                    emit requestFinished();
                });
            } catch (const std::exception &e) {
                qWarning() << "Exception in network reply handler:" << e.what();
                QString apiId = reqInfo.apiId;
                QString errorMsg = QString::fromUtf8(e.what());
                QTimer::singleShot(0, this, [this, apiId, errorMsg]() {
                    setErrorMessage(QString("Exception processing response from %1: %2")
                                    .arg(apiId, errorMsg));
                    emit requestFinished();
                });
            } catch (...) {
                qWarning() << "Unknown exception in network reply handler";
                QString apiId = reqInfo.apiId;
                QTimer::singleShot(0, this, [this, apiId]() {
                    setErrorMessage(QString("Unknown exception processing response from %1").arg(apiId));
                    emit requestFinished();
                });
            }
        });
    } else {
        // Fallback на синхронный парсинг (если ResourceManager не установлен)
        try {
            QJsonParseError parseError;
            QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
            
            if (parseError.error != QJsonParseError::NoError) {
                setErrorMessage(QString("JSON parse error (%1): %2 at position %3")
                                .arg(reqInfo.apiId, parseError.errorString())
                                .arg(parseError.offset));
                emit requestFinished();
                return;
            }
            
            if (doc.isNull() || (doc.isObject() && doc.object().isEmpty() && !doc.isArray())) {
                setErrorMessage(QString("Empty JSON document from %1").arg(reqInfo.apiId));
                emit requestFinished();
                return;
            }
            
            const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(reqInfo.apiId);
            if (!provider) {
                setErrorMessage(QString("Unknown provider: %1").arg(reqInfo.apiId));
                emit requestFinished();
                return;
            }
            
            if (reqInfo.type == RequestType::Tags) {
                QStringList tags;
                try {
                    tags = parseTagsResponse(doc, *provider);
                } catch (const std::exception &e) {
                    qWarning() << "Exception in parseTagsResponse:" << e.what();
                    tags = QStringList();
                } catch (...) {
                    qWarning() << "Unknown exception in parseTagsResponse";
                    tags = QStringList();
                }
                emit tagsReceived(reqInfo.apiId, tags);
                emit requestFinished();
                return;
            }
            
            ImageInfo image;
            try {
                image = parseResponse(doc, *provider, reqInfo.category, reqInfo.nsfw);
            } catch (const std::exception &e) {
                qWarning() << "Exception in parseResponse:" << e.what();
                image = ImageInfo();
            } catch (...) {
                qWarning() << "Unknown exception in parseResponse";
                image = ImageInfo();
            }
            
            if (!image.url.isEmpty() && isValidImageUrl(image.url)) {
                emit imageReceived(image);
            }
            
            emit requestFinished();
        } catch (const std::exception &e) {
            qWarning() << "Exception in network reply handler (sync):" << e.what();
            setErrorMessage(QString("Exception processing response from %1: %2")
                          .arg(reqInfo.apiId, QString::fromUtf8(e.what())));
            emit requestFinished();
        } catch (...) {
            qWarning() << "Unknown exception in network reply handler (sync)";
            setErrorMessage(QString("Unknown exception processing response from %1").arg(reqInfo.apiId));
            emit requestFinished();
        }
    }
    } catch (const std::exception &e) {
        qWarning() << "Exception in onNetworkReply:" << e.what();
        setErrorMessage(QString("Exception processing network reply: %1").arg(e.what()));
        emit requestFinished();
    } catch (...) {
        qWarning() << "Unknown exception in onNetworkReply";
        setErrorMessage("Unknown exception processing network reply");
        emit requestFinished();
    }
}

ImageInfo ApiManager::parseResponse(const QJsonDocument &doc, const ApiProvider &provider, const QString &category, bool nsfw)
{
    ImageInfo info;
    
    try {
        info.sourceApi = provider.id;
        info.tag = category;
        
        // Извлекаем URL используя путь из конфигурации провайдера
        // Обработка исключений при парсинге JSON
        try {
            info.url = provider.extractImageUrl(doc);
        } catch (const std::exception &e) {
            qWarning() << "Exception in extractImageUrl:" << e.what();
            info.url = QString();
            return info;  // Возвращаем пустую структуру при ошибке
        } catch (...) {
            qWarning() << "Unknown exception in extractImageUrl";
            info.url = QString();
            return info;
        }
        
        // Определяем NSFW статус
        try {
            if (nsfw) {
                info.isNsfw = true;
            } else {
                info.isNsfw = provider.isNsfwByRating(doc);
            }
        } catch (const std::exception &e) {
            qWarning() << "Exception in isNsfwByRating:" << e.what();
            info.isNsfw = false;  // Безопасное значение по умолчанию
        } catch (...) {
            qWarning() << "Unknown exception in isNsfwByRating";
            info.isNsfw = false;
        }
        
        // Генерируем уникальный ID
        try {
            info.id = generateImageId(info.url);
        } catch (const std::exception &e) {
            qWarning() << "Exception in generateImageId:" << e.what();
            // Использовать простой хэш как fallback
            info.id = QString::number(qHash(info.url));
        } catch (...) {
            qWarning() << "Unknown exception in generateImageId";
            info.id = QString::number(qHash(info.url));
        }
        
        // Определяем GIF
        info.isGif = info.url.toLower().endsWith(".gif");
        
    } catch (const std::exception &e) {
        qWarning() << "Exception in parseResponse:" << e.what();
        // Возвращаем пустую структуру при критической ошибке
        info = ImageInfo();
    } catch (...) {
        qWarning() << "Unknown exception in parseResponse";
        info = ImageInfo();
    }
    
    return info;
}

QStringList ApiManager::parseTagsResponse(const QJsonDocument &doc, const ApiProvider &provider)
{
    QStringList tags;
    
    // Специальная обработка для nekos.best - ключи корневого объекта
    if (provider.tagsListPath.isEmpty() && doc.isObject()) {
        QJsonObject obj = doc.object();
        tags = obj.keys();
        return tags;
    }
    
    // Извлекаем массив тегов по пути
    QJsonValue tagsValue = provider.extractJsonValue(doc, provider.tagsListPath);
    
    if (tagsValue.isArray()) {
        QJsonArray arr = tagsValue.toArray();
        for (const QJsonValue &val : arr) {
            if (val.isString()) {
                // Теги - простые строки
                tags.append(val.toString());
            } else if (val.isObject() && !provider.tagNamePath.isEmpty()) {
                // Теги - объекты, извлекаем имя по пути
                QJsonObject tagObj = val.toObject();
                QString name;
                
                // Простой путь вида "name" или "tag.name"
                QStringList pathParts = provider.tagNamePath.split('.');
                QJsonValue current = val;
                for (const QString &part : pathParts) {
                    if (current.isObject()) {
                        current = current.toObject().value(part);
                    }
                }
                if (current.isString()) {
                    tags.append(current.toString());
                }
            }
        }
    }
    
    return tags;
}

QStringList ApiManager::parseTagsFromJson(const QJsonDocument &doc)
{
    QStringList tags;
    
    // Стратегия 1: Корневой объект - ключи как теги (nekos.best style)
    if (doc.isObject()) {
        QJsonObject obj = doc.object();
        
        // Проверяем стандартные поля с массивами тегов
        QStringList possibleFields = {"tags", "items", "data", "results", "categories", 
                                       "endpoints", "list", "types", "sfw", "nsfw"};
        
        for (const QString &field : possibleFields) {
            if (obj.contains(field)) {
                QJsonValue val = obj.value(field);
                
                if (val.isArray()) {
                    QJsonArray arr = val.toArray();
                    for (const QJsonValue &item : arr) {
                        if (item.isString()) {
                            tags.append(item.toString());
                        } else if (item.isObject()) {
                            // Пробуем извлечь имя из объекта
                            QJsonObject itemObj = item.toObject();
                            QStringList nameFields = {"name", "tag", "title", "id", "slug", "category"};
                            for (const QString &nameField : nameFields) {
                                if (itemObj.contains(nameField) && itemObj.value(nameField).isString()) {
                                    tags.append(itemObj.value(nameField).toString());
                                    break;
                                }
                            }
                        }
                    }
                    if (!tags.isEmpty()) {
                        return tags;
                    }
                } else if (val.isObject()) {
                    // Ключи вложенного объекта как теги
                    QJsonObject subObj = val.toObject();
                    tags = subObj.keys();
                    if (!tags.isEmpty()) {
                        return tags;
                    }
                }
            }
        }
        
        // Стратегия 2: Ключи корневого объекта (если похожи на теги)
        QStringList keys = obj.keys();
        // Фильтруем служебные ключи
        QStringList filteredKeys;
        for (const QString &key : keys) {
            // Пропускаем служебные поля
            if (key == "status" || key == "code" || key == "message" || key == "error" ||
                key == "success" || key == "meta" || key == "pagination" || key == "total" ||
                key == "count" || key == "page" || key == "limit" || key == "version") {
                continue;
            }
            filteredKeys.append(key);
        }
        
        if (filteredKeys.size() >= 3) {
            return filteredKeys;
        }
    }
    
    // Стратегия 3: Корневой массив
    if (doc.isArray()) {
        QJsonArray arr = doc.array();
        for (const QJsonValue &item : arr) {
            if (item.isString()) {
                tags.append(item.toString());
            } else if (item.isObject()) {
                QJsonObject itemObj = item.toObject();
                QStringList nameFields = {"name", "tag", "title", "id", "slug", "category", "endpoint"};
                for (const QString &nameField : nameFields) {
                    if (itemObj.contains(nameField) && itemObj.value(nameField).isString()) {
                        tags.append(itemObj.value(nameField).toString());
                        break;
                    }
                }
            }
        }
    }
    
    return tags;
}

QString ApiManager::generateImageId(const QString &url)
{
    QByteArray hash = QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha256);
    return QString(hash.toHex()).left(16);
}

bool ApiManager::isValidImageUrl(const QString &url)
{
    if (url.isEmpty()) return false;
    
    QUrl qurl(url);
    if (!qurl.isValid()) return false;
    
    QString scheme = qurl.scheme().toLower();
    if (scheme != "http" && scheme != "https") return false;
    
    // Проверяем, что URL имеет host
    if (qurl.host().isEmpty()) return false;
    
    // Проверяем расширение (если есть)
    QString path = qurl.path().toLower();
    QStringList validExtensions = {".jpg", ".jpeg", ".png", ".gif", ".webp", ".bmp", ".svg"};
    
    for (const QString &ext : validExtensions) {
        if (path.endsWith(ext)) return true;
    }
    
    // Некоторые API возвращают URL без расширения, но это валидные изображения
    // Проверяем наличие пути (хотя бы "/" или параметры запроса)
    if (!path.isEmpty() || !qurl.query().isEmpty()) {
        return true;
    }
    
    // Если нет пути и нет query - вероятно невалидный URL для изображения
    return false;
}

// ========== Управление API ключами ==========

QString ApiManager::getApiKey(const QString &apiId) const
{
    const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(apiId);
    if (!provider) return QString();
    
    QSettings settings;
    return settings.value(provider->getApiKeySettingsKey()).toString();
}

void ApiManager::setApiKey(const QString &apiId, const QString &apiKey)
{
    const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(apiId);
    if (!provider) return;
    
    QSettings settings;
    if (apiKey.isEmpty()) {
        settings.remove(provider->getApiKeySettingsKey());
    } else {
        settings.setValue(provider->getApiKeySettingsKey(), apiKey);
    }
    emit apiKeyChanged(apiId);
}

QString ApiManager::getUsername(const QString &apiId) const
{
    const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(apiId);
    if (!provider || provider->auth.usernameSettingsKey.isEmpty()) return QString();
    
    QSettings settings;
    return settings.value(provider->auth.usernameSettingsKey).toString();
}

void ApiManager::setUsername(const QString &apiId, const QString &username)
{
    const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(apiId);
    if (!provider || provider->auth.usernameSettingsKey.isEmpty()) return;
    
    QSettings settings;
    settings.setValue(provider->auth.usernameSettingsKey, username);
}

QString ApiManager::getPassword(const QString &apiId) const
{
    const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(apiId);
    if (!provider || provider->auth.passwordSettingsKey.isEmpty()) return QString();
    
    QSettings settings;
    QByteArray encrypted = settings.value(provider->auth.passwordSettingsKey).toByteArray();
    
    if (encrypted.isEmpty()) {
        return QString();
    }
    
    return decryptPassword(encrypted);
}

void ApiManager::setPassword(const QString &apiId, const QString &password)
{
    const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(apiId);
    if (!provider || provider->auth.passwordSettingsKey.isEmpty()) return;
    
    QSettings settings;
    if (password.isEmpty()) {
        settings.remove(provider->auth.passwordSettingsKey);
    } else {
        QByteArray encrypted = encryptPassword(password);
        settings.setValue(provider->auth.passwordSettingsKey, encrypted);
    }
}

QByteArray ApiManager::encryptPassword(const QString &password) const
{
    // Улучшенное шифрование с использованием системных данных для генерации ключа
    // Используется комбинация системной информации и соли для более безопасного хранения
    // Примечание: Для максимальной безопасности рекомендуется использовать QKeychain
    // или системное хранилище ключей (Windows Credential Manager, macOS Keychain, Linux Secret Service)
    
    try {
        QByteArray data = password.toUtf8();
        
        if (data.isEmpty()) {
            return QByteArray();
        }
        
        // Генерация ключа на основе системных данных и уникального идентификатора приложения
        // Это делает ключ уникальным для каждого пользователя и системы
        QByteArray keyMaterial = QByteArray("PicAPI_App_Secret_2024");
        keyMaterial.append(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation).toUtf8());
        keyMaterial.append(QSysInfo::machineUniqueId());
        keyMaterial.append(QSysInfo::prettyProductName().toUtf8());
        
        // Генерация соли для дополнительной защиты (используем SHA-256 для генерации)
        QByteArray salt = QCryptographicHash::hash(
            keyMaterial + QByteArray("_Salt_2024"),
            QCryptographicHash::Sha256
        );
        
        // Создание основного ключа шифрования (SHA-256)
        QByteArray key = QCryptographicHash::hash(
            keyMaterial + salt,
            QCryptographicHash::Sha256
        );
        
        // Генерация IV (Initialization Vector) для дополнительной безопасности
        QByteArray iv = QCryptographicHash::hash(
            salt + keyMaterial + QByteArray("_IV_2024"),
            QCryptographicHash::Sha256
        ).left(16);  // Используем первые 16 байт как IV
        
        // Шифруем только данные, соль и IV хранятся отдельно
        QByteArray saltPrefix = salt.left(16);  // Первые 16 байт соли
        QByteArray encrypted = data;  // Шифруем только данные пароля
        const int rounds = 3;  // Количество раундов шифрования
        
        for (int round = 0; round < rounds; ++round) {
            QByteArray roundKey = QCryptographicHash::hash(
                key + QByteArray::number(round) + salt,
                QCryptographicHash::Sha256
            );
            
            // Применяем шифрование с использованием циклического ключа и IV
            for (int i = 0; i < encrypted.size(); ++i) {
                // Комбинируем XOR с циклическим сдвигом и добавлением IV
                quint8 keyByte = roundKey[i % roundKey.size()];
                quint8 ivByte = iv[i % iv.size()];
                quint8 dataByte = encrypted[i];
                
                // Более сложное смешивание: XOR + сдвиг + добавление IV
                encrypted[i] = static_cast<quint8>(
                    (dataByte ^ keyByte) ^ ivByte
                ) + static_cast<quint8>((keyByte + ivByte) % 256);
            }
            
            // Перемешивание байтов для дополнительной защиты
            for (int i = 0; i < encrypted.size() - 1; ++i) {
                quint8 temp = encrypted[i];
                encrypted[i] = encrypted[(i + key[i % key.size()]) % encrypted.size()];
                encrypted[(i + key[i % key.size()]) % encrypted.size()] = temp;
            }
        }
        
        // Дополнительное хеширование для защиты от простого анализа и проверки целостности
        QByteArray integrityHash = QCryptographicHash::hash(
            encrypted + keyMaterial + salt,
            QCryptographicHash::Sha256
        );
        
        // Объединяем хеш целостности, соль, IV и зашифрованные данные
        QByteArray result = integrityHash.left(16) + saltPrefix + iv + encrypted;
        
        // Кодируем в Base64 для безопасного хранения
        return result.toBase64();
    } catch (const std::exception &e) {
        qWarning() << "Exception in encryptPassword:" << e.what();
        return QByteArray();
    } catch (...) {
        qWarning() << "Unknown exception in encryptPassword";
        return QByteArray();
    }
}

QString ApiManager::decryptPassword(const QByteArray &encrypted) const
{
    try {
        // Декодируем из Base64
        QByteArray data = QByteArray::fromBase64(encrypted);
        
        if (data.size() < 48) {  // Минимум: 16 (hash) + 16 (salt) + 16 (IV) + данные
            // Неверный формат данных
            return QString();
        }
        
        // Извлекаем компоненты: хеш целостности, соль, IV и зашифрованные данные
        QByteArray integrityHash = data.left(16);
        QByteArray saltPrefix = data.mid(16, 16);
        QByteArray iv = data.mid(32, 16);
        QByteArray encryptedData = data.mid(48);
        
        if (encryptedData.isEmpty()) {
            return QString();
        }
        
        // Генерация ключа (должен совпадать с encryptPassword)
        QByteArray keyMaterial = QByteArray("PicAPI_App_Secret_2024");
        keyMaterial.append(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation).toUtf8());
        keyMaterial.append(QSysInfo::machineUniqueId());
        keyMaterial.append(QSysInfo::prettyProductName().toUtf8());
        
        // Генерация соли
        QByteArray salt = QCryptographicHash::hash(
            keyMaterial + QByteArray("_Salt_2024"),
            QCryptographicHash::Sha256
        );
        
        // Проверка соли
        if (saltPrefix != salt.left(16)) {
            // Неверная соль - данные повреждены или ключ неверен
            return QString();
        }
        
        // Создание ключа дешифрования
        QByteArray key = QCryptographicHash::hash(
            keyMaterial + salt,
            QCryptographicHash::Sha256
        );
        
        // Проверка целостности данных
        QByteArray expectedHash = QCryptographicHash::hash(
            encryptedData + keyMaterial + salt,
            QCryptographicHash::Sha256
        );
        
        if (expectedHash.left(16) != integrityHash) {
            // Данные повреждены или ключ неверен
            return QString();
        }
        
        // Дешифрование (обратный процесс шифрования)
        QByteArray decrypted = encryptedData;
        const int rounds = 3;  // Количество раундов должно совпадать с шифрованием
        
        // Обратный порядок раундов
        for (int round = rounds - 1; round >= 0; --round) {
            // Обратное перемешивание байтов
            QByteArray roundKey = QCryptographicHash::hash(
                key + QByteArray::number(round) + salt,
                QCryptographicHash::Sha256
            );
            
            // Обратное перемешивание (в обратном порядке)
            for (int i = encryptedData.size() - 2; i >= 0; --i) {
                quint8 temp = decrypted[i];
                int swapIndex = (i + key[i % key.size()]) % decrypted.size();
                decrypted[i] = decrypted[swapIndex];
                decrypted[swapIndex] = temp;
            }
            
            // Обратное шифрование
            for (int i = 0; i < decrypted.size(); ++i) {
                quint8 keyByte = roundKey[i % roundKey.size()];
                quint8 ivByte = iv[i % iv.size()];
                quint8 dataByte = decrypted[i];
                
                // Обратное преобразование
                quint8 originalByte = static_cast<quint8>(
                    (dataByte - static_cast<quint8>((keyByte + ivByte) % 256)) ^ keyByte
                ) ^ ivByte;
                
                decrypted[i] = originalByte;
            }
        }
        
        // После дешифрования decrypted содержит оригинальные данные пароля
        // (соль и IV уже были извлечены и использованы для дешифрования)
        
        return QString::fromUtf8(decrypted);
    } catch (const std::exception &e) {
        qWarning() << "Exception in decryptPassword:" << e.what();
        return QString();
    } catch (...) {
        qWarning() << "Unknown exception in decryptPassword";
        return QString();
    }
}

bool ApiManager::hasValidCredentials(const QString &apiId) const
{
    const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(apiId);
    if (!provider) return false;
    
    if (!provider->requiresAuth()) return true;
    
    if (provider->auth.type == AuthType::BasicAuth) {
        return !getUsername(apiId).isEmpty();
    }
    
    return !getApiKey(apiId).isEmpty();
}
