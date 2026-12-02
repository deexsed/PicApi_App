#include "ApiManager.h"

#include "SettingsManager.h"
#include "../core/CredentialStore.h"
#include "../core/Logger.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QScopedValueRollback>
#include <QSet>
#include <QHostAddress>
#include <QUuid>
#include <algorithm>
#include <utility>

QVariantMap ImageInfo::toVariantMap() const
{
    return {
        {QStringLiteral("id"), id}, {QStringLiteral("url"), url},
        {QStringLiteral("previewUrl"), previewUrl}, {QStringLiteral("sourceApi"), sourceApi},
        {QStringLiteral("tag"), tag}, {QStringLiteral("tags"), tags},
        {QStringLiteral("isGif"), isGif}, {QStringLiteral("isNsfw"), isNsfw},
        {QStringLiteral("isFavorite"), isFavorite}, {QStringLiteral("width"), width},
        {QStringLiteral("height"), height}, {QStringLiteral("timestamp"), timestamp}
    };
}
namespace {
constexpr int MaxJobs = 128;
constexpr int MaxPerOrigin = 2;
constexpr int MaxQueuedGalleryRequestsPerSource = 6;
constexpr int RequestTimeoutMs = 12000;
constexpr int ImageTimeoutPauseMs = 20000;
constexpr int ImageBatchBudgetMs = 12000;
constexpr int ImageErrorNotificationIntervalMs = 30000;
constexpr int MaxImageRetryWaitMs = 2000;
constexpr int DiscoveryTimeoutMs = 2500;
constexpr int MaxRetryWaitMs = 30000;
constexpr qsizetype MaxResponseBytes = 1024 * 1024;

const QStringList DiscoveryEndpoints = {"/tags", "/endpoints", "/categories", "/api/tags", "/api/categories"};

QString credentialKey(const QString &id)
{
    return "api/" + id + "/apiKey";
}

QString origin(const QUrl &url)
{
    const int port = url.port(url.scheme() == "https" ? 443 : 80);
    return url.scheme() + "://" + url.host() + ":" + QString::number(port);
}

QNetworkRequest jsonRequest(const QUrl &url, bool authenticated)
{
    QNetworkRequest request(url);
    request.setRawHeader("Accept", "application/json");
    request.setRawHeader("User-Agent", "PicAPI/1.0");
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, authenticated
                         ? QNetworkRequest::SameOriginRedirectPolicy
                         : QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setMaximumRedirectsAllowed(3);
    return request;
}

bool supportsCredentials(const QUrl &url)
{
    return url.scheme() == "https" || url.host() == "localhost" || QHostAddress(url.host()).isLoopback();
}

bool validCredential(const ApiProvider &provider, const QString &secret, const QString &username)
{
    if (provider.auth == AuthType::None)
        return true;
    if (provider.auth == AuthType::BasicAuth)
        return !username.trimmed().isEmpty() && !username.contains(':') && !secret.isEmpty();
    return !secret.trimmed().isEmpty() && !secret.contains('\r') && !secret.contains('\n')
        && !secret.contains(QChar::Null);
}

bool transientError(QNetworkReply::NetworkError error, int status)
{
    if (status >= 400)
        return status == 408 || status == 429 || status == 502 || status == 503 || status == 504;
    return error == QNetworkReply::TimeoutError || error == QNetworkReply::TemporaryNetworkFailureError
        || error == QNetworkReply::RemoteHostClosedError;
}

qint64 retryWait(const QByteArray &header)
{
    bool ok = false;
    const qint64 seconds = header.toLongLong(&ok);
    if (ok && seconds >= 0)
        return std::clamp<qint64>(std::min<qint64>(seconds, 86400) * 1000, 1000, 86400000);
    const auto date = QDateTime::fromString(QString::fromLatin1(header), Qt::RFC2822Date);
    if (date.isValid())
        return std::clamp<qint64>(QDateTime::currentDateTimeUtc().msecsTo(date), 1000, 86400000);
    return 1000;
}

bool applicationError(const QJsonValue &root)
{
    const auto object = root.toObject();
    return object.value("success") == QJsonValue(false)
        || object.value("status").toInt() >= 400;
}
}

