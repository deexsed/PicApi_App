#include "SettingsManager.h"
#include "../core/JsonTranslator.h"
#include "../providers/ApiProvider.h"
#include "../core/Constants.h"
#include "../core/Logger.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>

SettingsManager::SettingsManager(QObject *parent)
    : ISettingsManager(parent)
    , m_settings(std::make_unique<QSettings>())
{
    migrateSettings();
}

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
        emit providerEnabledChanged(providerId, enabled);
        emit providerSettingsChanged();
    }
}

QStringList SettingsManager::getEnabledProviders() const
{
    return getEnabledProviderIds();
}

QStringList SettingsManager::getEnabledProviderIds() const
{
    QStringList ids;
    for (const auto &provider : providers()) {
        if (provider.enabled)
            ids.append(provider.id);
    }
    return ids;
}

QList<ApiProvider> SettingsManager::providers() const
{
    auto result = ApiProvider::builtIns();
    for (auto &provider : result)
        provider.enabled = isProviderEnabled(provider.id);
    for (const auto &config : customApis()) {
        if (auto provider = ApiProvider::fromSettings(config.toMap()))
            result.append(std::move(*provider));
    }
    return result;
}

std::optional<ApiProvider> SettingsManager::provider(const QString &id) const
{
    for (auto provider : ApiProvider::builtIns()) {
        if (provider.id == id) {
            provider.enabled = isProviderEnabled(id);
            return provider;
        }
    }
    return ApiProvider::fromSettings(getCustomApi(id));
}

QVariantList SettingsManager::getAllProviders() const
{
    QVariantList result;
    for (const auto &provider : providers())
        result.append(provider.info());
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
    const QString value = m_settings->value("ui/imageSize").toString();
    return value == "small" || value == "large" ? value : QStringLiteral("normal");
}

void SettingsManager::setImageSize(const QString &size)
{
    const QString canonical = size == "small" || size == "large" ? size : QStringLiteral("normal");
    const bool changed = imageSize() != canonical;
    if (m_settings->value("ui/imageSize").toString() != canonical)
        m_settings->setValue("ui/imageSize", canonical);
    if (changed)
        emit imageSizeChanged();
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

bool SettingsManager::reducedMotion() const
{
    return m_settings->value(QStringLiteral("ui/reducedMotion"), false).toBool();
}

void SettingsManager::setReducedMotion(bool reduced)
{
    if (reducedMotion() == reduced)
        return;

    m_settings->setValue(QStringLiteral("ui/reducedMotion"), reduced);
    emit reducedMotionChanged();
}

void SettingsManager::setSystemReducedMotion(bool reduced)
{
    if (m_systemReducedMotion == reduced)
        return;

    m_systemReducedMotion = reduced;
    emit systemReducedMotionChanged();
}

bool SettingsManager::animateHomeArtwork() const
{
    return m_settings->value(QStringLiteral("ui/animateHomeArtwork"), false).toBool();
}

void SettingsManager::setAnimateHomeArtwork(bool animate)
{
    if (animateHomeArtwork() == animate)
        return;

    m_settings->setValue(QStringLiteral("ui/animateHomeArtwork"), animate);
    emit animateHomeArtworkChanged();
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

QVariantList SettingsManager::customApis() const
{
    QVariantList result;
    const int size = m_settings->beginReadArray("customApis");
    for (int i = 0; i < size; ++i) {
        m_settings->setArrayIndex(i);
        QVariantMap api;
        for (const auto &key : m_settings->childKeys())
            api.insert(key, m_settings->value(key));
        result.append(api);
    }
    m_settings->endArray();
    return result;
}

void SettingsManager::addCustomApi(const QVariantMap &api)
{
    auto apis = customApis();
    apis.append(api);
    saveCustomApis(apis);
    emit customApisChanged();
}

void SettingsManager::updateCustomApi(const QString &id, const QVariantMap &api)
{
    auto apis = customApis();
    for (auto &entry : apis) {
        const auto old = entry.toMap();
        if (old.value("id").toString() != id)
            continue;
        auto updated = api;
        updated.insert("id", id);
        entry = updated;
        saveCustomApis(apis);
        emit customApisChanged();
        emit apiUpdated(id);
        return;
    }
}

void SettingsManager::removeCustomApi(const QString &id)
{
    auto apis = customApis();
    for (qsizetype i = 0; i < apis.size(); ++i) {
        if (apis.at(i).toMap().value("id").toString() != id)
            continue;
        const auto provider = ApiProvider::fromSettings(apis.at(i).toMap());
        apis.removeAt(i);
        saveCustomApis(apis);
        m_settings->remove("api/" + id);
        emit customApisChanged();
        emit apiRemoved(id, provider && provider->requiresAuth());
        return;
    }
}

void SettingsManager::setApiEnabled(const QString &id, bool enabled)
{
    const auto source = provider(id);
    if (!source || source->enabled == enabled)
        return;
    if (source->isBuiltIn) {
        setProviderEnabled(id, enabled);
        return;
    }
    auto config = getCustomApi(id);
    config.insert("enabled", enabled);
    updateCustomApi(id, config);
}

QVariantMap SettingsManager::getCustomApi(const QString &id) const
{
    for (const auto &entry : customApis()) {
        const auto api = entry.toMap();
        if (api.value("id").toString() == id)
            return api;
    }
    return {};
}

QStringList SettingsManager::providerCategories(const ApiProvider &provider) const
{
    const auto scanned = getCustomTags(provider.id);
    return scanned.isEmpty() ? provider.categories : scanned;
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
    const auto source = provider(apiId);
    if (!source)
        return;
    const auto all = providerCategories(*source);
    if (!all.contains(category))
        return;

    auto selected = getEnabledCategories(apiId);
    if (selected.isEmpty())
        selected = all;
    selected.removeAll("__none__");
    if (enabled && !selected.contains(category))
        selected.append(category);
    if (!enabled)
        selected.removeAll(category);
    if (selected.isEmpty())
        selected.append("__none__");
    setEnabledCategories(apiId, selected);
}

bool SettingsManager::isApiNsfwEnabled(const QString &apiId) const
{
    QString key = QString("api/%1/nsfwEnabled").arg(apiId);
    return m_settings->value(key, true).toBool();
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
    m_settings->remove("customApis");
    m_settings->beginWriteArray("customApis", apis.size());
    for (qsizetype i = 0; i < apis.size(); ++i) {
        m_settings->setArrayIndex(i);
        const auto config = apis.at(i).toMap();
        for (auto it = config.cbegin(); it != config.cend(); ++it)
            m_settings->setValue(it.key(), it.value());
    }
    m_settings->endArray();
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
    return qBound(1, m_settings->value("limits/maxConcurrentRequests", Constants::MAX_CONCURRENT_REQUESTS).toInt(), 20);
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
    
    qCInfo(logSettings).noquote() << QString("Migrating settings from version %1 to %2").arg(currentVersion).arg(CURRENT_VERSION);
    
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
    
    qCInfo(logSettings) << "Settings migration completed";
}
