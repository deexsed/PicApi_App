#include "ApiProvider.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QUrlQuery>

namespace {
const QStringList authNames = {
    "No authentication", "API Key (Header)", "API Key (Query)", "Bearer Token", "Basic Auth"
};

const QRegularExpression fieldPattern(R"(^([^\.\[\]]+)?((?:\[\d+\])*)$)");
const QRegularExpression placeholderPattern(R"(\{([^{}]*)\})");

bool validPath(const QString &path)
{
    if (path.isEmpty())
        return true;
    for (const QString &part : path.split('.')) {
        if (part.isEmpty() || !fieldPattern.match(part).hasMatch())
            return false;
    }
    return true;
}

QJsonValue atIndex(const QJsonValue &value, QStringView index)
{
    bool ok = false;
    const int i = index.toInt(&ok);
    return ok && i >= 0 && i < value.toArray().size() ? value[i] : QJsonValue();
}
}

bool ApiProvider::isHttpUrl(const QUrl &url)
{
    return url.isValid() && !url.host().isEmpty() && url.userInfo().isEmpty()
        && (url.scheme() == "https" || url.scheme() == "http");
}

QUrl ApiProvider::endpointUrl(const QString &baseUrl, const QString &endpoint)
{
    const QUrl base(baseUrl, QUrl::StrictMode);
    if (!isHttpUrl(base) || base.hasFragment() || (!endpoint.isEmpty() && base.hasQuery()))
        return {};
    if (endpoint.isEmpty())
        return base;

    const QUrl relative(endpoint, QUrl::StrictMode);
    if (!relative.isValid() || !relative.isRelative() || !relative.authority().isEmpty()
        || endpoint.startsWith("//") || relative.hasFragment()) {
        return {};
    }

    QUrl url = base;
    QString path = base.path(QUrl::FullyEncoded);
    if (!relative.path().isEmpty()) {
        if (!path.endsWith('/'))
            path += '/';
        const auto suffix = relative.path(QUrl::FullyEncoded);
        path += suffix.startsWith('/') ? suffix.mid(1) : suffix;
    }
    url.setPath(path, QUrl::StrictMode);
    if (relative.hasQuery())
        url.setQuery(relative.query(QUrl::FullyEncoded), QUrl::StrictMode);
    return url;
}

bool ApiProvider::usesCategory() const
{
    return imageEndpoint.contains("{tag}") || imageEndpoint.contains("{category}");
}

QUrl ApiProvider::imageUrl(const QString &category, bool nsfw, int count, const QStringList &tags) const
{
    const bool useFilter = arbitraryTagsUseQuery && !category.isEmpty() && !categories.contains(category);
    const QString categoryPath = useFilter ? QStringLiteral("random") : category;
    QString endpoint;
    qsizetype end = 0;
    auto fields = placeholderPattern.globalMatch(imageEndpoint);
    while (fields.hasNext()) {
        const auto field = fields.next();
        endpoint += imageEndpoint.mid(end, field.capturedStart() - end);
        const QString name = field.captured(1);
        if (name == "type")
            endpoint += QString::fromLatin1(QUrl::toPercentEncoding(nsfw ? nsfwType : sfwType));
        else if (name == "tag" || name == "category")
            endpoint += QString::fromLatin1(QUrl::toPercentEncoding(categoryPath));
        else if (name == "count")
            endpoint += QString::number(count);
        else
            return {};
        end = field.capturedEnd();
    }
    endpoint += imageEndpoint.mid(end);
    QUrl url = endpointUrl(baseUrl, endpoint);
    QStringList queryTags = tags;
    if (queryTags.isEmpty() && useFilter) {
        queryTags.append(category);
    }
    if (!queryTags.isEmpty() && !tagQueryParameter.isEmpty() && url.isValid()) {
        QStringList encoded;
        for (const auto &tag : queryTags) {
            encoded.append(QString::fromLatin1(QUrl::toPercentEncoding(tag)));
        }
        QUrlQuery query(url);
        query.addQueryItem(tagQueryParameter, encoded.join(u','));
        url.setQuery(query);
    }
    return url;
}

bool ApiProvider::imageIsNsfw(const QJsonValue &item, bool requestedNsfw) const
{
    if (!ratingPath.isEmpty()) {
        const QString rating = jsonValue(item, ratingPath).toString();
        if (rating.compare(QStringLiteral("safe"), Qt::CaseInsensitive) == 0
            || rating.compare(QStringLiteral("sfw"), Qt::CaseInsensitive) == 0) {
            return false;
        }
        if (nsfwRatings.contains(rating, Qt::CaseInsensitive))
            return true;
    }
    return requestedNsfw;
}

QJsonArray ApiProvider::imageItems(const QJsonValue &root) const
{
    if (maxImagesPerRequest == 1)
        return {root};
    const auto items = jsonValue(root, imageListPath);
    if (items.isArray())
        return items.toArray();
    // Nekosia returns the image as the root object when count is one.
    return root.isObject() ? QJsonArray{root} : QJsonArray{};
}

