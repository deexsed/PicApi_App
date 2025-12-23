#ifndef ISETTINGSMANAGER_H
#define ISETTINGSMANAGER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

/**
 * @brief Интерфейс для менеджера настроек
 * 
 * Определяет контракт для работы с настройками приложения.
 * Позволяет легко подменять реализацию для тестирования.
 */
class ISettingsManager : public QObject
{
    Q_OBJECT
    
public:
    explicit ISettingsManager(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~ISettingsManager() = default;
    
    // Общие настройки
    virtual bool nsfwEnabled() const = 0;
    virtual void setNsfwEnabled(bool enabled) = 0;
    virtual bool autoRefresh() const = 0;
    virtual void setAutoRefresh(bool enabled) = 0;
    virtual int refreshInterval() const = 0;
    virtual void setRefreshInterval(int seconds) = 0;
    
    // UI настройки
    virtual QString imageSize() const = 0;
    virtual void setImageSize(const QString &size) = 0;
    virtual QString theme() const = 0;
    virtual void setTheme(const QString &theme) = 0;
    virtual QString language() const = 0;
    virtual void setLanguage(const QString &language) = 0;
    virtual QStringList getAvailableLanguages() const = 0;
    virtual bool autoplayGif() const = 0;
    virtual void setAutoplayGif(bool enabled) = 0;
    virtual bool slideshowEnabled() const = 0;
    virtual void setSlideshowEnabled(bool enabled) = 0;
    virtual int slideshowInterval() const = 0;
    virtual void setSlideshowInterval(int seconds) = 0;
    
    // Автосканирование тегов
    virtual bool autoScanTags() const = 0;
    virtual void setAutoScanTags(bool enabled) = 0;
    virtual int autoScanTagsInterval() const = 0;
    virtual void setAutoScanTagsInterval(int hours) = 0;
    virtual qint64 lastTagsScanTime(const QString &apiId) const = 0;
    virtual void setLastTagsScanTime(const QString &apiId, qint64 timestamp) = 0;
    
    // Настройки провайдеров
    virtual bool isProviderEnabled(const QString &providerId) const = 0;
    virtual void setProviderEnabled(const QString &providerId, bool enabled) = 0;
    virtual QStringList getEnabledProviders() const = 0;
    
    // Кастомные API
    virtual QVariantList customApis() const = 0;
    virtual void addCustomApi(const QVariantMap &api) = 0;
    virtual void updateCustomApi(const QString &id, const QVariantMap &api) = 0;
    virtual void removeCustomApi(const QString &id) = 0;
    virtual QVariantMap getCustomApi(const QString &id) const = 0;
    
signals:
    void nsfwEnabledChanged();
    void autoRefreshChanged();
    void refreshIntervalChanged();
    void imageSizeChanged();
    void themeChanged();
    void languageChanged();
    void autoplayGifChanged();
    void slideshowEnabledChanged();
    void slideshowIntervalChanged();
    void autoScanTagsChanged();
    void autoScanTagsIntervalChanged();
    void customApisChanged();
    void providerEnabledChanged(const QString &providerId, bool enabled);
};

#endif // ISETTINGSMANAGER_H

