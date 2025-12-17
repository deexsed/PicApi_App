#include "ApiManager.h"
#include <QCryptographicHash>
#include <QRegularExpression>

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

void ApiManager::fetchImage(const QString &apiId, const QString &tag)
{
    fetchImages(apiId, 1, tag);
}

void ApiManager::fetchImages(const QString &apiId, int count, const QString &tag)
{
    for (int i = 0; i < count; ++i) {
        if (apiId == "waifu.pics") {
            fetchFromWaifuPics(tag.isEmpty() ? "waifu" : tag);
        } else if (apiId == "waifu.im") {
            fetchFromWaifuIm(tag.isEmpty() ? "waifu" : tag);
        } else if (apiId == "nekos.best") {
            fetchFromNekosBest(tag.isEmpty() ? "neko" : tag);
        }
    }
}

void ApiManager::fetchTags(const QString &apiId)
{
    QNetworkRequest request;
    
    if (apiId == "waifu.im") {
        request.setUrl(QUrl("https://api.waifu.im/tags"));
    } else if (apiId == "nekos.best") {
        request.setUrl(QUrl("https://nekos.best/api/v2/endpoints"));
    } else {
        // Waifu.pics doesn't have a tags endpoint, return hardcoded list
        QStringList waifuPicsTags = {
            "waifu", "neko", "shinobu", "megumin", "bully", "cuddle", "cry", 
            "hug", "awoo", "kiss", "lick", "pat", "smug", "bonk", "yeet", 
            "blush", "smile", "wave", "highfive", "handhold", "nom", "bite", 
            "glomp", "slap", "kill", "kick", "happy", "wink", "poke", "dance", "cringe"
        };
        emit tagsReceived("waifu.pics", waifuPicsTags);
        return;
    }
    
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Accept", "application/json");
    
    QNetworkReply *reply = m_networkManager->get(request);
    m_pendingRequests.insert(reply, qMakePair(apiId + "_tags", QString()));
    
    ++m_activeRequests;
    setIsLoading(true);
    emit requestStarted();
}

void ApiManager::cancelAllRequests()
{
    for (auto it = m_pendingRequests.begin(); it != m_pendingRequests.end(); ++it) {
        it.key()->abort();
    }
    m_pendingRequests.clear();
    m_activeRequests = 0;
    setIsLoading(false);
}

void ApiManager::fetchFromWaifuPics(const QString &category, bool nsfw)
{
    QString type = nsfw ? "nsfw" : "sfw";
    QString url = QString("https://api.waifu.pics/%1/%2").arg(type, category);
    
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Accept", "application/json");
    
    QNetworkReply *reply = m_networkManager->get(request);
    m_pendingRequests.insert(reply, qMakePair(QString("waifu.pics"), category));
    
    ++m_activeRequests;
    setIsLoading(true);
    emit requestStarted();
}

void ApiManager::fetchFromWaifuIm(const QString &tag)
{
    QString url = QString("https://api.waifu.im/search?included_tags=%1").arg(tag);
    
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Accept", "application/json");
    
    QNetworkReply *reply = m_networkManager->get(request);
    m_pendingRequests.insert(reply, qMakePair(QString("waifu.im"), tag));
    
    ++m_activeRequests;
    setIsLoading(true);
    emit requestStarted();
}

void ApiManager::fetchFromNekosBest(const QString &endpoint)
{
    // Filter forbidden categories
    static const QStringList forbidden = {"husbando", "kitsune"};
    if (forbidden.contains(endpoint.toLower())) {
        return;
    }
    
    QString url = QString("https://nekos.best/api/v2/%1").arg(endpoint);
    
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Accept", "application/json");
    
    QNetworkReply *reply = m_networkManager->get(request);
    m_pendingRequests.insert(reply, qMakePair(QString("nekos.best"), endpoint));
    
    ++m_activeRequests;
    setIsLoading(true);
    emit requestStarted();
}