ApiManager::ApiManager(SettingsManager &settings, QObject *parent)
    : QObject(parent), m_settings(settings)
{
    m_clock.start();
    m_pump.setSingleShot(true);
    connect(&m_pump, &QTimer::timeout, this, &ApiManager::pump);
    connect(&settings, &SettingsManager::maxConcurrentRequestsChanged, this, &ApiManager::schedule);
    connect(&settings, &SettingsManager::nsfwEnabledChanged, this, &ApiManager::cancelImageRequests);
    connect(&settings, &SettingsManager::providerSettingsChanged, this, &ApiManager::cancelGalleryPrefetch);
    connect(&settings, &SettingsManager::customApisChanged, this, &ApiManager::cancelGalleryPrefetch);
    connect(&settings, &SettingsManager::categoriesChanged, this, &ApiManager::cancelGalleryPrefetch);
    connect(&settings, &SettingsManager::apiNsfwChanged, this, &ApiManager::cancelGalleryPrefetch);
    connect(&settings, &SettingsManager::apiNsfwChanged, this, [this](const QString &id) {
        if (!m_settings.isApiNsfwEnabled(id)) {
            cancelJobs([&id](const Job &job) {
                return job.kind == Kind::Image && job.nsfw && job.provider.id == id;
            });
        }
    });
    connect(&settings, &SettingsManager::apiUpdated, this, &ApiManager::cancelProvider);
    connect(&settings, &SettingsManager::providerEnabledChanged, this, [this](const QString &id, bool enabled) {
        if (!enabled)
            cancelProvider(id);
    });
    connect(&settings, &SettingsManager::apiRemoved, this, [this](const QString &id, bool authenticated) {
        cancelProvider(id);
        if (authenticated && !CredentialStore::write(credentialKey(id), {}))
            emit requestError(tr("Could not remove the API credential from the system store."));
    });
}

ApiManager::~ApiManager()
{
    for (auto *reply : m_active.keys())
        disconnect(reply, nullptr, this, nullptr);
}

void ApiManager::fetchFromEnabledApis(int countPerApi, bool nsfw, const QString &apiId,
                                      const QStringList &tags, bool matchAll)
{
    enqueueImages(countPerApi, nsfw, apiId, tags, matchAll, ImageRequestMode::Append);
}

bool ApiManager::replenishGallery(int targetPerApi, bool nsfw, const QString &apiId,
                                  const QStringList &tags, bool matchAll)
{
    return !m_replaceGallery
        && enqueueImages(targetPerApi, nsfw, apiId, tags, matchAll, ImageRequestMode::Replenish);
}

void ApiManager::prefetchGallery(bool nsfw, const QString &apiId, const QStringList &tags, bool matchAll)
{
    if (!m_loadingImages && !m_replaceGallery)
        enqueueImages(1, nsfw, apiId, tags, matchAll, ImageRequestMode::Prefetch);
}