void ApiProvider::authorize(QNetworkRequest &request, const QString &secret, const QString &username) const
{
    switch (auth) {
    case AuthType::None:
        break;
    case AuthType::ApiKeyHeader:
        request.setRawHeader("X-API-Key", secret.toUtf8());
        break;
    case AuthType::ApiKeyQuery: {
        QUrl url = request.url();
        QUrlQuery query(url);
        query.removeAllQueryItems("api_key");
        query.addQueryItem("api_key", QString::fromLatin1(QUrl::toPercentEncoding(secret)));
        url.setQuery(query);
        request.setUrl(url);
        break;
    }
    case AuthType::BearerToken:
        request.setRawHeader("Authorization", "Bearer " + secret.toUtf8());
        break;
    case AuthType::BasicAuth:
        request.setRawHeader("Authorization", "Basic " + (username + ':' + secret).toUtf8().toBase64());
        break;
    }
}

QVariantMap ApiProvider::info() const
{
    return {
        {"id", id}, {"name", name}, {"url", baseUrl}, {"baseUrl", baseUrl},
        {"imageEndpoint", imageEndpoint}, {"imageUrlPath", imageUrlPath},
        {"tagsEndpoint", tagsEndpoint}, {"tagsListPath", tagsListPath}, {"tagNamePath", tagNamePath},
        {"supportsTagsFetch", !tagsEndpoint.isEmpty()}, {"categories", categories},
        {"supportsCombinedTagSearch", !tagQueryParameter.isEmpty()},
        {"supportsNsfw", supportsNsfw}, {"requiresAuth", requiresAuth()},
        {"authType", authNames.at(static_cast<int>(auth))},
        {"authTypeIndex", static_cast<int>(auth)}, {"enabled", enabled}, {"isBuiltIn", isBuiltIn}
    };
}

std::optional<ApiProvider> ApiProvider::fromSettings(const QVariantMap &config)
{
    ApiProvider provider;
    provider.id = config.value("id").toString();
    provider.name = config.value("name").toString().trimmed();
    provider.baseUrl = config.value("url").toString().trimmed();
    provider.imageEndpoint = config.value("imageEndpoint").toString().trimmed();
    provider.imageUrlPath = config.value("imageUrlPath", "url").toString().trimmed();
    provider.tagsEndpoint = config.value("tagsEndpoint").toString().trimmed();
    provider.tagsListPath = config.value("tagsListPath").toString().trimmed();
    provider.tagNamePath = config.value("tagNamePath").toString().trimmed();
    provider.categories = config.value("categories").toStringList();
    provider.categories.removeAll(QString());
    provider.categories.removeDuplicates();
    provider.enabled = config.value("enabled", true).toBool();
    provider.supportsNsfw = config.value("supportsNsfw").toBool();
    provider.isBuiltIn = false;
    bool authOk = false;
    const int auth = config.value("authType", 0).toInt(&authOk);
    if (provider.id.isEmpty() || provider.name.isEmpty() || !authOk || auth < 0
        || auth >= authNames.size() || provider.imageUrlPath.isEmpty() || !validPath(provider.imageUrlPath)
        || !validPath(provider.tagsListPath) || !validPath(provider.tagNamePath)
        || !isHttpUrl(provider.imageUrl("category", false))
        || (!provider.tagsEndpoint.isEmpty() && !isHttpUrl(endpointUrl(provider.baseUrl, provider.tagsEndpoint)))) {
        return std::nullopt;
    }
    provider.auth = static_cast<AuthType>(auth);
    return provider;
}

QJsonValue ApiProvider::jsonValue(QJsonValue root, const QString &path)
{
    if (path.isEmpty())
        return root;

    QStringView remaining(path);
    for (;;) {
        const auto dot = remaining.indexOf(u'.');
        auto part = dot < 0 ? remaining : remaining.first(dot);
        if (part.isEmpty())
            return {};

        const auto bracket = part.indexOf(u'[');
        const auto key = bracket < 0 ? part : part.first(bracket);
        if (key.contains(u']'))
            return {};
        if (!key.isEmpty())
            root = root.isArray() ? atIndex(root, key) : root[key];

        part = part.sliced(key.size());
        while (!part.isEmpty()) {
            const auto end = part.indexOf(u']');
            if (part.front() != u'[' || end < 2)
                return {};
            const auto index = part.sliced(1, end - 1);
            for (const auto digit : index) {
                if (digit < u'0' || digit > u'9')
                    return {};
            }
            root = atIndex(root, index);
            part = part.sliced(end + 1);
        }
        if (dot < 0)
            return root;
        remaining = remaining.sliced(dot + 1);
    }
}

