#pragma once

#include "../providers/ApiProvider.h"
#include <QElapsedTimer>
#include <QHash>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QTimer>
#include <QVariantMap>
#include <functional>

class QNetworkReply;
class SettingsManager;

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
    QString previewUrl;
    QString sourceApi;
    QString tag;
    QStringList tags;
    bool isGif = false;
    bool isNsfw = false;
    bool isFavorite = false;
    int width = 0;
    int height = 0;
    qint64 timestamp = 0;

    QVariantMap toVariantMap() const;
};

Q_DECLARE_METATYPE(ImageInfo)

class ApiManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool isLoading READ isLoading NOTIFY isLoadingChanged)

public:
    explicit ApiManager(SettingsManager &settings, QObject *parent = nullptr);
    ~ApiManager() override;

    bool isLoading() const { return m_loadingImages; }

    Q_INVOKABLE void fetchFromEnabledApis(int countPerApi, bool nsfw, const QString &apiId = {},
                                          const QStringList &tags = {}, bool matchAll = false);
    Q_INVOKABLE bool replenishGallery(int targetPerApi, bool nsfw, const QString &apiId,
                                      const QStringList &tags, bool matchAll);
    Q_INVOKABLE void prefetchGallery(bool nsfw, const QString &apiId, const QStringList &tags, bool matchAll);
    Q_INVOKABLE void refreshGallery(int countPerApi, bool nsfw, const QString &apiId,
                                    const QStringList &tags, bool matchAll);
    bool takeGalleryReplacement();
    quint64 imageGeneration() const { return m_imageGeneration; }
    Q_INVOKABLE void cancelImageRequests();
    Q_INVOKABLE QVariantMap getProviderInfo(const QString &apiId) const;
    Q_INVOKABLE QStringList getCategories(const QString &apiId) const;
    Q_INVOKABLE bool supportsTagsFetch(const QString &apiId) const;
    Q_INVOKABLE void fetchTags(const QString &apiId);
    Q_INVOKABLE void discoverTags(const QString &baseUrl);
    Q_INVOKABLE void cancelTagsDiscovery();
    Q_INVOKABLE QString saveCustomProvider(QVariantMap config, const QString &credential, const QString &username);
    Q_INVOKABLE QString getApiKey(const QString &apiId) const;
    Q_INVOKABLE bool setApiKey(const QString &apiId, const QString &secret);
    Q_INVOKABLE QString getUsername(const QString &apiId) const;
    Q_INVOKABLE QString getPassword(const QString &apiId) const;
    Q_INVOKABLE bool hasValidCredentials(const QString &apiId) const;

signals:
    void isLoadingChanged();
    void imageReceived(const ImageInfo &image);
    void prefetchedImageReceived(const ImageInfo &image);
    void galleryPrefetchReset();
    void tagsReceived(const QString &apiId, const QStringList &tags);
    void tagsRequestFinished(const QString &apiId);
    void tagsDiscovered(const QString &baseUrl, const QStringList &tags, const QString &endpoint,
                        const QString &listPath, const QString &namePath);
    void tagsDiscoveryFailed(const QString &baseUrl);
    void tagsDiscoveryProgress(const QString &baseUrl, int current, int total);
    void requestError(const QString &error);
    void apiKeyChanged(const QString &apiId);

private:
    enum class Kind { Image, Tags, Discovery };
    enum class ImageRequestMode { Append, Replenish, Prefetch };
    struct Job {
        Kind kind;
        QNetworkRequest request;
        ApiProvider provider;
        QString category;
        bool nsfw = false;
        int imageCount = 1;
        int attempts = 0;
        qint64 readyAt = 0;
        qint64 deadlineAt = 0;
        quint64 generation = 0;
        bool prefetch = false;
    };
    struct Active {
        Job job;
        QByteArray body;
        bool tooLarge = false;
        bool timedOut = false;
        qint64 startedAt = 0;
        bool limitedByProviderTimeout = false;
    };

    bool enqueueImages(int countPerApi, bool nsfw, const QString &apiId, const QStringList &tags,
                       bool matchAll, ImageRequestMode mode);
    void enqueueDiscoveryProbe();
    void schedule();
    void pump();
    void start(Job job);
    void readResponse(QNetworkReply *reply);
    void finish(QNetworkReply *reply);
    void complete(const Job &job, const QByteArray &body, const QUrl &url, QString error);
    void cancelJobs(const std::function<bool(const Job &)> &matches);
    void cancelProvider(const QString &id);
    void cancelGalleryPrefetch();
    void updateLoading();
    bool reportImageError(const ApiProvider &provider, const QString &error);

    SettingsManager &m_settings;
    QNetworkAccessManager m_network;
    QTimer m_pump;
    QElapsedTimer m_clock;
    QList<Job> m_queue;
    QHash<QNetworkReply *, Active> m_active;
    QHash<QString, qint64> m_retryAfter;
    QHash<QString, qint64> m_imageTimeoutUntil;
    QHash<QString, QHash<QString, qint64>> m_recentImageErrors;
    quint64 m_imageGeneration = 0;
    int m_processingImageReplies = 0;
    bool m_replaceGallery = false;
    qsizetype m_tagRequestCursor = 0;
    bool m_loadingImages = false;
    QString m_discoveryBase;
    int m_discoveryIndex = 0;
};
