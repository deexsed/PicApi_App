#pragma once

#include <QJsonArray>
#include <QJsonValue>
#include <QList>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>
#include <optional>

class QNetworkRequest;

enum class AuthType { None, ApiKeyHeader, ApiKeyQuery, BearerToken, BasicAuth };

struct ApiProvider {
    QString id;
    QString name;
    QString baseUrl;
    QString imageEndpoint;
    QString imageUrlPath;
    QString previewUrlPath;
    QString imageListPath;
    QString tagsEndpoint;
    QString tagsListPath;
    QString tagNamePath;
    QString imageTagsPath;
    QString ratingPath;
    QStringList nsfwRatings;
    QStringList categories;
    QString sfwType = "sfw";
    QString nsfwType = "nsfw";
    AuthType auth = AuthType::None;
    int maxImagesPerRequest = 1;
    int imageRequestTimeoutMs = 5000;
    bool arbitraryTagsUseQuery = false;
    QString tagQueryParameter;
    bool supportsNsfw = false;
    bool enabled = true;
    bool isBuiltIn = true;

    bool requiresAuth() const { return auth != AuthType::None; }
    bool usesCategory() const;
    QUrl imageUrl(const QString &category, bool nsfw, int count = 1, const QStringList &tags = {}) const;
    bool imageIsNsfw(const QJsonValue &item, bool requestedNsfw) const;
    QJsonArray imageItems(const QJsonValue &root) const;
    void authorize(QNetworkRequest &request, const QString &secret, const QString &username) const;
    QVariantMap info() const;

    static std::optional<ApiProvider> fromSettings(const QVariantMap &config);
    static bool isHttpUrl(const QUrl &url);
    static QUrl endpointUrl(const QString &baseUrl, const QString &endpoint);
    static QJsonValue jsonValue(QJsonValue root, const QString &path);
    static const QList<ApiProvider> &builtIns();
};

struct ApiTags {
    QStringList names;
    QString listPath;
    QString namePath;
};

std::optional<ApiTags> discoverApiTags(const QJsonValue &root);
QStringList readApiTags(const QJsonValue &root, const QString &listPath, const QString &namePath);
