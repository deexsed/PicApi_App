#include "managers/ApiManager.h"
#include "managers/SettingsManager.h"

#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxy>
#include <QSettings>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>
#include <algorithm>

class ApiManagerTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void imageDensityUsesCanonicalValue();
    void customProviderSurvivesRestart();
    void retryAndRejectInvalidResponses();
    void emptyImageBatchesAndRepeatedErrors();
    void nsfwRequiresGlobalAndSourcePermission();
    void disablingNsfwCancelsOutstandingRequests();
    void cancelImagesWhileTagScanContinues();
    void invalidConfigAndEscaping();
    void jsonPathsPreserveArrayAndObjectAccess();
    void discoveryTimeoutAdvancesToNextEndpoint();
    void builtInBatchFormats();
    void selectedTagsDriveCategoryRequests();
    void slowImageOriginDoesNotHoldOtherSources_data();
    void slowImageOriginDoesNotHoldOtherSources();
    void galleryReplenishesWithoutWaitingForSlowSource();
    void galleryPrefetchIsSeparateFromVisibleLoading();
    void imageBatchDeadlineIncludesQueueTime();
    void refreshCompletesAfterLastResultDelivery();

private:
    QTemporaryDir m_directory;
};

namespace {
class HttpServer : public QTcpServer
{
public:
    struct Response {
        QByteArray body;
        QByteArray status = "200 OK";
        QByteArray headers;
        int delay = 0;
    };

    explicit HttpServer(std::function<Response(const QByteArray &)> respond)
    {
        connect(this, &QTcpServer::newConnection, this, [this, respond] {
            auto *socket = nextPendingConnection();
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            connect(socket, &QIODevice::readyRead, this, [this, socket, respond] {
                if (!socket->peek(socket->bytesAvailable()).contains("\r\n\r\n"))
                    return;
                const auto request = socket->readAll();
                requests.append(request.split(' ').value(1));
                const auto response = respond(requests.last());
                QTimer::singleShot(response.delay, socket, [socket, response] {
                    socket->write("HTTP/1.1 " + response.status + "\r\nContent-Type: application/json\r\n"
                                  + response.headers + "Connection: close\r\nContent-Length: "
                                  + QByteArray::number(response.body.size()) + "\r\n\r\n" + response.body);
                    socket->disconnectFromHost();
                });
            });
        });
        setProxy(QNetworkProxy::NoProxy);
    }

    QString baseUrl() const { return QString("http://127.0.0.1:%1/api").arg(serverPort()); }

    QList<QByteArray> requests;
};

QVariantMap profile(const HttpServer &server, const QString &endpoint, const QString &path = "[0].media")
{
    return {{"name", "Test anime source"}, {"url", server.baseUrl()}, {"imageEndpoint", endpoint},
            {"imageUrlPath", path}, {"categories", QStringList{"neko"}}};
}

const QByteArray Image = R"([{"media":"/img/picture.GIF?token=fixture"}])";

ImageInfo imageAt(const QSignalSpy &spy, int index = 0)
{
    return qvariant_cast<ImageInfo>(spy.at(index).at(0));
}
}

void ApiManagerTest::initTestCase()
{
    QVERIFY(m_directory.isValid());
    QCoreApplication::setOrganizationName("PicApiTests");
    QCoreApplication::setApplicationName("ApiManagerTest");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_directory.path());
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, m_directory.path());
    QNetworkProxy::setApplicationProxy(QNetworkProxy::NoProxy);
}

void ApiManagerTest::imageDensityUsesCanonicalValue()
{
    {
        QSettings storage;
        storage.setValue("ui/imageSize", "medium");
    }
    SettingsManager settings;
    QSignalSpy changed(&settings, &SettingsManager::imageSizeChanged);
    QCOMPARE(settings.imageSize(), QStringLiteral("normal"));
    settings.setImageSize("normal");
    QCOMPARE(QSettings().value("ui/imageSize").toString(), QStringLiteral("normal"));
    QCOMPARE(changed.count(), 0);
    settings.setImageSize("large");
    QCOMPARE(settings.imageSize(), QStringLiteral("large"));
    QCOMPARE(changed.count(), 1);
}

