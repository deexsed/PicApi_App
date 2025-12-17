#include "SettingsManager.h"
#include <QUuid>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>

SettingsManager::SettingsManager(QObject *parent)
    : QObject(parent)
    , m_settings(std::make_unique<QSettings>())
{
    initializePredefinedApis();
}

void SettingsManager::initializePredefinedApis()
{
    // Initialize predefined APIs if not already set
    if (!m_settings->contains("predefinedApis/initialized")) {
        m_settings->setValue("predefinedApis/waifu.pics/enabled", true);
        m_settings->setValue("predefinedApis/waifu.im/enabled", true);
        m_settings->setValue("predefinedApis/nekos.best/enabled", true);
        m_settings->setValue("predefinedApis/initialized", true);
    }
}

bool SettingsManager::nsfwEnabled() const
{
    return m_settings->value("general/nsfwEnabled", false).toBool();
}

void SettingsManager::setNsfwEnabled(bool enabled)
{
    if (nsfwEnabled() != enabled) {
        m_settings->setValue("general/nsfwEnabled", enabled);
        emit nsfwEnabledChanged();
    }
}

bool SettingsManager::autoRefresh() const
{
    return m_settings->value("general/autoRefresh", false).toBool();
}

void SettingsManager::setAutoRefresh(bool enabled)
{
    if (autoRefresh() != enabled) {
        m_settings->setValue("general/autoRefresh", enabled);
        emit autoRefreshChanged();
    }
}

int SettingsManager::refreshInterval() const
{
    return m_settings->value("general/refreshInterval", 60).toInt();
}

void SettingsManager::setRefreshInterval(int seconds)
{
    if (refreshInterval() != seconds) {
        m_settings->setValue("general/refreshInterval", seconds);
        emit refreshIntervalChanged();
    }
}

QString SettingsManager::imageSize() const
{
    return m_settings->value("ui/imageSize", "normal").toString();
}

void SettingsManager::setImageSize(const QString &size)
{
    if (imageSize() != size) {
        m_settings->setValue("ui/imageSize", size);
        emit imageSizeChanged();
    }
}

QString SettingsManager::theme() const
{
    return m_settings->value("ui/theme", "dark").toString();
}

void SettingsManager::setTheme(const QString &theme)
{
    if (this->theme() != theme) {
        m_settings->setValue("ui/theme", theme);
        emit themeChanged();
    }
}

QString SettingsManager::language() const
{
    return m_settings->value("ui/language", "auto").toString();
}

void SettingsManager::setLanguage(const QString &language)
{
    if (this->language() != language) {
        m_settings->setValue("ui/language", language);
        emit languageChanged(language);
    }
}

QStringList SettingsManager::getAvailableLanguages() const
{
    return {"auto", "ru", "en"};
}

bool SettingsManager::autoplayGif() const
{
    return m_settings->value("ui/autoplayGif", true).toBool();
}

void SettingsManager::setAutoplayGif(bool enabled)
{
    if (autoplayGif() != enabled) {
        m_settings->setValue("ui/autoplayGif", enabled);
        emit autoplayGifChanged();
    }
}

bool SettingsManager::slideshowEnabled() const
{
    return m_settings->value("ui/slideshowEnabled", false).toBool();
}

void SettingsManager::setSlideshowEnabled(bool enabled)
{
    if (slideshowEnabled() != enabled) {
        m_settings->setValue("ui/slideshowEnabled", enabled);
        emit slideshowEnabledChanged();
    }
}

int SettingsManager::slideshowInterval() const
{
    return m_settings->value("ui/slideshowInterval", 5).toInt();
}

void SettingsManager::setSlideshowInterval(int seconds)
{
    if (slideshowInterval() != seconds) {
        m_settings->setValue("ui/slideshowInterval", seconds);
        emit slideshowIntervalChanged();
    }
}