bool ApiManager::enqueueImages(int countPerApi, bool nsfw, const QString &apiId, const QStringList &tags,
                               bool matchAll, ImageRequestMode mode)
{
    if (countPerApi <= 0)
        return false;
    const bool prefetch = mode == ImageRequestMode::Prefetch;
    const bool replenishing = mode != ImageRequestMode::Append;
    struct Pending {
        int images = 0;
        int jobs = 0;
    };
    QHash<QString, Pending> pendingBySource;
    if (replenishing) {
        const auto countPending = [&pendingBySource, prefetch](const Job &job) {
            if (job.kind == Kind::Image && job.prefetch == prefetch) {
                auto &pending = pendingBySource[job.provider.id];
                pending.images += job.imageCount;
                ++pending.jobs;
            }
        };
        for (const auto &job : std::as_const(m_queue))
            countPending(job);
        for (const auto &active : std::as_const(m_active))
            countPending(active.job);
    }

    QStringList requestedTags;
    for (const auto &value : tags) {
        const auto tag = value.trimmed();
        if (!tag.isEmpty() && !tag.contains(u',') && !requestedTags.contains(tag, Qt::CaseInsensitive)) {
            requestedTags.append(tag);
        }
    }
    if ((!tags.isEmpty() && requestedTags.isEmpty()) || requestedTags.size() > 20) {
        return false;
    }
    const bool combined = matchAll && requestedTags.size() > 1;
    const qsizetype startingTag = requestedTags.isEmpty() ? 0 : m_tagRequestCursor % requestedTags.size();
    struct Source {
        ApiProvider provider;
        QStringList categories;
        QString secret;
        QString username;
        bool nsfw;
        int remaining;
        int requestBudget;
        qsizetype nextTag = 0;
    };
    QList<Source> sources;
    QStringList errors;
    bool enabled = false;
    for (const auto &provider : m_settings.providers()) {
        if (!provider.enabled || (!apiId.isEmpty() && provider.id != apiId))
            continue;
        enabled = true;
        int count = qMin(countPerApi, MaxJobs);
        int requestBudget = MaxJobs;
        if (replenishing) {
            const int target = qMin(count, MaxQueuedGalleryRequestsPerSource * provider.maxImagesPerRequest);
            const auto pending = pendingBySource.value(provider.id);
            requestBudget = MaxQueuedGalleryRequestsPerSource - pending.jobs;
            if (pending.images > target / 2 || requestBudget <= 0)
                continue;
            count = target - pending.images;
        }
        const auto host = origin(QUrl(provider.baseUrl));
        const qint64 now = m_clock.elapsed();
        if (m_imageTimeoutUntil.value(host) > now || m_retryAfter.value(host) - now > MaxImageRetryWaitMs)
            continue;
        const auto selection = m_settings.getEnabledCategories(provider.id);
        if (provider.usesCategory() && selection.contains("__none__"))
            continue;

        const QString secret = provider.requiresAuth() ? CredentialStore::read(credentialKey(provider.id)).secret : QString();
        const QString username = getUsername(provider.id);
        if (provider.requiresAuth() && (!supportsCredentials(QUrl(provider.baseUrl))
                                        || !validCredential(provider, secret, username))) {
            errors.append(tr("%1 requires valid credentials.").arg(provider.name));
            continue;
        }

        auto categories = provider.arbitraryTagsUseQuery && selection.isEmpty()
            ? provider.categories : m_settings.providerCategories(provider);
        if (provider.usesCategory()) {
            if (!selection.isEmpty()) {
                categories.erase(std::remove_if(categories.begin(), categories.end(), [&selection](const QString &tag) {
                    return !selection.contains(tag);
                }), categories.end());
                if (categories.isEmpty())
                    continue;
            }
            if (categories.isEmpty()) {
                errors.append(tr("%1 requires at least one category.").arg(provider.name));
                continue;
            }
        }
        if (!requestedTags.isEmpty()) {
            if (!provider.tagQueryParameter.isEmpty()) {
                categories = requestedTags;
                if (!selection.isEmpty() && provider.usesCategory()) {
                    categories.erase(std::remove_if(categories.begin(), categories.end(), [&](const QString &tag) {
                        return !selection.contains(tag, Qt::CaseInsensitive);
                    }), categories.end());
                }
                if (combined && categories.size() != requestedTags.size()) {
                    continue;
                }
            } else {
                if (!provider.usesCategory() || combined) {
                    continue;
                }
                categories.erase(std::remove_if(categories.begin(), categories.end(), [&](const QString &tag) {
                    return !requestedTags.contains(tag, Qt::CaseInsensitive);
                }), categories.end());
            }
            if (categories.isEmpty()) {
                continue;
            }
        }
        sources.append({provider, categories, secret, username,
                        nsfw && m_settings.nsfwEnabled() && provider.supportsNsfw
                            && m_settings.isApiNsfwEnabled(provider.id),
                        count, requestBudget, startingTag});
    }

    if (!enabled)
        errors.append(tr("No API sources enabled."));

    const qint64 deadline = m_clock.elapsed() + ImageBatchBudgetMs;
    const auto previousQueueSize = m_queue.size();
    for (int i = 0; i < qMin(countPerApi, MaxJobs) && !sources.isEmpty(); ++i) {
        for (auto &source : sources) {
            if (m_queue.size() + m_active.size() >= MaxJobs)
                break;
            if (source.remaining == 0 || source.requestBudget == 0)
                continue;
            QString category;
            QStringList queryTags;
            int count = qMin(source.remaining, source.provider.maxImagesPerRequest);
            if (requestedTags.isEmpty()) {
                if (source.provider.usesCategory()) {
                    category = source.categories.at(QRandomGenerator::global()->bounded(source.categories.size()));
                }
            } else {
                const auto &tag = source.categories.at(source.nextTag++ % source.categories.size());
                if (source.provider.tagQueryParameter.isEmpty()) {
                    category = tag;
                } else {
                    queryTags = combined ? source.categories : QStringList{tag};
                    if (source.provider.arbitraryTagsUseQuery) {
                        category = QStringLiteral("random");
                    }
                }
                if (!combined) {
                    count = qMin(count, qMax(1, countPerApi / static_cast<int>(source.categories.size())));
                }
            }
            source.remaining -= count;
            --source.requestBudget;
            const QUrl url = source.provider.imageUrl(category, source.nsfw, count, queryTags);
            auto request = jsonRequest(url, source.provider.requiresAuth());
            source.provider.authorize(request, source.secret, source.username);
            Job job{Kind::Image, request, source.provider,
                    queryTags.isEmpty() ? category : queryTags.size() == 1 ? queryTags.first() : QString{},
                    source.nsfw, count};
            job.deadlineAt = deadline;
            job.generation = m_imageGeneration;
            job.prefetch = prefetch;
            m_queue.append(std::move(job));
        }
        if (m_queue.size() + m_active.size() >= MaxJobs)
            break;
    }
    const bool enqueued = m_queue.size() > previousQueueSize;
    if (enqueued) {
        if (!prefetch)
            std::stable_partition(m_queue.begin(), m_queue.end(), [](const Job &job) { return !job.prefetch; });
        if (!requestedTags.isEmpty()) {
            qsizetype tagAdvance = countPerApi;
            if (replenishing) {
                tagAdvance = 0;
                for (const auto &source : std::as_const(sources))
                    tagAdvance = qMax(tagAdvance, source.nextTag - startingTag);
            }
            m_tagRequestCursor = (startingTag + tagAdvance) % requestedTags.size();
        }
        schedule();
        updateLoading();
    }
    if (!prefetch) {
        for (const auto &error : errors)
            emit requestError(error);
    }
    return enqueued;
}

