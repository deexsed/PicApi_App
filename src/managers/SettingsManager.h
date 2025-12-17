#ifndef SETTINGSMANAGER_H
#define SETTINGSMANAGER_H

#include <QObject>
#include <QSettings>
#include <QVariantList>
#include <memory>

class SettingsManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool nsfwEnabled READ nsfwEnabled WRITE setNsfwEnabled NOTIFY nsfwEnabledChanged)
    Q_PROPERTY(bool autoRefresh READ autoRefresh WRITE setAutoRefresh NOTIFY autoRefreshChanged)
    Q_PROPERTY(int refreshInterval READ refreshInterval WRITE setRefreshInterval NOTIFY refreshIntervalChanged)
    Q_PROPERTY(QString imageSize READ imageSize WRITE setImageSize NOTIFY imageSizeChanged)
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(bool autoplayGif READ autoplayGif WRITE setAutoplayGif NOTIFY autoplayGifChanged)
    Q_PROPERTY(bool slideshowEnabled READ slideshowEnabled WRITE setSlideshowEnabled NOTIFY slideshowEnabledChanged)
    Q_PROPERTY(int slideshowInterval READ slideshowInterval WRITE setSlideshowInterval NOTIFY slideshowIntervalChanged)
    Q_PROPERTY(QVariantList customApis READ customApis NOTIFY customApisChanged)
    
public:
    explicit SettingsManager(QObject *parent = nullptr);
    ~SettingsManager() override = default;
    
    // Properties
    bool nsfwEnabled() const;
    void setNsfwEnabled(bool enabled);
    
    bool autoRefresh() const;
    void setAutoRefresh(bool enabled);
    
    int refreshInterval() const;
    void setRefreshInterval(int seconds);
    
    QString imageSize() const;
    void setImageSize(const QString &size);
    
    QString theme() const;
    void setTheme(const QString &theme);
    
    QString language() const;
    void setLanguage(const QString &language);
    Q_INVOKABLE QStringList getAvailableLanguages() const;
    
    bool autoplayGif() const;
    void setAutoplayGif(bool enabled);
    
    bool slideshowEnabled() const;
    void setSlideshowEnabled(bool enabled);
    
    int slideshowInterval() const;
    void setSlideshowInterval(int seconds);
    
    QVariantList customApis() const;
    
    // API management
    Q_INVOKABLE void addApi(const QString &name, const QString &url);
    Q_INVOKABLE void updateApi(const QString &id, const QString &name, const QString &url);
    Q_INVOKABLE void removeApi(const QString &id);
    Q_INVOKABLE void setApiEnabled(const QString &id, bool enabled);
    Q_INVOKABLE QVariantMap getApi(const QString &id) const;
    Q_INVOKABLE QStringList getEnabledApiIds() const;
    
    // Predefined APIs
    Q_INVOKABLE void enablePredefinedApi(const QString &apiId, bool enabled);
    Q_INVOKABLE bool isPredefinedApiEnabled(const QString &apiId) const;
    Q_INVOKABLE QVariantList getPredefinedApis() const;
    
    // Tags
    Q_INVOKABLE QStringList getEnabledTags(const QString &apiId) const;
    Q_INVOKABLE void setEnabledTags(const QString &apiId, const QStringList &tags);
    Q_INVOKABLE QStringList getBlockedTags() const;
    Q_INVOKABLE void setBlockedTags(const QStringList &tags);
    
signals:
    void nsfwEnabledChanged();
    void autoRefreshChanged();
    void refreshIntervalChanged();
    void imageSizeChanged();
    void themeChanged();
    void languageChanged(const QString &language);
    void autoplayGifChanged();
    void slideshowEnabledChanged();
    void slideshowIntervalChanged();
    void customApisChanged();
    void apiAdded(const QString &id);
    void apiUpdated(const QString &id);
    void apiRemoved(const QString &id);
    
private:
    void initializePredefinedApis();
    QString generateApiId() const;
    
    std::unique_ptr<QSettings> m_settings;
};

#endif // SETTINGSMANAGER_H

