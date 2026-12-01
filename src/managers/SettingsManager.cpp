#include "SettingsManager.h"
#include "../core/JsonTranslator.h"
#include "../providers/ApiProvider.h"
#include "../core/Constants.h"
#include "../core/Logger.h"
#include <QUuid>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>

SettingsManager::SettingsManager(QObject *parent)
    : ISettingsManager(parent)
    , m_settings(std::make_unique<QSettings>())
{
    initializeProviderSettings();
    migrateSettings();
}

void SettingsManager::initializeProviderSettings()
{
    // Инициализация настроек для всех зарегистрированных провайдеров
    // Выполняется только один раз при первом запуске
    QString initKey = "providers/initialized_v4";
    
    if (!m_settings->contains(initKey)) {
        // Включаем все провайдеры по умолчанию
        for (const QString &id : ApiProviderRegistry::instance().getProviderIds()) {
            QString key = QString("providers/%1/enabled").arg(id);
            m_settings->setValue(key, true);
        }
        m_settings->setValue(initKey, true);
    }
}

// ========== Настройки провайдеров ==========

bool SettingsManager::isProviderEnabled(const QString &providerId) const
{
    QString key = QString("providers/%1/enabled").arg(providerId);
    return m_settings->value(key, true).toBool();
}

void SettingsManager::setProviderEnabled(const QString &providerId, bool enabled)
{
    QString key = QString("providers/%1/enabled").arg(providerId);
    if (m_settings->value(key, true).toBool() != enabled) {
        m_settings->setValue(key, enabled);
        emit providerSettingsChanged();
    }
}

QStringList SettingsManager::getEnabledProviders() const
{
    return getEnabledProviderIds();
}

QStringList SettingsManager::getEnabledProviderIds() const
{
    QStringList result;
    
    for (const QString &id : ApiProviderRegistry::instance().getProviderIds()) {
        if (isProviderEnabled(id)) {
            result.append(id);
        }
    }
    
    return result;
}

QVariantList SettingsManager::getAllProviders() const
{
    QVariantList result;
    
    for (const ApiProvider &provider : ApiProviderRegistry::instance().getAllProviders()) {
        QVariantMap info;
        info["id"] = provider.id;
        info["name"] = provider.name;
        info["baseUrl"] = provider.baseUrl;
        info["url"] = provider.baseUrl;  // Для совместимости с ApiModel
        info["supportsNsfw"] = provider.supportsNsfw;
        info["requiresAuth"] = provider.requiresAuth();
        info["enabled"] = isProviderEnabled(provider.id);
        info["categories"] = provider.categories;
        result.append(info);
    }
    
    return result;
}

// ========== Общие настройки ==========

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
    return m_settings->value("general/refreshInterval", Constants::DEFAULT_REFRESH_INTERVAL_SEC).toInt();
}

void SettingsManager::setRefreshInterval(int seconds)
{
    if (refreshInterval() != seconds) {
        m_settings->setValue("general/refreshInterval", seconds);
        emit refreshIntervalChanged();
    }
}

// ========== UI настройки ==========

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

bool SettingsManager::sidebarCollapsed() const
{
    return m_settings->value(QStringLiteral("ui/sidebarCollapsed"), false).toBool();
}