void ApiManager::refreshGallery(int countPerApi, bool nsfw, const QString &apiId,
                                const QStringList &tags, bool matchAll)
{
    cancelImageRequests();
    m_replaceGallery = true;
    fetchFromEnabledApis(countPerApi, nsfw, apiId, tags, matchAll);
    if (!m_loadingImages)
        m_replaceGallery = false;
}

bool ApiManager::takeGalleryReplacement()
{
    return std::exchange(m_replaceGallery, false);
}

void ApiManager::cancelImageRequests()
{
    ++m_imageGeneration;
    m_replaceGallery = false;
    cancelJobs([](const Job &job) { return job.kind == Kind::Image; });
    emit galleryPrefetchReset();
}

void ApiManager::cancelGalleryPrefetch()
{
    cancelJobs([](const Job &job) { return job.prefetch; });
    emit galleryPrefetchReset();
}

QVariantMap ApiManager::getProviderInfo(const QString &apiId) const
{
    const auto provider = m_settings.provider(apiId);
    return provider ? provider->info() : QVariantMap{};
}

QStringList ApiManager::getCategories(const QString &apiId) const
{
    const auto provider = m_settings.provider(apiId);
    return provider ? m_settings.providerCategories(*provider) : QStringList{};
}

bool ApiManager::supportsTagsFetch(const QString &apiId) const
{
    const auto provider = m_settings.provider(apiId);
    return provider && !provider->tagsEndpoint.isEmpty();
}

void ApiManager::fetchTags(const QString &apiId)
{
    const auto provider = m_settings.provider(apiId);
    const auto matches = [&apiId](const Job &job) { return job.kind == Kind::Tags && job.provider.id == apiId; };
    if (std::any_of(m_queue.cbegin(), m_queue.cend(), matches)
        || std::any_of(m_active.cbegin(), m_active.cend(), [&matches](const Active &active) { return matches(active.job); })) {
        return;
    }
    if (!provider || provider->tagsEndpoint.isEmpty() || m_queue.size() + m_active.size() >= MaxJobs) {
        emit tagsRequestFinished(apiId);
        return;
    }

    const QString secret = provider->requiresAuth() ? CredentialStore::read(credentialKey(apiId)).secret : QString();
    const QString username = getUsername(apiId);
    if (provider->requiresAuth() && (!supportsCredentials(QUrl(provider->baseUrl))
                                     || !validCredential(*provider, secret, username))) {
        emit requestError(tr("%1 requires valid credentials.").arg(provider->name));
        emit tagsRequestFinished(apiId);
        return;
    }

    auto request = jsonRequest(ApiProvider::endpointUrl(provider->baseUrl, provider->tagsEndpoint), provider->requiresAuth());
    provider->authorize(request, secret, username);
    m_queue.prepend({Kind::Tags, request, *provider, {}, false});
    schedule();
}

void ApiManager::discoverTags(const QString &baseUrl)
{
    cancelTagsDiscovery();
    if (!ApiProvider::isHttpUrl(ApiProvider::endpointUrl(baseUrl, DiscoveryEndpoints.first()))
        || m_queue.size() + m_active.size() >= MaxJobs) {
        emit tagsDiscoveryFailed(baseUrl);
        return;
    }
    m_discoveryBase = baseUrl;
    m_discoveryIndex = 0;
    enqueueDiscoveryProbe();
}