void ApiManager::fetchFromAllApis(int countPerApi)
{
    // Fetch from all APIs (for backward compatibility)
    fetchFromEnabledApis({"waifu.pics", "waifu.im", "nekos.best"}, countPerApi);
}

void ApiManager::fetchFromEnabledApis(const QStringList &enabledApis, int countPerApi)
{
    if (enabledApis.isEmpty()) {
        setErrorMessage("No API sources enabled");
        return;
    }
    
    QStringList waifuPicsCategories = {"waifu", "neko", "shinobu", "megumin", "hug", "pat", "smile"};
    QStringList waifuImTags = {"waifu", "maid", "uniform", "marin-kitagawa"};
    QStringList nekosBestEndpoints = {"neko", "waifu", "hug", "pat", "smile", "wave"};
    
    for (int i = 0; i < countPerApi; ++i) {
        if (enabledApis.contains("waifu.pics")) {
            fetchFromWaifuPics(waifuPicsCategories[i % waifuPicsCategories.size()]);
        }
        if (enabledApis.contains("waifu.im")) {
            fetchFromWaifuIm(waifuImTags[i % waifuImTags.size()]);
        }
        if (enabledApis.contains("nekos.best")) {
            fetchFromNekosBest(nekosBestEndpoints[i % nekosBestEndpoints.size()]);
        }
    }
}

void ApiManager::fetchFromCustomApi(const ApiConfig &config, const QString &tag)
{
    if (!config.enabled) return;
    
    QString url = config.baseUrl;
    if (!tag.isEmpty()) {
        url = url.replace("{tag}", tag).replace("{category}", tag);
    }
    
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Accept", "application/json");
    
    QNetworkReply *reply = m_networkManager->get(request);
    m_pendingRequests.insert(reply, qMakePair(config.id, tag));
    
    ++m_activeRequests;
    setIsLoading(true);
    emit requestStarted();
}

void ApiManager::onNetworkReply(QNetworkReply *reply)
{
    reply->deleteLater();
    
    --m_activeRequests;
    if (m_activeRequests <= 0) {
        m_activeRequests = 0;
        setIsLoading(false);
    }
    
    auto it = m_pendingRequests.find(reply);
    if (it == m_pendingRequests.end()) {
        return;
    }
    
    QString apiId = it.value().first;
    QString tag = it.value().second;
    m_pendingRequests.erase(it);
    
    if (reply->error() != QNetworkReply::NoError) {
        setErrorMessage(QString("Network error: %1").arg(reply->errorString()));
        emit requestFinished();
        return;
    }
    
    QByteArray data = reply->readAll();
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    
    if (parseError.error != QJsonParseError::NoError) {
        setErrorMessage(QString("JSON parse error: %1").arg(parseError.errorString()));
        emit requestFinished();
        return;
    }
    
    // Handle tags requests
    if (apiId.endsWith("_tags")) {
        QString realApiId = apiId.chopped(5); // Remove "_tags"
        QStringList tags = extractTags(doc, realApiId);
        emit tagsReceived(realApiId, tags);
        emit requestFinished();
        return;
    }
    
    // Handle image requests
    ImageInfo image = parseImageResponse(doc, apiId, tag);
    if (!image.url.isEmpty() && isValidImageUrl(image.url)) {
        emit imageReceived(image);
    }
    
    emit requestFinished();
}