void SettingsManager::setSidebarCollapsed(bool collapsed)
{
    if (sidebarCollapsed() != collapsed) {
        m_settings->setValue(QStringLiteral("ui/sidebarCollapsed"), collapsed);
        emit sidebarCollapsedChanged();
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
    return QStringList{QStringLiteral("auto")} + JsonTranslator::availableLanguages().keys();
}

QString SettingsManager::getLanguageName(const QString &code) const
{
    return JsonTranslator::availableLanguages().value(code, code);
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
    return m_settings->value("ui/slideshowInterval", Constants::DEFAULT_SLIDESHOW_INTERVAL_SEC).toInt();
}

void SettingsManager::setSlideshowInterval(int seconds)
{
    if (slideshowInterval() != seconds) {
        m_settings->setValue("ui/slideshowInterval", seconds);
        emit slideshowIntervalChanged();
    }
}

// ========== Автосканирование тегов ==========

bool SettingsManager::autoScanTags() const
{
    return m_settings->value("tags/autoScan", false).toBool();
}

void SettingsManager::setAutoScanTags(bool enabled)
{
    if (autoScanTags() != enabled) {
        m_settings->setValue("tags/autoScan", enabled);
        emit autoScanTagsChanged();
    }
}

int SettingsManager::autoScanTagsInterval() const
{
    // По умолчанию DEFAULT_AUTO_SCAN_TAGS_INTERVAL_HOURS, минимум MIN_AUTO_SCAN_TAGS_INTERVAL_HOURS
    return m_settings->value("tags/autoScanInterval", Constants::DEFAULT_AUTO_SCAN_TAGS_INTERVAL_HOURS).toInt();
}

void SettingsManager::setAutoScanTagsInterval(int hours)
{
    // Минимум MIN_AUTO_SCAN_TAGS_INTERVAL_HOURS чтобы избежать блокировок
    int safeHours = qMax(Constants::MIN_AUTO_SCAN_TAGS_INTERVAL_HOURS, hours);
    if (autoScanTagsInterval() != safeHours) {
        m_settings->setValue("tags/autoScanInterval", safeHours);
        emit autoScanTagsIntervalChanged();
    }
}

qint64 SettingsManager::lastTagsScanTime(const QString &apiId) const
{
    QString key = QString("api/%1/lastTagsScan").arg(apiId);
    return m_settings->value(key, 0).toLongLong();
}

void SettingsManager::setLastTagsScanTime(const QString &apiId, qint64 timestamp)
{
    QString key = QString("api/%1/lastTagsScan").arg(apiId);
    m_settings->setValue(key, timestamp);
}

// ========== Кастомные API (для совместимости) ==========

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

void SettingsManager::addCustomApi(const QVariantMap &api)
{
    QVariantMap newApi = api;
    if (!newApi.contains("id") || newApi["id"].toString().isEmpty()) {
        newApi["id"] = generateApiId();
    }
    if (!newApi.contains("enabled")) {
        newApi["enabled"] = true;
    }
    if (!newApi.contains("isNsfw")) {
        newApi["isNsfw"] = false;
    }
    
    QVariantList apis = customApis();
    apis.append(newApi);
    saveCustomApis(apis);
    
    emit customApisChanged();
    emit apiAdded(newApi["id"].toString());
}

void SettingsManager::addApi(const QString &name, const QString &url)
{
    QVariantMap api;
    api["name"] = name;
    api["url"] = url;
    addCustomApi(api);
}

void SettingsManager::updateCustomApi(const QString &id, const QVariantMap &api)
{
    QVariantList apis = customApis();
    
    for (int i = 0; i < apis.size(); ++i) {
        QVariantMap existingApi = apis[i].toMap();
        if (existingApi["id"].toString() == id) {
            // Обновляем существующие поля
            QVariantMap updatedApi = existingApi;
            for (auto it = api.begin(); it != api.end(); ++it) {
                if (it.key() != "id") {  // Не обновляем ID
                    updatedApi[it.key()] = it.value();
                }
            }
            apis[i] = updatedApi;
            break;
        }
    }
    
    saveCustomApis(apis);
    
    emit customApisChanged();
    emit apiUpdated(id);
}

void SettingsManager::updateApi(const QString &id, const QString &name, const QString &url)
{
    QVariantMap api;
    api["name"] = name;
    api["url"] = url;
    updateCustomApi(id, api);
}

void SettingsManager::removeCustomApi(const QString &id)
{
    QVariantList apis = customApis();
    
    for (int i = 0; i < apis.size(); ++i) {
        QVariantMap api = apis[i].toMap();
        if (api["id"].toString() == id) {
            apis.removeAt(i);
            break;
        }
    }
    
    saveCustomApis(apis);
    
    emit customApisChanged();
    emit apiRemoved(id);
}

void SettingsManager::removeApi(const QString &id)
{
    removeCustomApi(id);
}

void SettingsManager::setApiEnabled(const QString &id, bool enabled)
{
    // Проверяем, встроенный ли это провайдер
    if (ApiProviderRegistry::instance().getProvider(id)) {
        setProviderEnabled(id, enabled);
        return;
    }
    
    // Иначе это кастомный API
    QVariantList apis = customApis();
    
    for (int i = 0; i < apis.size(); ++i) {
        QVariantMap api = apis[i].toMap();
        if (api["id"].toString() == id) {
            api["enabled"] = enabled;
            apis[i] = api;
            break;
        }
    }
    
    saveCustomApis(apis);
    emit customApisChanged();
}

QVariantMap SettingsManager::getCustomApi(const QString &id) const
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

QVariantMap SettingsManager::getApi(const QString &id) const
{
    const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(id);
    if (provider) {
        QVariantMap info;
        info["id"] = provider->id;
        info["name"] = provider->name;
        info["url"] = provider->baseUrl;
        info["enabled"] = isProviderEnabled(provider->id);
        info["isPredefined"] = true;
        return info;
    }
    
    // Проверяем кастомные API
    return getCustomApi(id);
}

QStringList SettingsManager::getEnabledApiIds() const
{
    QStringList result = getEnabledProviderIds();
    
    // Добавляем включенные кастомные API
    QVariantList apis = customApis();
    for (const QVariant &api : apis) {
        QVariantMap a = api.toMap();
        if (a["enabled"].toBool()) {
            result.append(a["id"].toString());
        }
    }
    
    return result;
}

// Для совместимости со старым кодом
void SettingsManager::enablePredefinedApi(const QString &apiId, bool enabled)
{
    setProviderEnabled(apiId, enabled);
}

bool SettingsManager::isPredefinedApiEnabled(const QString &apiId) const
{
    return isProviderEnabled(apiId);
}

QVariantList SettingsManager::getPredefinedApis() const
{
    return getAllProviders();
}

// ========== Теги ==========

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
    QStringList defaults = {"husbando", "kitsune"};
    return m_settings->value("tags/blocked", defaults).toStringList();
}