void ApiManagerTest::init()
{
    QSettings storage;
    storage.clear();
    storage.sync();
}

void ApiManagerTest::customProviderSurvivesRestart()
{
    HttpServer server([](const auto &) { return HttpServer::Response{Image}; });
    QVERIFY(server.listen(QHostAddress::LocalHost));
    {
        SettingsManager settings;
        for (const auto &provider : ApiProvider::builtIns())
            settings.setProviderEnabled(provider.id, false);
        ApiManager api(settings);
        const auto config = profile(server, "/images/{category}");
        QCOMPARE(api.saveCustomProvider(config, {}, {}), QString());
        QCOMPARE(settings.getEnabledProviderIds().size(), 1);
    }
    SettingsManager settings;
    ApiManager api(settings);
    QSignalSpy images(&api, &ApiManager::imageReceived);
    QSignalSpy loading(&api, &ApiManager::isLoadingChanged);
    api.fetchFromEnabledApis(1, false);
    QVERIFY(api.isLoading());
    QTRY_COMPARE(images.size(), 1);
    QTRY_VERIFY(!api.isLoading());
    QCOMPARE(loading.size(), 2);
    QCOMPARE(server.requests, QList<QByteArray>{"/api/images/neko"});
    QCOMPARE(imageAt(images).tag, "neko");
    QVERIFY(imageAt(images).isGif);
    QVERIFY(imageAt(images).url.endsWith("/img/picture.GIF?token=fixture"));

    const auto id = settings.getEnabledProviderIds().first();
    settings.setEnabledCategories(id, {"__none__"});
    api.fetchFromEnabledApis(1, false);
    QVERIFY(!api.isLoading());
    QTest::qWait(40);
    QCOMPARE(server.requests.size(), 1);
}

void ApiManagerTest::nsfwRequiresGlobalAndSourcePermission()
{
    HttpServer server([](const auto &) { return HttpServer::Response{Image}; });
    QVERIFY(server.listen(QHostAddress::LocalHost));
    SettingsManager settings;
    for (const auto &provider : ApiProvider::builtIns())
        settings.setProviderEnabled(provider.id, false);
    ApiManager api(settings);
    auto config = profile(server, "/images/{type}");
    config.insert("supportsNsfw", true);
    QCOMPARE(api.saveCustomProvider(config, {}, {}), QString());
    const auto id = settings.getEnabledProviderIds().first();
    QSignalSpy images(&api, &ApiManager::imageReceived);

    QVERIFY(settings.isApiNsfwEnabled(id));
    api.fetchFromEnabledApis(1, true);
    QTRY_COMPARE(images.size(), 1);
    QCOMPARE(server.requests.last(), "/api/images/sfw");
    QVERIFY(!imageAt(images, 0).isNsfw);

    settings.setNsfwEnabled(true);
    settings.setApiNsfwEnabled(id, false);
    api.fetchFromEnabledApis(1, true);
    QTRY_COMPARE(images.size(), 2);
    QCOMPARE(server.requests.last(), "/api/images/sfw");

    settings.setApiNsfwEnabled(id, true);
    api.fetchFromEnabledApis(1, false);
    QTRY_COMPARE(images.size(), 3);
    QCOMPARE(server.requests.last(), "/api/images/sfw");

    api.fetchFromEnabledApis(1, true);
    QTRY_COMPARE(images.size(), 4);
    QCOMPARE(server.requests.last(), "/api/images/nsfw");
    QVERIFY(imageAt(images, 3).isNsfw);
}

void ApiManagerTest::disablingNsfwCancelsOutstandingRequests()
{
    HttpServer server([](const auto &path) {
        return HttpServer::Response{Image, "200 OK", {}, path.endsWith("/nsfw") ? 400 : 0};
    });
    QVERIFY(server.listen(QHostAddress::LocalHost));
    SettingsManager settings;
    for (const auto &provider : ApiProvider::builtIns())
        settings.setProviderEnabled(provider.id, false);
    ApiManager api(settings);
    auto config = profile(server, "/images/{type}");
    config.insert("supportsNsfw", true);
    QCOMPARE(api.saveCustomProvider(config, {}, {}), QString());
    QSignalSpy images(&api, &ApiManager::imageReceived);

    settings.setNsfwEnabled(true);
    api.fetchFromEnabledApis(3, true);
    QTRY_VERIFY(!server.requests.isEmpty());
    QCOMPARE(server.requests.first(), "/api/images/nsfw");
    settings.setNsfwEnabled(false);
    QVERIFY(!api.isLoading());

    api.fetchFromEnabledApis(1, false);
    QTRY_COMPARE(images.size(), 1);
    QCOMPARE(server.requests.last(), "/api/images/sfw");
    QTest::qWait(450);
    QCOMPARE(images.size(), 1);
    QVERIFY(!imageAt(images).isNsfw);
}

