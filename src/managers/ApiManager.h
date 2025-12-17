#ifndef APIMANAGER_H
#define APIMANAGER_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QUrl>
#include <QTimer>
#include <memory>

struct ApiConfig {
    Q_GADGET
    Q_PROPERTY(QString id MEMBER id)
    Q_PROPERTY(QString name MEMBER name)
    Q_PROPERTY(QString baseUrl MEMBER baseUrl)
    Q_PROPERTY(QString imageJsonPath MEMBER imageJsonPath)
    Q_PROPERTY(bool isNsfw MEMBER isNsfw)
    Q_PROPERTY(bool enabled MEMBER enabled)
public:
    QString id;
    QString name;
    QString baseUrl;
    QString imageJsonPath;  // JSON path to extract image URL (e.g., "url", "images[0].url")
    bool isNsfw = false;
    bool enabled = true;
};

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
    QString tag;           // Primary tag (first one)
    QStringList tags;      // All tags
    bool isGif = false;
    bool isNsfw = false;
    bool isFavorite = false;
    int width = 0;
    int height = 0;
    qint64 timestamp = 0;  // When added to history
};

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
    
    bool isLoading() const { return m_isLoading; }
    QString currentApi() const { return m_currentApi; }
    QString currentTag() const { return m_currentTag; }
    QString errorMessage() const { return m_errorMessage; }
    
    void setCurrentApi(const QString &api);
    void setCurrentTag(const QString &tag);
    
    Q_INVOKABLE void fetchImage(const QString &apiId, const QString &tag = QString());
    Q_INVOKABLE void fetchImages(const QString &apiId, int count = 10, const QString &tag = QString());
    Q_INVOKABLE void fetchTags(const QString &apiId);
    Q_INVOKABLE void cancelAllRequests();
    
    // Predefined API methods
    Q_INVOKABLE void fetchFromWaifuPics(const QString &category, bool nsfw = false);
    Q_INVOKABLE void fetchFromWaifuIm(const QString &tag = "waifu");
    Q_INVOKABLE void fetchFromNekosBest(const QString &endpoint = "neko");
    Q_INVOKABLE void fetchFromAllApis(int countPerApi = 5);
    Q_INVOKABLE void fetchFromEnabledApis(const QStringList &enabledApis, int countPerApi = 5);
    
    // Custom API support
    Q_INVOKABLE void fetchFromCustomApi(const ApiConfig &config, const QString &tag = QString());
    
signals:
    void isLoadingChanged();
    void currentApiChanged();
    void currentTagChanged();
    void errorMessageChanged();
    void imageReceived(const ImageInfo &image);
    void tagsReceived(const QString &apiId, const QStringList &tags);
    void requestStarted();
    void requestFinished();
    void requestError(const QString &error);
    
private slots:
    void onNetworkReply(QNetworkReply *reply);
    
private:
    void setIsLoading(bool loading);
    void setErrorMessage(const QString &error);
    
    QString extractImageUrl(const QJsonDocument &doc, const QString &jsonPath);
    QStringList extractTags(const QJsonDocument &doc, const QString &apiId);
    ImageInfo parseImageResponse(const QJsonDocument &doc, const QString &apiId, const QString &tag);
    
    bool isValidImageUrl(const QString &url);
    QString generateImageId(const QString &url);
    
    std::unique_ptr<QNetworkAccessManager> m_networkManager;
    QMap<QNetworkReply*, QPair<QString, QString>> m_pendingRequests; // reply -> (apiId, tag)
    
    bool m_isLoading = false;
    QString m_currentApi;
    QString m_currentTag;
    QString m_errorMessage;
    int m_activeRequests = 0;
};

Q_DECLARE_METATYPE(ApiConfig)
Q_DECLARE_METATYPE(ImageInfo)

#endif // APIMANAGER_H