void SettingsManager::setBlockedTags(const QStringList &tags)
{
    m_settings->setValue("tags/blocked", tags);
}

QStringList SettingsManager::getEnabledCategories(const QString &apiId) const
{
    QString key = QString("api/%1/enabledCategories").arg(apiId);
    return m_settings->value(key).toStringList();
}

void SettingsManager::setEnabledCategories(const QString &apiId, const QStringList &categories)
{
    QString key = QString("api/%1/enabledCategories").arg(apiId);
    m_settings->setValue(key, categories);
    emit categoriesChanged(apiId);
}

bool SettingsManager::isCategoryEnabled(const QString &apiId, const QString &category) const
{
    QStringList enabled = getEnabledCategories(apiId);
    if (enabled.isEmpty()) {
        return true;
    }
    if (enabled.contains("__none__")) {
        return false;
    }
    return enabled.contains(category);
}

void SettingsManager::setCategoryEnabled(const QString &apiId, const QString &category, bool enabled)
{
    // Получаем провайдер для списка всех категорий
    const ApiProvider *provider = ApiProviderRegistry::instance().getProvider(apiId);
    QStringList allCategories = provider ? provider->categories : QStringList();
    
    QStringList enabledCategories = getEnabledCategories(apiId);
    
    // Удаляем специальный маркер если есть
    enabledCategories.removeAll("__none__");
    
    if (enabledCategories.isEmpty() && !enabled) {
        enabledCategories = allCategories;
        enabledCategories.removeAll(category);
    } else if (enabled) {
        if (!enabledCategories.contains(category)) {
            enabledCategories.append(category);
        }
        if (enabledCategories.size() >= allCategories.size()) {
            enabledCategories.clear();
        }
    } else {
        enabledCategories.removeAll(category);
        if (enabledCategories.isEmpty()) {
            enabledCategories.append("__none__");
        }
    }
    
    setEnabledCategories(apiId, enabledCategories);
}

bool SettingsManager::isApiNsfwEnabled(const QString &apiId) const
{
    QString key = QString("api/%1/nsfwEnabled").arg(apiId);
    return m_settings->value(key, false).toBool();
}

void SettingsManager::setApiNsfwEnabled(const QString &apiId, bool enabled)
{
    QString key = QString("api/%1/nsfwEnabled").arg(apiId);
    if (isApiNsfwEnabled(apiId) != enabled) {
        m_settings->setValue(key, enabled);
        emit apiNsfwChanged(apiId);
    }
}

QStringList SettingsManager::getCustomTags(const QString &apiId) const
{
    QString key = QString("api/%1/customTags").arg(apiId);
    return m_settings->value(key).toStringList();
}

void SettingsManager::setCustomTags(const QString &apiId, const QStringList &tags)
{
    QString key = QString("api/%1/customTags").arg(apiId);
    m_settings->setValue(key, tags);
    emit categoriesChanged(apiId);
}

bool SettingsManager::hasCustomTags(const QString &apiId) const
{
    QString key = QString("api/%1/customTags").arg(apiId);
    return m_settings->contains(key) && !m_settings->value(key).toStringList().isEmpty();
}

// ========== Вспомогательные методы ==========

void SettingsManager::saveCustomApis(const QVariantList &apis)
{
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
}

QString SettingsManager::generateApiId() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
}

// ========== Настраиваемые лимиты ==========

int SettingsManager::maxImagesInMemory() const
{
    return m_settings->value("limits/maxImagesInMemory", Constants::MAX_IMAGES_IN_MEMORY).toInt();
}

void SettingsManager::setMaxImagesInMemory(int count)
{
    int minValue = 50;
    int maxValue = 1000;
    int clampedValue = qBound(minValue, count, maxValue);
    
    if (maxImagesInMemory() != clampedValue) {
        m_settings->setValue("limits/maxImagesInMemory", clampedValue);
        emit maxImagesInMemoryChanged();
    }
}