QVariantList SettingsManager::customApis() const
{
    QVariantList result;
    
    int size = m_settings->beginReadArray("customApis");
    for (int i = 0; i < size; ++i) {
        m_settings->setArrayIndex(i);
        QVariantMap api;
        api["id"] = m_settings->value("id").toString();
        api["name"] = m_settings->value("name").toString();
        api["url"] = m_settings->value("url").toString();
        api["enabled"] = m_settings->value("enabled", true).toBool();
        api["isNsfw"] = m_settings->value("isNsfw", false).toBool();
        result.append(api);
    }
    m_settings->endArray();
    
    return result;
}

void SettingsManager::addApi(const QString &name, const QString &url)
{
    QString id = generateApiId();
    
    QVariantList apis = customApis();
    QVariantMap api;
    api["id"] = id;
    api["name"] = name;
    api["url"] = url;
    api["enabled"] = true;
    api["isNsfw"] = false;
    apis.append(api);
    
    // Save back to settings
    m_settings->beginWriteArray("customApis", apis.size());
    for (int i = 0; i < apis.size(); ++i) {
        m_settings->setArrayIndex(i);
        QVariantMap a = apis[i].toMap();
        m_settings->setValue("id", a["id"]);
        m_settings->setValue("name", a["name"]);
        m_settings->setValue("url", a["url"]);
        m_settings->setValue("enabled", a["enabled"]);
        m_settings->setValue("isNsfw", a["isNsfw"]);
    }
    m_settings->endArray();
    
    emit customApisChanged();
    emit apiAdded(id);
}

void SettingsManager::updateApi(const QString &id, const QString &name, const QString &url)
{
    QVariantList apis = customApis();
    
    for (int i = 0; i < apis.size(); ++i) {
        QVariantMap api = apis[i].toMap();
        if (api["id"].toString() == id) {
            api["name"] = name;
            api["url"] = url;
            apis[i] = api;
            break;
        }
    }
    
    // Save back to settings
    m_settings->beginWriteArray("customApis", apis.size());
    for (int i = 0; i < apis.size(); ++i) {
        m_settings->setArrayIndex(i);
        QVariantMap a = apis[i].toMap();
        m_settings->setValue("id", a["id"]);
        m_settings->setValue("name", a["name"]);
        m_settings->setValue("url", a["url"]);
        m_settings->setValue("enabled", a["enabled"]);
        m_settings->setValue("isNsfw", a["isNsfw"]);
    }
    m_settings->endArray();
    
    emit customApisChanged();
    emit apiUpdated(id);
}

void SettingsManager::removeApi(const QString &id)
{
    QVariantList apis = customApis();
    
    for (int i = 0; i < apis.size(); ++i) {
        QVariantMap api = apis[i].toMap();
        if (api["id"].toString() == id) {
            apis.removeAt(i);
            break;
        }
    }
    
    // Save back to settings
    m_settings->beginWriteArray("customApis", apis.size());
    for (int i = 0; i < apis.size(); ++i) {
        m_settings->setArrayIndex(i);
        QVariantMap a = apis[i].toMap();
        m_settings->setValue("id", a["id"]);
        m_settings->setValue("name", a["name"]);
        m_settings->setValue("url", a["url"]);
        m_settings->setValue("enabled", a["enabled"]);
        m_settings->setValue("isNsfw", a["isNsfw"]);
    }
    m_settings->endArray();
    
    emit customApisChanged();
    emit apiRemoved(id);
}

void SettingsManager::setApiEnabled(const QString &id, bool enabled)
{
    QVariantList apis = customApis();
    
    for (int i = 0; i < apis.size(); ++i) {
        QVariantMap api = apis[i].toMap();
        if (api["id"].toString() == id) {
            api["enabled"] = enabled;
            apis[i] = api;
            break;
        }
    }
    
    // Save back to settings
    m_settings->beginWriteArray("customApis", apis.size());
    for (int i = 0; i < apis.size(); ++i) {
        m_settings->setArrayIndex(i);
        QVariantMap a = apis[i].toMap();
        m_settings->setValue("id", a["id"]);
        m_settings->setValue("name", a["name"]);
        m_settings->setValue("url", a["url"]);
        m_settings->setValue("enabled", a["enabled"]);
        m_settings->setValue("isNsfw", a["isNsfw"]);
    }
    m_settings->endArray();
    
    emit customApisChanged();
}