void ApiManager::enqueueDiscoveryProbe()
{
    const auto endpoint = DiscoveryEndpoints.at(m_discoveryIndex);
    auto request = jsonRequest(ApiProvider::endpointUrl(m_discoveryBase, endpoint), false);
    m_queue.prepend({Kind::Discovery, request, {}, endpoint});
    schedule();
    emit tagsDiscoveryProgress(m_discoveryBase, m_discoveryIndex + 1, DiscoveryEndpoints.size());
}

void ApiManager::cancelTagsDiscovery()
{
    m_discoveryBase.clear();
    cancelJobs([](const Job &job) { return job.kind == Kind::Discovery; });
}

void ApiManager::cancelProvider(const QString &id)
{
    cancelJobs([&id](const Job &job) { return job.kind != Kind::Discovery && job.provider.id == id; });
}

void ApiManager::cancelJobs(const std::function<bool(const Job &)> &matches)
{
    QSet<QString> cancelledTags;
    m_queue.erase(std::remove_if(m_queue.begin(), m_queue.end(), [&](const Job &job) {
        if (!matches(job))
            return false;
        if (job.kind == Kind::Tags)
            cancelledTags.insert(job.provider.id);
        return true;
    }), m_queue.end());

    for (auto it = m_active.begin(); it != m_active.end();) {
        if (!matches(it->job)) {
            ++it;
            continue;
        }
        if (it->job.kind == Kind::Tags)
            cancelledTags.insert(it->job.provider.id);
        auto *reply = it.key();
        it = m_active.erase(it);
        disconnect(reply, nullptr, this, nullptr);
        reply->abort();
        reply->deleteLater();
    }
    schedule();
    updateLoading();
    for (const auto &id : cancelledTags)
        emit tagsRequestFinished(id);
}

void ApiManager::schedule()
{
    m_pump.start(0);
}

void ApiManager::pump()
{
    QHash<QString, int> activePerOrigin;
    for (const auto &active : std::as_const(m_active))
        ++activePerOrigin[origin(active.job.request.url())];

    const qint64 now = m_clock.elapsed();
    for (auto it = m_retryAfter.begin(); it != m_retryAfter.end();) {
        if (it.value() <= now)
            it = m_retryAfter.erase(it);
        else
            ++it;
    }

    for (auto it = m_imageTimeoutUntil.begin(); it != m_imageTimeoutUntil.end();) {
        if (it.value() <= now)
            it = m_imageTimeoutUntil.erase(it);
        else
            ++it;
    }

    m_queue.removeIf([now](const Job &job) { return job.deadlineAt != 0 && job.deadlineAt <= now; });
    qint64 nextReady = MaxRetryWaitMs + 1;
    for (const auto &job : std::as_const(m_queue)) {
        if (job.deadlineAt != 0)
            nextReady = qMin(nextReady, job.deadlineAt - now);
    }
    qsizetype index = 0;
    while (index < m_queue.size() && m_active.size() < m_settings.maxConcurrentRequests()) {
        const auto host = origin(m_queue.at(index).request.url());
        const auto wait = qMax(m_queue.at(index).readyAt, m_retryAfter.value(host)) - now;
        const int maxWait = m_queue.at(index).kind == Kind::Image ? MaxImageRetryWaitMs : MaxRetryWaitMs;
        if (wait > maxWait) {
            const auto job = m_queue.takeAt(index);
            complete(job, {}, {}, tr("HTTP 429. The server requested a longer pause."));
            continue;
        }
        if (wait > 0) {
            nextReady = qMin(nextReady, wait);
            ++index;
            continue;
        }
        if (activePerOrigin.value(host) >= MaxPerOrigin) {
            ++index;
            continue;
        }
        ++activePerOrigin[host];
        start(m_queue.takeAt(index));
    }
    if (nextReady <= MaxRetryWaitMs && !m_pump.isActive())
        m_pump.start(static_cast<int>(nextReady));
    updateLoading();
}