qint64 SettingsManager::maxMemoryCacheSize() const
{
    return m_settings->value("limits/maxMemoryCacheSize", Constants::MAX_MEMORY_CACHE_SIZE).toLongLong();
}

void SettingsManager::setMaxMemoryCacheSize(qint64 size)
{
    qint64 minValue = 5 * 1024 * 1024;  // 5 МБ
    qint64 maxValue = 200 * 1024 * 1024; // 200 МБ
    qint64 clampedValue = qBound(minValue, size, maxValue);
    
    if (maxMemoryCacheSize() != clampedValue) {
        m_settings->setValue("limits/maxMemoryCacheSize", clampedValue);
        emit maxMemoryCacheSizeChanged();
    }
}

int SettingsManager::maxConcurrentDownloads() const
{
    return m_settings->value("limits/maxConcurrentDownloads", Constants::MAX_CONCURRENT_DOWNLOADS).toInt();
}

void SettingsManager::setMaxConcurrentDownloads(int count)
{
    int minValue = 1;
    int maxValue = 10;
    int clampedValue = qBound(minValue, count, maxValue);
    
    if (maxConcurrentDownloads() != clampedValue) {
        m_settings->setValue("limits/maxConcurrentDownloads", clampedValue);
        emit maxConcurrentDownloadsChanged();
    }
}

int SettingsManager::maxConcurrentRequests() const
{
    return m_settings->value("limits/maxConcurrentRequests", Constants::MAX_CONCURRENT_REQUESTS).toInt();
}

void SettingsManager::setMaxConcurrentRequests(int count)
{
    int minValue = 1;
    int maxValue = 20;
    int clampedValue = qBound(minValue, count, maxValue);
    
    if (maxConcurrentRequests() != clampedValue) {
        m_settings->setValue("limits/maxConcurrentRequests", clampedValue);
        emit maxConcurrentRequestsChanged();
    }
}

double SettingsManager::memoryLimitMB() const
{
    return m_settings->value("limits/memoryLimitMB", Constants::DEFAULT_MEMORY_LIMIT_MB).toDouble();
}

void SettingsManager::setMemoryLimitMB(double limitMB)
{
    double minValue = Constants::MIN_MEMORY_LIMIT_MB;
    double maxValue = 2048.0;  // 2 ГБ максимум
    double clampedValue = qBound(minValue, limitMB, maxValue);
    
    if (qAbs(memoryLimitMB() - clampedValue) > 0.1) {
        m_settings->setValue("limits/memoryLimitMB", clampedValue);
        emit memoryLimitMBChanged();
    }
}

// ========== Миграция настроек ==========

void SettingsManager::migrateSettings()
{
    // Версия схемы настроек
    const QString SETTINGS_VERSION_KEY = "settings/version";
    const int CURRENT_VERSION = 1;
    
    int currentVersion = m_settings->value(SETTINGS_VERSION_KEY, 0).toInt();
    
    if (currentVersion >= CURRENT_VERSION) {
        return; // Миграция не требуется
    }
    
    LOG_INFO(Logger::CATEGORY_GENERAL, QString("Migrating settings from version %1 to %2").arg(currentVersion).arg(CURRENT_VERSION));
    
    // Миграция с версии 0 на версию 1
    if (currentVersion == 0) {
        // Инициализация лимитов значениями по умолчанию, если они не заданы
        if (!m_settings->contains("limits/maxImagesInMemory")) {
            m_settings->setValue("limits/maxImagesInMemory", Constants::MAX_IMAGES_IN_MEMORY);
        }
        if (!m_settings->contains("limits/maxMemoryCacheSize")) {
            m_settings->setValue("limits/maxMemoryCacheSize", Constants::MAX_MEMORY_CACHE_SIZE);
        }
        if (!m_settings->contains("limits/maxConcurrentDownloads")) {
            m_settings->setValue("limits/maxConcurrentDownloads", Constants::MAX_CONCURRENT_DOWNLOADS);
        }
        if (!m_settings->contains("limits/maxConcurrentRequests")) {
            m_settings->setValue("limits/maxConcurrentRequests", Constants::MAX_CONCURRENT_REQUESTS);
        }
        if (!m_settings->contains("limits/memoryLimitMB")) {
            m_settings->setValue("limits/memoryLimitMB", Constants::DEFAULT_MEMORY_LIMIT_MB);
        }
        
        currentVersion = 1;
    }
    
    // Здесь можно добавить будущие миграции
    // if (currentVersion == 1) { ... currentVersion = 2; }
    
    m_settings->setValue(SETTINGS_VERSION_KEY, CURRENT_VERSION);
    m_settings->sync();
    
    LOG_INFO(Logger::CATEGORY_GENERAL, "Settings migration completed");
}