QVariantMap SettingsManager::getApi(const QString &id) const
{
    QVariantList apis = customApis();
    
    for (const QVariant &api : apis) {
        QVariantMap a = api.toMap();
        if (a["id"].toString() == id) {
            return a;
        }
    }
    
    return QVariantMap();
}

QStringList SettingsManager::getEnabledApiIds() const
{
    QStringList result;
    
    // Add enabled predefined APIs
    if (isPredefinedApiEnabled("waifu.pics")) result.append("waifu.pics");
    if (isPredefinedApiEnabled("waifu.im")) result.append("waifu.im");
    if (isPredefinedApiEnabled("nekos.best")) result.append("nekos.best");
    
    // Add enabled custom APIs
    QVariantList apis = customApis();
    for (const QVariant &api : apis) {
        QVariantMap a = api.toMap();
        if (a["enabled"].toBool()) {
            result.append(a["id"].toString());
        }
    }
    
    return result;
}

void SettingsManager::enablePredefinedApi(const QString &apiId, bool enabled)
{
    QString key = QString("predefinedApis/%1/enabled").arg(apiId);
    if (m_settings->value(key, true).toBool() != enabled) {
        m_settings->setValue(key, enabled);
        emit customApisChanged();
    }
}

bool SettingsManager::isPredefinedApiEnabled(const QString &apiId) const
{
    QString key = QString("predefinedApis/%1/enabled").arg(apiId);
    return m_settings->value(key, true).toBool();
}

QVariantList SettingsManager::getPredefinedApis() const
{
    QVariantList result;
    
    QVariantMap waifuPics;
    waifuPics["id"] = "waifu.pics";
    waifuPics["name"] = "Waifu.pics";
    waifuPics["url"] = "https://api.waifu.pics";
    waifuPics["enabled"] = isPredefinedApiEnabled("waifu.pics");
    waifuPics["isPredefined"] = true;
    result.append(waifuPics);
    
    QVariantMap waifuIm;
    waifuIm["id"] = "waifu.im";
    waifuIm["name"] = "Waifu.im";
    waifuIm["url"] = "https://api.waifu.im";
    waifuIm["enabled"] = isPredefinedApiEnabled("waifu.im");
    waifuIm["isPredefined"] = true;
    result.append(waifuIm);
    
    QVariantMap nekosBest;
    nekosBest["id"] = "nekos.best";
    nekosBest["name"] = "Nekos.best";
    nekosBest["url"] = "https://nekos.best";
    nekosBest["enabled"] = isPredefinedApiEnabled("nekos.best");
    nekosBest["isPredefined"] = true;
    result.append(nekosBest);
    
    return result;
}

QStringList SettingsManager::getEnabledTags(const QString &apiId) const
{
    QString key = QString("tags/%1/enabled").arg(apiId);
    return m_settings->value(key).toStringList();
}

void SettingsManager::setEnabledTags(const QString &apiId, const QStringList &tags)
{
    QString key = QString("tags/%1/enabled").arg(apiId);
    m_settings->setValue(key, tags);
}

QStringList SettingsManager::getBlockedTags() const
{
    // Default blocked tags
    QStringList defaults = {"husbando", "kitsune"};
    return m_settings->value("tags/blocked", defaults).toStringList();
}

void SettingsManager::setBlockedTags(const QStringList &tags)
{
    m_settings->setValue("tags/blocked", tags);
}

QString SettingsManager::generateApiId() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
}