void ApiManager::start(Job job)
{
    const qint64 startedAt = m_clock.elapsed();
    auto *reply = m_network.get(job.request);
    reply->setReadBufferSize(MaxResponseBytes + 1);
    int timeout = RequestTimeoutMs;
    bool limitedByProviderTimeout = false;
    if (job.kind == Kind::Discovery)
        timeout = DiscoveryTimeoutMs;
    else if (job.kind == Kind::Image) {
        const auto batchTimeRemaining = job.deadlineAt - startedAt;
        limitedByProviderTimeout = batchTimeRemaining >= job.provider.imageRequestTimeoutMs;
        timeout = static_cast<int>(std::clamp<qint64>(batchTimeRemaining, 1, job.provider.imageRequestTimeoutMs));
    }
    ++job.attempts;
    m_active.insert(reply, Active{std::move(job), {}, false, false, startedAt, limitedByProviderTimeout});
    connect(reply, &QIODevice::readyRead, this, [this, reply] { readResponse(reply); });
    connect(reply, &QNetworkReply::finished, this, [this, reply] { finish(reply); });
    QTimer::singleShot(timeout, Qt::PreciseTimer, reply, [this, reply] {
        auto it = m_active.find(reply);
        if (it != m_active.end()) {
            it->timedOut = true;
            reply->abort();
        }
    });
}

void ApiManager::readResponse(QNetworkReply *reply)
{
    auto it = m_active.find(reply);
    if (it == m_active.end() || !reply->isReadable())
        return;
    it->body += reply->read(MaxResponseBytes + 1 - it->body.size());
    if (it->body.size() > MaxResponseBytes) {
        it->tooLarge = true;
        if (!reply->isFinished())
            reply->abort();
    }
}

void ApiManager::finish(QNetworkReply *reply)
{
    readResponse(reply);
    auto active = m_active.take(reply);
    auto &job = active.job;
    const auto error = reply->error();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const auto url = reply->url();
    const qint64 now = m_clock.elapsed();
    const qint64 wait = retryWait(reply->rawHeader("Retry-After"));
    reply->deleteLater();

    qCDebug(logApi).noquote() << "Response for" << job.provider.id
                            << "- attempt" << job.attempts << "HTTP" << status << error;

    if (status == 429 && job.kind != Kind::Discovery) {
        const auto host = origin(job.request.url());
        m_retryAfter[host] = qMax(m_retryAfter.value(host), now + wait);
    }
    const bool imageTimeout = job.kind == Kind::Image
        && (active.timedOut || error == QNetworkReply::TimeoutError);
    if (!job.prefetch && imageTimeout && (error == QNetworkReply::TimeoutError || active.limitedByProviderTimeout)) {
        const auto host = origin(job.request.url());
        m_imageTimeoutUntil[host] = now + ImageTimeoutPauseMs;
        m_queue.removeIf([&host](const Job &pending) {
            return pending.kind == Kind::Image && origin(pending.request.url()) == host;
        });
    }
    const int maxWait = job.kind == Kind::Image ? MaxImageRetryWaitMs : MaxRetryWaitMs;
    if (!active.tooLarge && !imageTimeout && job.kind != Kind::Discovery && job.attempts < 2
        && (active.timedOut || transientError(error, status)) && wait <= maxWait) {
        job.readyAt = now + wait;
        m_queue.append(std::move(job));
        schedule();
        return;
    }

    QString failure;
    if (active.tooLarge)
        failure = tr("JSON response exceeds 1 MiB.");
    else if (active.timedOut || error == QNetworkReply::TimeoutError)
        failure = tr("Request timed out.");
    else if (status != 0 && (status < 200 || status >= 300))
        failure = tr("HTTP %1.").arg(status);
    else if (error != QNetworkReply::NoError)
        failure = tr("Network error (%1).").arg(static_cast<int>(error));

    {
        const QScopedValueRollback processing(m_processingImageReplies,
                                              m_processingImageReplies + (job.kind == Kind::Image && !job.prefetch));
        if (!failure.isEmpty() && job.kind == Kind::Image) {
            if (!job.prefetch && reportImageError(job.provider, failure)) {
                qCWarning(logApi).noquote() << "Image API transfer failed:" << job.provider.id << "HTTP" << status
                                           << "network" << error << "timeout" << active.timedOut
                                           << "elapsed ms" << now - active.startedAt;
            }
        } else {
            complete(job, active.body, url, failure);
        }
    }
    schedule();
    updateLoading();
}