void ApiManagerTest::retryAndRejectInvalidResponses()
{
    int attempts = 0;
    HttpServer server([&](const auto &) {
        ++attempts;
        if (attempts == 1)
            return HttpServer::Response{"{}", "429 Too Many Requests", "Retry-After: 1\r\n"};
        if (attempts == 2)
            return HttpServer::Response{Image};
        if (attempts == 3)
            return HttpServer::Response{R"([{"media":"file:///invalid"}])"};
        return HttpServer::Response{QByteArray(1024 * 1024 + 1, ' ')};
    });
    QVERIFY(server.listen(QHostAddress::LocalHost));
    SettingsManager settings;
    for (const auto &provider : ApiProvider::builtIns())
        settings.setProviderEnabled(provider.id, false);
    ApiManager api(settings);
    QCOMPARE(api.saveCustomProvider(profile(server, "/image"), {}, {}), QString());
    QSignalSpy images(&api, &ApiManager::imageReceived);
    QSignalSpy errors(&api, &ApiManager::requestError);
    QElapsedTimer timer;
    timer.start();
    api.fetchFromEnabledApis(1, false);
    QTRY_COMPARE_WITH_TIMEOUT(images.size(), 1, 4000);
    QVERIFY(timer.elapsed() >= 900);
    QCOMPARE(attempts, 2);
    QCOMPARE(errors.size(), 0);
    api.fetchFromEnabledApis(1, false);
    QTRY_COMPARE(errors.size(), 1);
    QVERIFY(!api.isLoading());
    api.fetchFromEnabledApis(1, false);
    QTRY_COMPARE(errors.size(), 2);
    QVERIFY(errors.last().first().toString().contains("1 MiB"));
    QCOMPARE(images.size(), 1);
}

void ApiManagerTest::emptyImageBatchesAndRepeatedErrors()
{
    const QList<QByteArray> responses{
        "[]", "[]", R"([{"media":"file:///invalid"}])",
        R"([{"media":"file:///invalid"}])", Image
    };
    int requests = 0;
    HttpServer server([&](const auto &) {
        return HttpServer::Response{responses.value(requests++)};
    });
    QVERIFY(server.listen(QHostAddress::LocalHost));
    SettingsManager settings;
    for (const auto &provider : ApiProvider::builtIns())
        settings.setProviderEnabled(provider.id, false);
    ApiManager api(settings);
    QCOMPARE(api.saveCustomProvider(profile(server, "/image"), {}, {}), QString());
    QSignalSpy images(&api, &ApiManager::imageReceived);
    QSignalSpy errors(&api, &ApiManager::requestError);

    for (const int expectedErrors : {0, 0, 1, 1, 1}) {
        api.fetchFromEnabledApis(1, false);
        QVERIFY(api.isLoading());
        QTRY_VERIFY(!api.isLoading());
        QCOMPARE(errors.size(), expectedErrors);
    }
    QCOMPARE(requests, responses.size());
    QCOMPARE(images.size(), 1);
}

void ApiManagerTest::cancelImagesWhileTagScanContinues()
{
    HttpServer server([](const auto &path) {
        if (path == "/api/tags")
            return HttpServer::Response{R"({"tags":[{"name":"catgirl"},{"name":"catgirl"},{"name":"neko"}]})",
                                        "200 OK", {}, 150};
        if (path == "/api/image")
            return HttpServer::Response{Image, "200 OK", {}, 400};
        return HttpServer::Response{"{}", "404 Not Found"};
    });
    QVERIFY(server.listen(QHostAddress::LocalHost));
    SettingsManager settings;
    for (const auto &provider : ApiProvider::builtIns())
        settings.setProviderEnabled(provider.id, false);
    ApiManager api(settings);
    QCOMPARE(api.saveCustomProvider(profile(server, "/image"), {}, {}), QString());
    const auto id = settings.getEnabledProviderIds().first();
    QSignalSpy discovery(&api, &ApiManager::tagsDiscovered);
    api.discoverTags(server.baseUrl());
    QTRY_COMPARE(discovery.size(), 1);
    const auto result = discovery.takeFirst();
    auto config = settings.getCustomApi(id);
    config["tagsEndpoint"] = result.at(2);
    config["tagsListPath"] = result.at(3);
    config["tagNamePath"] = result.at(4);
    QCOMPARE(api.saveCustomProvider(config, {}, {}), QString());

    QSignalSpy tags(&api, &ApiManager::tagsReceived);
    QSignalSpy finished(&api, &ApiManager::tagsRequestFinished);
    QSignalSpy images(&api, &ApiManager::imageReceived);
    api.fetchTags(id);
    api.fetchTags(id);
    api.fetchFromEnabledApis(5, false);
    QTRY_VERIFY(server.requests.contains("/api/image"));
    QCOMPARE(server.requests.count("/api/image"), 1);
    api.cancelImageRequests();
    QVERIFY(!api.isLoading());
    QTRY_COMPARE(tags.size(), 1);
    QCOMPARE(finished.size(), 1);
    QCOMPARE(api.getCategories(id), (QStringList{"catgirl", "neko"}));
    QCOMPARE(server.requests.count("/api/tags"), 2);
    QTest::qWait(450);
    QCOMPARE(images.size(), 0);
    QCOMPARE(server.requests.count("/api/image"), 1);
}

void ApiManagerTest::invalidConfigAndEscaping()
{
    ApiProvider provider;
    provider.baseUrl = "https://example.test/api/";
    provider.imageEndpoint = "/image/{category}?tag={tag}";
    provider.auth = AuthType::ApiKeyQuery;
    auto request = QNetworkRequest(provider.imageUrl("a/b+?", false));
    provider.authorize(request, "a+&b", {});
    QCOMPARE(request.url().toEncoded(), "https://example.test/api/image/a%2Fb%2B%3F?tag=a%2Fb%2B%3F&api_key=a%2B%26b");
    QVERIFY(ApiProvider::endpointUrl(provider.baseUrl, "//example.org/img").isEmpty());
    QVERIFY(ApiProvider::endpointUrl("https://user@example.test", "/api").isEmpty());
    QVERIFY(ApiProvider::jsonValue(QJsonValue("x"), "[-1]").isNull());
}

void ApiManagerTest::discoveryTimeoutAdvancesToNextEndpoint()
{
    HttpServer server([](const auto &path) {
        if (path == "/api/tags")
            return HttpServer::Response{"[]", "200 OK", {}, 5000};
        return HttpServer::Response{R"(["pat","neko"])"};
    });
    QVERIFY(server.listen(QHostAddress::LocalHost));
    SettingsManager settings;
    ApiManager api(settings);
    QSignalSpy discovered(&api, &ApiManager::tagsDiscovered);
    api.discoverTags(server.baseUrl());
    QVERIFY(!api.isLoading());
    QTRY_COMPARE_WITH_TIMEOUT(discovered.size(), 1, 4500);
    QCOMPARE(server.requests, (QList<QByteArray>{"/api/tags", "/api/endpoints"}));
    QCOMPARE(discovered.first().at(2).toString(), "/endpoints");
}

void ApiManagerTest::builtInBatchFormats()
{
    const auto providers = ApiProvider::builtIns();
    const auto verify = [&](const QString &id, const QString &parameter, const QByteArray &json, qsizetype count, int maxBatch = 5) {
        const auto it = std::find_if(providers.cbegin(), providers.cend(),
                                     [&](const ApiProvider &provider) { return provider.id == id; });
        QVERIFY(it != providers.cend());
        QCOMPARE(it->maxImagesPerRequest, maxBatch);
        QCOMPARE(QUrlQuery(it->imageUrl("neko", false, maxBatch)).queryItemValue(parameter), QString::number(maxBatch));
        const auto doc = QJsonDocument::fromJson(json);
        const auto items = it->imageItems(doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object()));
        QCOMPARE(items.size(), count);
        QCOMPARE(ApiProvider::jsonValue(items.first(), it->imageUrlPath).toString(), "https://example.test/a.png");
    };
    verify("nekos.api", "limit", R"([{"url":"https://example.test/a.png"},{"url":"https://example.test/b.png"}])", 2);
    verify("nekos.best", "amount", R"({"results":[{"url":"https://example.test/a.png"},{"url":"https://example.test/b.png"}]})", 2);
    verify("nekosia", "count", R"({"images":[{"image":{"original":{"url":"https://example.test/a.png"}}}]})", 1, 3);
    verify("nekosia", "count", R"({"image":{"original":{"url":"https://example.test/a.png"}}})", 1, 3);
    for (const auto &provider : providers) {
        if (provider.id == "nekosia") {
            const auto combined = provider.imageUrl("random", false, 3, {"white-hair", "uniform"});
            QCOMPARE(QUrlQuery(combined).queryItemValue("additionalTags"), "white-hair,uniform");
            QCOMPARE(QUrlQuery(combined).queryItemValue("rating"), "safe");
            const auto url = provider.imageUrl("blue-nightgown", false, 3);
            QCOMPARE(url.path(), "/api/v1/images/random");
            QCOMPARE(QUrlQuery(url).queryItemValue("additionalTags"), "blue-nightgown");
            QCOMPARE(QUrlQuery(url).queryItemValue("rating"), "safe");
            const auto item = QJsonDocument::fromJson(R"({"image":{"original":{"url":"https://example.test/large.png"},"compressed":{"url":"https://example.test/small.jpg"}}})").object();
            QCOMPARE(provider.jsonValue(item, provider.previewUrlPath).toString(), "https://example.test/small.jpg");
            QVERIFY(provider.imageIsNsfw(QJsonObject{{"rating", "suggestive"}}, false));
        } else if (provider.id == "nekos.api") {
            const auto combined = provider.imageUrl({}, false, 3, {"white_hair", "uniform"});
            QCOMPARE(QUrlQuery(combined).queryItemValue("tags"), "white_hair,uniform");
            QVERIFY(!provider.imageIsNsfw(QJsonObject{{"rating", "safe"}}, true));
            QVERIFY(provider.imageIsNsfw(QJsonObject{{"rating", "explicit"}}, true));
        }
    }
}

void ApiManagerTest::selectedTagsDriveCategoryRequests()
{
    HttpServer server([](const auto &) { return HttpServer::Response{Image}; });
    QVERIFY(server.listen(QHostAddress::LocalHost));
    SettingsManager settings;
    for (const auto &provider : ApiProvider::builtIns())
        settings.setProviderEnabled(provider.id, false);
    ApiManager api(settings);
    auto config = profile(server, "/images/{category}");
    config.insert("categories", QStringList{"neko", "fox", "maid"});
    QCOMPARE(api.saveCustomProvider(config, {}, {}), QString());
    const auto id = settings.getEnabledProviderIds().first();

    api.fetchFromEnabledApis(2, false, id, {"fox", "maid"});
    QTRY_COMPARE(server.requests.size(), 2);
    QTRY_VERIFY(!api.isLoading());
    QVERIFY(server.requests.contains("/api/images/fox"));
    QVERIFY(server.requests.contains("/api/images/maid"));

    api.fetchFromEnabledApis(2, false, id, {"fox", "maid"}, true);
    QVERIFY(!api.isLoading());
    QCOMPARE(server.requests.size(), 2);
}

void ApiManagerTest::slowImageOriginDoesNotHoldOtherSources_data()
{
    QTest::addColumn<bool>("rateLimited");
    QTest::newRow("timeout") << false;
    QTest::newRow("retry-after") << true;
}

void ApiManagerTest::slowImageOriginDoesNotHoldOtherSources()
{
    QFETCH(bool, rateLimited);
    HttpServer slow([rateLimited](const auto &) {
        if (rateLimited)
            return HttpServer::Response{"{}", "429 Too Many Requests", "Retry-After: 30\r\n", 80};
        return HttpServer::Response{Image, "200 OK", {}, 12000};
    });
    HttpServer fast([](const auto &) { return HttpServer::Response{Image}; });
    QVERIFY(slow.listen(QHostAddress::LocalHost));
    QVERIFY(fast.listen(QHostAddress::LocalHost));
    SettingsManager settings;
    for (const auto &provider : ApiProvider::builtIns())
        settings.setProviderEnabled(provider.id, false);
    ApiManager api(settings);
    QCOMPARE(api.saveCustomProvider(profile(slow, "/slow"), {}, {}), QString());
    QCOMPARE(api.saveCustomProvider(profile(fast, "/fast"), {}, {}), QString());
    QSignalSpy images(&api, &ApiManager::imageReceived);

    api.fetchFromEnabledApis(5, false);
    QTRY_COMPARE_WITH_TIMEOUT(images.size(), 5, 2500);
    if (!rateLimited)
        QVERIFY(api.isLoading());
    QTRY_VERIFY_WITH_TIMEOUT(!api.isLoading(), rateLimited ? 2500 : 6500);
    QCOMPARE(slow.requests.size(), 2);

    api.fetchFromEnabledApis(1, false);
    QTRY_COMPARE_WITH_TIMEOUT(images.size(), 6, 2500);
    QVERIFY(!api.isLoading());
    QCOMPARE(slow.requests.size(), 2);

    api.fetchFromEnabledApis(1, false, imageAt(images).sourceApi);
    QTRY_COMPARE_WITH_TIMEOUT(images.size(), 7, 2500);
    QCOMPARE(fast.requests.size(), 7);
}

void ApiManagerTest::galleryReplenishesWithoutWaitingForSlowSource()
{
    HttpServer slow([](const auto &) { return HttpServer::Response{Image, "200 OK", {}, 3000}; });
    int fastResponses = 0;
    HttpServer fast([&fastResponses](const auto &) {
        return HttpServer::Response{
            QByteArray(R"([{"media":"/img/fast-)") + QByteArray::number(++fastResponses) + R"(.png"}])",
            "200 OK", {}, 20};
    });
    QVERIFY(slow.listen(QHostAddress::LocalHost));
    QVERIFY(fast.listen(QHostAddress::LocalHost));

    SettingsManager settings;
    for (const auto &provider : ApiProvider::builtIns())
        settings.setProviderEnabled(provider.id, false);
    ApiManager api(settings);
    QCOMPARE(api.saveCustomProvider(profile(slow, "/image"), {}, {}), QString());
    QCOMPARE(api.saveCustomProvider(profile(fast, "/image"), {}, {}), QString());
    QSignalSpy images(&api, &ApiManager::imageReceived);

    QVERIFY(api.replenishGallery(4, false, {}, {}, false));
    QVERIFY(!api.replenishGallery(4, false, {}, {}, false));
    QTRY_COMPARE_WITH_TIMEOUT(images.size(), 4, 1200);
    QVERIFY(api.isLoading());
    QVERIFY(api.replenishGallery(4, false, {}, {}, false));
    QVERIFY(!api.replenishGallery(4, false, {}, {}, false));
    QTRY_COMPARE_WITH_TIMEOUT(images.size(), 8, 1200);
    QCOMPARE(fast.requests.size(), 8);
    QCOMPARE(slow.requests.size(), 2);
    QVERIFY(api.isLoading());

    api.cancelImageRequests();
    QVERIFY(!api.isLoading());
}

void ApiManagerTest::galleryPrefetchIsSeparateFromVisibleLoading()
{
    HttpServer server([](const auto &) { return HttpServer::Response{Image, "200 OK", {}, 150}; });
    QVERIFY(server.listen(QHostAddress::LocalHost));

    SettingsManager settings;
    for (const auto &provider : ApiProvider::builtIns())
        settings.setProviderEnabled(provider.id, false);
    ApiManager api(settings);
    QVERIFY(api.saveCustomProvider(profile(server, "/images"), {}, {}).isEmpty());

    QSignalSpy visibleImages(&api, &ApiManager::imageReceived);
    QSignalSpy prefetched(&api, &ApiManager::prefetchedImageReceived);
    QSignalSpy loading(&api, &ApiManager::isLoadingChanged);
    QSignalSpy reset(&api, &ApiManager::galleryPrefetchReset);

    api.prefetchGallery(false, {}, {}, false);
    api.prefetchGallery(false, {}, {}, false);
    QTRY_COMPARE(prefetched.count(), 1);
    QCOMPARE(server.requests.size(), 1);
    QCOMPARE(visibleImages.count(), 0);
    QCOMPARE(loading.count(), 0);
    QVERIFY(!api.isLoading());

    api.prefetchGallery(false, {}, {}, false);
    QTRY_COMPARE(server.requests.size(), 2);
    api.cancelImageRequests();
    QCOMPARE(reset.count(), 1);
    api.fetchFromEnabledApis(1, false);
    QVERIFY(api.isLoading());
    QTRY_COMPARE(visibleImages.count(), 1);
    QTRY_VERIFY(!api.isLoading());
    QCOMPARE(prefetched.count(), 1);
}

void ApiManagerTest::imageBatchDeadlineIncludesQueueTime()
{
    HttpServer server([](const auto &) { return HttpServer::Response{Image, "200 OK", {}, 3200}; });
    QVERIFY(server.listen(QHostAddress::LocalHost));
    SettingsManager settings;
    for (const auto &provider : ApiProvider::builtIns())
        settings.setProviderEnabled(provider.id, false);
    settings.setMaxConcurrentRequests(1);
    ApiManager api(settings);
    QCOMPARE(api.saveCustomProvider(profile(server, "/image"), {}, {}), QString());
    QSignalSpy images(&api, &ApiManager::imageReceived);

    api.fetchFromEnabledApis(6, false);
    QVERIFY(api.isLoading());
    QTRY_VERIFY_WITH_TIMEOUT(!api.isLoading(), 13500);
    QCOMPARE(images.size(), 3);
    QCOMPARE(server.requests.size(), 4);
}

void ApiManagerTest::jsonPathsPreserveArrayAndObjectAccess()
{
    const QJsonValue root(QJsonDocument::fromJson(
        R"({"images":[[{"media":{"original":"visible"}}]],"0":"object key"})").object());
    QCOMPARE(ApiProvider::jsonValue(root, QStringLiteral("images[0][0].media.original")).toString(), "visible");
    QCOMPARE(ApiProvider::jsonValue(root, QStringLiteral("images.0.0.media.original")).toString(), "visible");
    QCOMPARE(ApiProvider::jsonValue(root, QStringLiteral("0")).toString(), "object key");
    QCOMPARE(ApiProvider::jsonValue(root["images"], QStringLiteral("[0][0].media.original")).toString(), "visible");
    for (const QString &path : {QStringLiteral("images[0]."), QStringLiteral("images[-1]"),
                               QStringLiteral("images[0]other"), QStringLiteral("images..0"),
                               QStringLiteral("images[999999999999999999999999]")}) {
        QVERIFY(ApiProvider::jsonValue(root, path).isNull());
    }
}

void ApiManagerTest::refreshCompletesAfterLastResultDelivery()
{
    HttpServer server([](const auto &) { return HttpServer::Response{Image}; });
    QVERIFY(server.listen(QHostAddress::LocalHost));
    SettingsManager settings;
    ApiManager api(settings);
    QCOMPARE(api.saveCustomProvider(profile(server, "/image"), {}, {}), QString());
    QString id;
    for (const auto &provider : settings.providers()) {
        if (!provider.isBuiltIn)
            id = provider.id;
    }
    QVERIFY(!id.isEmpty());

    int delivered = 0;
    connect(&api, &ApiManager::imageReceived, this, [&](const ImageInfo &) {
        QVERIFY(api.isLoading());
        QVERIFY(api.takeGalleryReplacement());
        QVERIFY(!api.takeGalleryReplacement());
        ++delivered;
    });
    connect(&api, &ApiManager::isLoadingChanged, this, [&] {
        if (!api.isLoading())
            QCOMPARE(delivered, 1);
    });
    api.refreshGallery(1, false, id, {}, false);
    QTRY_COMPARE(delivered, 1);
    QVERIFY(!api.isLoading());
}

QTEST_GUILESS_MAIN(ApiManagerTest)
#include "ApiManagerTest.moc"