ImageInfo ApiManager::parseImageResponse(const QJsonDocument &doc, const QString &apiId, const QString &tag)
{
    ImageInfo info;
    info.sourceApi = apiId;
    info.tag = tag;
    
    QJsonObject obj = doc.object();
    
    if (apiId == "waifu.pics") {
        // Response: { "url": "https://..." }
        info.url = obj.value("url").toString();
    }
    else if (apiId == "waifu.im") {
        // Response: { "images": [{ "url": "https://...", "width": N, "height": N, "is_nsfw": bool }] }
        QJsonArray images = obj.value("images").toArray();
        if (!images.isEmpty()) {
            QJsonObject imgObj = images.first().toObject();
            info.url = imgObj.value("url").toString();
            info.width = imgObj.value("width").toInt();
            info.height = imgObj.value("height").toInt();
            info.isNsfw = imgObj.value("is_nsfw").toBool();
        }
    }
    else if (apiId == "nekos.best") {
        // Response: { "results": [{ "url": "https://..." }] }
        QJsonArray results = obj.value("results").toArray();
        if (!results.isEmpty()) {
            QJsonObject resultObj = results.first().toObject();
            info.url = resultObj.value("url").toString();
        }
    }
    else {
        // Custom API - try common patterns
        if (obj.contains("url")) {
            info.url = obj.value("url").toString();
        } else if (obj.contains("image")) {
            info.url = obj.value("image").toString();
        } else if (obj.contains("images") && obj.value("images").isArray()) {
            QJsonArray arr = obj.value("images").toArray();
            if (!arr.isEmpty()) {
                if (arr.first().isString()) {
                    info.url = arr.first().toString();
                } else if (arr.first().isObject()) {
                    info.url = arr.first().toObject().value("url").toString();
                }
            }
        }
    }
    
    // Generate unique ID based on URL
    info.id = generateImageId(info.url);
    
    // Detect if it's a GIF
    info.isGif = info.url.toLower().endsWith(".gif");
    
    return info;
}

QStringList ApiManager::extractTags(const QJsonDocument &doc, const QString &apiId)
{
    QStringList tags;
    
    if (apiId == "waifu.im") {
        // Response: { "versatile": [...], "nsfw": [...] }
        QJsonObject obj = doc.object();
        QJsonArray versatile = obj.value("versatile").toArray();
        QJsonArray nsfw = obj.value("nsfw").toArray();
        
        for (const QJsonValue &val : versatile) {
            tags.append(val.toString());
        }
        // Optionally add NSFW tags with a marker
        for (const QJsonValue &val : nsfw) {
            tags.append(val.toString());
        }
    }
    else if (apiId == "nekos.best") {
        // Response is an object with endpoint names as keys
        QJsonObject obj = doc.object();
        for (const QString &key : obj.keys()) {
            // Filter forbidden categories
            if (key.toLower() != "husbando" && key.toLower() != "kitsune") {
                tags.append(key);
            }
        }
    }
    
    return tags;
}

QString ApiManager::extractImageUrl(const QJsonDocument &doc, const QString &jsonPath)
{
    // Simple JSON path parser for patterns like "url", "images[0].url"
    QJsonValue current = doc.object();
    QStringList parts = jsonPath.split('.');
    
    for (const QString &part : parts) {
        static QRegularExpression arrayPattern(R"((\w+)\[(\d+)\])");
        QRegularExpressionMatch match = arrayPattern.match(part);
        
        if (match.hasMatch()) {
            QString key = match.captured(1);
            int index = match.captured(2).toInt();
            
            if (current.isObject()) {
                current = current.toObject().value(key);
            }
            if (current.isArray()) {
                QJsonArray arr = current.toArray();
                if (index < arr.size()) {
                    current = arr.at(index);
                }
            }
        } else {
            if (current.isObject()) {
                current = current.toObject().value(part);
            }
        }
    }
    
    return current.toString();
}

bool ApiManager::isValidImageUrl(const QString &url)
{
    if (url.isEmpty()) return false;
    
    QUrl qurl(url);
    if (!qurl.isValid()) return false;
    
    QString scheme = qurl.scheme().toLower();
    if (scheme != "http" && scheme != "https") return false;
    
    // Check for common image extensions
    QString path = qurl.path().toLower();
    QStringList validExtensions = {".jpg", ".jpeg", ".png", ".gif", ".webp"};
    
    for (const QString &ext : validExtensions) {
        if (path.endsWith(ext)) return true;
    }
    
    // Some APIs return URLs without extensions but are still valid images
    return true;
}

QString ApiManager::generateImageId(const QString &url)
{
    QByteArray hash = QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha256);
    return QString(hash.toHex()).left(16);
}