void ApiManager::complete(const Job &job, const QByteArray &body, const QUrl &url, QString error)
{
    QJsonValue root;
    if (error.isEmpty()) {
        const auto doc = QJsonDocument::fromJson(body);
        if (doc.isNull()) {
            error = tr("Invalid JSON response.");
        } else {
            root = doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object());
            if (applicationError(root))
                error = tr("The API returned an error response.");
        }
    }

    if (job.kind == Kind::Discovery) {
        const auto tags = error.isEmpty() ? discoverApiTags(root) : std::nullopt;
        if (tags) {
            const auto base = std::exchange(m_discoveryBase, {});
            emit tagsDiscovered(base, tags->names, job.category, tags->listPath, tags->namePath);
        } else if (++m_discoveryIndex < DiscoveryEndpoints.size()) {
            enqueueDiscoveryProbe();
        } else {
            const auto base = std::exchange(m_discoveryBase, {});
            emit tagsDiscoveryFailed(base);
        }
        return;
    }

    const auto &provider = job.provider;
    if (job.kind == Kind::Tags) {
        const auto tags = error.isEmpty() ? readApiTags(root, provider.tagsListPath, provider.tagNamePath) : QStringList{};
        if (tags.isEmpty()) {
            if (error.isEmpty())
                error = tr("No tags found in the response.");
            qCWarning(logApi).noquote() << "Tag request failed for" << provider.id << "-" << error;
            emit requestError(tr("%1: %2").arg(provider.name, error));
        } else {
            m_settings.setLastTagsScanTime(provider.id, QDateTime::currentMSecsSinceEpoch());
            m_settings.setCustomTags(provider.id, tags);
            emit tagsReceived(provider.id, tags);
        }
        emit tagsRequestFinished(provider.id);
        return;
    }

    if (!error.isEmpty()) {
        if (!job.prefetch && reportImageError(provider, error))
            qCWarning(logApi).noquote() << "Image API response rejected for" << provider.id;
        return;
    }

    if (job.generation != m_imageGeneration)
        return;

    const auto collection = ApiProvider::jsonValue(root, provider.imageListPath);
    if (collection.isArray() && collection.toArray().isEmpty())
        return;

    QSet<QString> urls;
    bool ratingRejected = false;
    for (const auto &item : provider.imageItems(root)) {
        const auto value = ApiProvider::jsonValue(item, provider.imageUrlPath).toString().trimmed();
        const QUrl reference(value, QUrl::StrictMode);
        const QUrl media = reference.isValid() && !reference.isEmpty() ? url.resolved(reference) : QUrl{};
        if (!ApiProvider::isHttpUrl(media))
            continue;
        const bool isNsfw = provider.imageIsNsfw(item, job.nsfw);
        if (!job.nsfw && isNsfw) {
            ratingRejected = true;
            continue;
        }

        ImageInfo image;
        image.url = media.toString(QUrl::FullyEncoded);
        if (urls.contains(image.url))
            continue;
        urls.insert(image.url);
        image.id = QString::fromLatin1(QCryptographicHash::hash(image.url.toUtf8(), QCryptographicHash::Sha256).toHex().left(16));
        if (!provider.previewUrlPath.isEmpty()) {
            const QUrl thumbnail(ApiProvider::jsonValue(item, provider.previewUrlPath).toString(), QUrl::StrictMode);
            if (ApiProvider::isHttpUrl(thumbnail) && thumbnail != media)
                image.previewUrl = thumbnail.toString(QUrl::FullyEncoded);
        }
        image.sourceApi = provider.id;
        image.tag = job.category;
        if (!provider.imageTagsPath.isEmpty())
            image.tags = readApiTags(item, provider.imageTagsPath, {});
        image.isNsfw = isNsfw;
        image.isGif = media.path().endsWith(".gif", Qt::CaseInsensitive);
        if (job.prefetch)
            emit prefetchedImageReceived(image);
        else
            emit imageReceived(image);
        if (job.generation != m_imageGeneration || urls.size() >= job.imageCount)
            break;
    }
    if (urls.isEmpty() && !job.prefetch) {
        const auto errorMessage = ratingRejected ? tr("The image rating does not match the requested mode.")
                                                : tr("The response does not contain a valid image URL.");
        if (reportImageError(provider, errorMessage))
            qCWarning(logApi).noquote() << "No usable image URL from" << provider.id << "rating mismatch" << ratingRejected;
    }
}

bool ApiManager::reportImageError(const ApiProvider &provider, const QString &error)
{
    const auto now = m_clock.elapsed();
    auto &recentErrors = m_recentImageErrors[provider.id];
    recentErrors.removeIf([now](const QHash<QString, qint64>::iterator &entry) { return entry.value() <= now; });
    if (recentErrors.contains(error))
        return false;
    recentErrors.insert(error, now + ImageErrorNotificationIntervalMs);
    emit requestError(tr("%1: %2").arg(provider.name, error));
    return true;
}