QStringList readApiTags(const QJsonValue &root, const QString &listPath, const QString &namePath)
{
    const auto value = ApiProvider::jsonValue(root, listPath);
    QStringList tags;
    const auto array = value.toArray();
    for (const auto &item : array) {
        const QString name = ApiProvider::jsonValue(item, namePath).toString().trimmed();
        if (!name.isEmpty())
            tags.append(name);
    }
    if (namePath.isEmpty() && value.isObject()) {
        const auto object = value.toObject();
        for (auto it = object.begin(); it != object.end(); ++it) {
            if (!it.value().toObject().value("format").isString())
                return {};
            tags.append(it.key());
        }
    }
    tags.removeDuplicates();
    return tags;
}

std::optional<ApiTags> discoverApiTags(const QJsonValue &root)
{
    const QStringList paths = {"tags", "categories", "endpoints", "items", "data", "results", ""};
    const QStringList namePaths = {"", "name", "tag", "slug", "category"};
    for (const QString &path : paths) {
        for (const QString &namePath : namePaths) {
            auto tags = readApiTags(root, path, namePath);
            if (!tags.isEmpty())
                return ApiTags{std::move(tags), path, namePath};
        }
    }
    return std::nullopt;
}

const QList<ApiProvider> &ApiProvider::builtIns()
{
    static const QList<ApiProvider> providers = [] {
        ApiProvider nekosBest;
        nekosBest.id = "nekos.best";
        nekosBest.name = "Nekos.best";
        nekosBest.baseUrl = "https://nekos.best/api/v2";
        nekosBest.imageEndpoint = "/{category}?amount={count}";
        nekosBest.imageUrlPath = "url";
        nekosBest.imageListPath = "results";
        nekosBest.maxImagesPerRequest = 5;
        nekosBest.tagsEndpoint = "/endpoints";
        nekosBest.categories = {
            "neko", "husbando", "kitsune", "waifu", "baka", "bite", "blush", "bored", "cry",
            "cuddle", "dance", "facepalm", "feed", "handhold", "handshake", "happy", "highfive",
            "hug", "kick", "kiss", "laugh", "lurk", "nod", "nom", "nope", "pat", "peck",
            "poke", "pout", "punch", "shoot", "shrug", "slap", "sleep", "smile", "smug",
            "stare", "think", "thumbsup", "tickle", "wave", "wink", "yawn", "yeet"
        };

        ApiProvider nekosApi;
        nekosApi.id = "nekos.api";
        nekosApi.name = "Nekos API";
        nekosApi.baseUrl = "https://api.nekosapi.com/v4";
        nekosApi.imageEndpoint = "/images/random?limit={count}&rating={type}";
        nekosApi.imageUrlPath = "url";
        nekosApi.maxImagesPerRequest = 5;
        nekosApi.ratingPath = "rating";
        nekosApi.imageTagsPath = "tags";
        nekosApi.tagQueryParameter = "tags";
        nekosApi.supportsNsfw = true;
        nekosApi.sfwType = "safe";
        nekosApi.nsfwType = "explicit";
        nekosApi.nsfwRatings = {"explicit", "suggestive", "borderline"};

        ApiProvider nekosia;
        nekosia.id = "nekosia";
        nekosia.name = "Nekosia";
        nekosia.baseUrl = "https://api.nekosia.cat/api/v1";
        nekosia.imageEndpoint = "/images/{category}?count={count}&rating=safe";
        nekosia.arbitraryTagsUseQuery = true;
        nekosia.tagQueryParameter = "additionalTags";
        nekosia.imageRequestTimeoutMs = 10000;
        nekosia.imageListPath = "images";
        nekosia.maxImagesPerRequest = 3;
        nekosia.imageUrlPath = "image.original.url";
        nekosia.previewUrlPath = "image.compressed.url";
        nekosia.imageTagsPath = "tags";
        nekosia.tagsEndpoint = "/tags";
        nekosia.tagsListPath = "tags";
        nekosia.ratingPath = "rating";
        nekosia.nsfwRatings = {"suggestive"};
        nekosia.categories = {
            "random", "catgirl", "foxgirl", "wolfgirl", "animal-ears", "cute", "maid", "vtuber"
        };
        ApiProvider nekosLife;
        nekosLife.id = "nekos.life";
        nekosLife.name = "Nekos.life";
        nekosLife.baseUrl = "https://nekos.life/api/v2";
        nekosLife.imageEndpoint = "/img/{category}";
        nekosLife.imageUrlPath = "url";
        nekosLife.imageRequestTimeoutMs = 8000;
        nekosLife.categories = {"neko", "waifu", "pat", "hug", "wallpaper"};

        ApiProvider nekoBot;
        nekoBot.id = "nekobot";
        nekoBot.name = "NekoBot";
        nekoBot.baseUrl = "https://nekobot.xyz/api";
        nekoBot.imageEndpoint = "/image?type={category}";
        nekoBot.imageUrlPath = "message";
        nekoBot.categories = {"neko", "holo", "kemonomimi"};

        return QList<ApiProvider>{nekosApi, nekosBest, nekosia, nekosLife, nekoBot};
    }();
    return providers;
}
