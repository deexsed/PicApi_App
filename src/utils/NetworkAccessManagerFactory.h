#ifndef NETWORKACCESSMANAGERFACTORY_H
#define NETWORKACCESSMANAGERFACTORY_H

#include <QQmlNetworkAccessManagerFactory>
#include <QNetworkAccessManager>
#include <QNetworkRequest>

class CustomNetworkAccessManager : public QNetworkAccessManager
{
    Q_OBJECT
public:
    explicit CustomNetworkAccessManager(QObject *parent = nullptr)
        : QNetworkAccessManager(parent) {}

protected:
    QNetworkReply* createRequest(Operation op, const QNetworkRequest &request, QIODevice *outgoingData = nullptr) override
    {
        QNetworkRequest modifiedRequest(request);
        
        // Add User-Agent header if not present
        if (!modifiedRequest.hasRawHeader("User-Agent")) {
            modifiedRequest.setRawHeader("User-Agent", "PicAPI/1.0 (Qt; Desktop Application)");
        }
        
        // Add Accept header for images
        if (!modifiedRequest.hasRawHeader("Accept")) {
            QString url = request.url().toString().toLower();
            if (url.contains(".jpg") || url.contains(".jpeg") || 
                url.contains(".png") || url.contains(".gif") || 
                url.contains(".webp") || url.contains("/images/")) {
                modifiedRequest.setRawHeader("Accept", "image/webp,image/apng,image/*,*/*;q=0.8");
            }
        }
        
        return QNetworkAccessManager::createRequest(op, modifiedRequest, outgoingData);
    }
};

class NetworkAccessManagerFactory : public QQmlNetworkAccessManagerFactory
{
public:
    QNetworkAccessManager* create(QObject *parent) override
    {
        return new CustomNetworkAccessManager(parent);
    }
};

#endif // NETWORKACCESSMANAGERFACTORY_H