void ApiManager::updateLoading()
{
    const bool loading = m_processingImageReplies > 0 || std::any_of(m_queue.cbegin(), m_queue.cend(), [](const Job &job) {
        return job.kind == Kind::Image && !job.prefetch;
    }) || std::any_of(m_active.cbegin(), m_active.cend(), [](const Active &active) {
        return active.job.kind == Kind::Image && !active.job.prefetch;
    });
    if (!loading)
        m_replaceGallery = false;
    if (m_loadingImages != loading) {
        m_loadingImages = loading;
        emit isLoadingChanged();
    }
}

QString ApiManager::saveCustomProvider(QVariantMap config, const QString &credential, const QString &username)
{
    QString id = config.value("id").toString();
    const bool adding = id.isEmpty();
    if (adding)
        id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const auto previous = m_settings.provider(id);
    if (!adding && ((previous && previous->isBuiltIn) || m_settings.getCustomApi(id).isEmpty()))
        return tr("Unknown custom provider.");

    config = {
        {"name", config.value("name")}, {"url", config.value("url")},
        {"imageEndpoint", config.value("imageEndpoint")}, {"imageUrlPath", config.value("imageUrlPath", "url")},
        {"tagsEndpoint", config.value("tagsEndpoint")}, {"tagsListPath", config.value("tagsListPath")},
        {"tagNamePath", config.value("tagNamePath")}, {"categories", config.value("categories").toStringList()},
        {"supportsNsfw", config.value("supportsNsfw")}, {"authType", config.value("authType", 0)}
    };
    config.insert("id", id);
    config.insert("enabled", previous ? previous->enabled : true);
    const auto provider = ApiProvider::fromSettings(config);
    if (!provider)
        return tr("Check the API URL, endpoint and JSON paths.");
    if (provider->supportsNsfw && !provider->imageEndpoint.contains("{type}"))
        return tr("An API that supports NSFW must use {type} in its image endpoint.");
    if (provider->usesCategory() && provider->categories.isEmpty())
        return tr("This image endpoint requires at least one category.");
    if (provider->requiresAuth() && !supportsCredentials(QUrl(provider->baseUrl)))
        return tr("API credentials require HTTPS or a loopback address.");
    if (!validCredential(*provider, credential, username))
        return tr("Enter valid API credentials.");
    if ((provider->requiresAuth() || (previous && previous->requiresAuth()))
        && !CredentialStore::write(credentialKey(id), provider->requiresAuth() ? credential : QString{})) {
        return tr("Could not update the API credential in the system store.");
    }

    if (provider->auth == AuthType::BasicAuth)
        config.insert("username", username);
    if (previous && (previous->baseUrl != provider->baseUrl || previous->tagsEndpoint != provider->tagsEndpoint
                     || previous->tagsListPath != provider->tagsListPath || previous->tagNamePath != provider->tagNamePath)) {
        m_settings.setLastTagsScanTime(id, 0);
        m_settings.setCustomTags(id, {});
    }
    if (adding)
        m_settings.addCustomApi(config);
    else
        m_settings.updateCustomApi(id, config);
    emit apiKeyChanged(id);
    return {};
}

QString ApiManager::getApiKey(const QString &apiId) const
{
    const auto provider = m_settings.provider(apiId);
    if (!provider || !provider->requiresAuth() || provider->auth == AuthType::BasicAuth)
        return {};
    return CredentialStore::read(credentialKey(apiId)).secret;
}

bool ApiManager::setApiKey(const QString &apiId, const QString &secret)
{
    const auto provider = m_settings.provider(apiId);
    if (!provider || !provider->requiresAuth() || provider->auth == AuthType::BasicAuth)
        return false;
    if ((!secret.isEmpty() && !validCredential(*provider, secret, {}))
        || !CredentialStore::write(credentialKey(apiId), secret)) {
        emit requestError(tr("Could not update the API credential in the system store."));
        return false;
    }
    cancelProvider(apiId);
    emit apiKeyChanged(apiId);
    return true;
}

QString ApiManager::getUsername(const QString &apiId) const
{
    return m_settings.getCustomApi(apiId).value("username").toString();
}

QString ApiManager::getPassword(const QString &apiId) const
{
    const auto provider = m_settings.provider(apiId);
    if (!provider || provider->auth != AuthType::BasicAuth)
        return {};
    return CredentialStore::read(credentialKey(apiId)).secret;
}

bool ApiManager::hasValidCredentials(const QString &apiId) const
{
    const auto provider = m_settings.provider(apiId);
    return provider && (!provider->requiresAuth()
        || validCredential(*provider, CredentialStore::read(credentialKey(apiId)).secret, getUsername(apiId)));
}
