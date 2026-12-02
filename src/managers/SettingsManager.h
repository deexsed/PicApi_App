#ifndef SETTINGSMANAGER_H
#define SETTINGSMANAGER_H

#include <QObject>
#include <QSettings>
#include <QVariantList>
#include <memory>
#include "../core/interfaces/ISettingsManager.h"
#include "../core/Constants.h"
#include "../providers/ApiProvider.h"

class SettingsManager : public ISettingsManager
{
    Q_OBJECT
    Q_PROPERTY(bool nsfwEnabled READ nsfwEnabled WRITE setNsfwEnabled NOTIFY nsfwEnabledChanged)
    Q_PROPERTY(bool autoRefresh READ autoRefresh WRITE setAutoRefresh NOTIFY autoRefreshChanged)
    Q_PROPERTY(int refreshInterval READ refreshInterval WRITE setRefreshInterval NOTIFY refreshIntervalChanged)
    Q_PROPERTY(QString imageSize READ imageSize WRITE setImageSize NOTIFY imageSizeChanged)
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(bool sidebarCollapsed READ sidebarCollapsed WRITE setSidebarCollapsed NOTIFY sidebarCollapsedChanged)
    Q_PROPERTY(bool reducedMotion READ reducedMotion WRITE setReducedMotion NOTIFY reducedMotionChanged)
    Q_PROPERTY(bool systemReducedMotion READ systemReducedMotion NOTIFY systemReducedMotionChanged)
    Q_PROPERTY(bool animateHomeArtwork READ animateHomeArtwork WRITE setAnimateHomeArtwork NOTIFY animateHomeArtworkChanged)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(bool autoplayGif READ autoplayGif WRITE setAutoplayGif NOTIFY autoplayGifChanged)
    Q_PROPERTY(bool slideshowEnabled READ slideshowEnabled WRITE setSlideshowEnabled NOTIFY slideshowEnabledChanged)
    Q_PROPERTY(int slideshowInterval READ slideshowInterval WRITE setSlideshowInterval NOTIFY slideshowIntervalChanged)
    Q_PROPERTY(bool autoScanTags READ autoScanTags WRITE setAutoScanTags NOTIFY autoScanTagsChanged)
    Q_PROPERTY(int autoScanTagsInterval READ autoScanTagsInterval WRITE setAutoScanTagsInterval NOTIFY autoScanTagsIntervalChanged)
    Q_PROPERTY(QVariantList customApis READ customApis NOTIFY customApisChanged)
    
    // ========== Настраиваемые лимиты ==========
    Q_PROPERTY(int maxImagesInMemory READ maxImagesInMemory WRITE setMaxImagesInMemory NOTIFY maxImagesInMemoryChanged)
    Q_PROPERTY(qint64 maxMemoryCacheSize READ maxMemoryCacheSize WRITE setMaxMemoryCacheSize NOTIFY maxMemoryCacheSizeChanged)
    Q_PROPERTY(int maxConcurrentDownloads READ maxConcurrentDownloads WRITE setMaxConcurrentDownloads NOTIFY maxConcurrentDownloadsChanged)
    Q_PROPERTY(int maxConcurrentRequests READ maxConcurrentRequests WRITE setMaxConcurrentRequests NOTIFY maxConcurrentRequestsChanged)
    Q_PROPERTY(double memoryLimitMB READ memoryLimitMB WRITE setMemoryLimitMB NOTIFY memoryLimitMBChanged)
    
public:
    explicit SettingsManager(QObject *parent = nullptr);
    ~SettingsManager() override = default;
    
    // ========== Общие настройки ==========
    bool nsfwEnabled() const override;
    void setNsfwEnabled(bool enabled) override;
    
    bool autoRefresh() const override;
    void setAutoRefresh(bool enabled) override;
    
    int refreshInterval() const override;
    void setRefreshInterval(int seconds) override;
    
    // ========== UI настройки ==========
    QString imageSize() const override;
    void setImageSize(const QString &size) override;
    
    QString theme() const override;
    void setTheme(const QString &theme) override;

    bool sidebarCollapsed() const;
    void setSidebarCollapsed(bool collapsed);
    bool reducedMotion() const;
    void setReducedMotion(bool reduced);
    bool systemReducedMotion() const { return m_systemReducedMotion; }
    void setSystemReducedMotion(bool reduced);
    bool animateHomeArtwork() const;
    void setAnimateHomeArtwork(bool animate);
    
    QString language() const override;
    void setLanguage(const QString &language) override;
    Q_INVOKABLE QStringList getAvailableLanguages() const override;
    Q_INVOKABLE QString getLanguageName(const QString &code) const;
    
    bool autoplayGif() const override;
    void setAutoplayGif(bool enabled) override;
    
    bool slideshowEnabled() const override;
    void setSlideshowEnabled(bool enabled) override;
    
    int slideshowInterval() const override;
    void setSlideshowInterval(int seconds) override;
    
    // ========== Автосканирование тегов ==========
    bool autoScanTags() const override;
    void setAutoScanTags(bool enabled) override;
    
    int autoScanTagsInterval() const override;  // Интервал в часах
    void setAutoScanTagsInterval(int hours) override;
    
    Q_INVOKABLE qint64 lastTagsScanTime(const QString &apiId) const override;
    Q_INVOKABLE void setLastTagsScanTime(const QString &apiId, qint64 timestamp) override;
    
    // ========== Настройки провайдеров (новый API) ==========
    
    /**
     * Проверить, включен ли провайдер
     */
    Q_INVOKABLE bool isProviderEnabled(const QString &providerId) const override;
    
    /**
     * Включить/выключить провайдер
     */
    Q_INVOKABLE void setProviderEnabled(const QString &providerId, bool enabled) override;
    
    /**
     * Получить список ID включенных провайдеров
     */
    Q_INVOKABLE QStringList getEnabledProviderIds() const;
    QStringList getEnabledProviders() const override;  // Реализация интерфейса
    
    /**
     * Получить информацию о всех провайдерах
     */
    Q_INVOKABLE QVariantList getAllProviders() const;
    
    QList<ApiProvider> providers() const;
    std::optional<ApiProvider> provider(const QString &id) const;
    QStringList providerCategories(const ApiProvider &provider) const;
    QVariantList customApis() const override;
    void addCustomApi(const QVariantMap &api) override;
    void updateCustomApi(const QString &id, const QVariantMap &api) override;
    void removeCustomApi(const QString &id) override;
    QVariantMap getCustomApi(const QString &id) const override;
    void setApiEnabled(const QString &id, bool enabled);

    // ========== Категории/Теги ==========
    Q_INVOKABLE QStringList getEnabledTags(const QString &apiId) const;
    Q_INVOKABLE void setEnabledTags(const QString &apiId, const QStringList &tags);
    Q_INVOKABLE QStringList getBlockedTags() const;
    Q_INVOKABLE void setBlockedTags(const QStringList &tags);
    
    /**
     * Получить включенные категории для API (пустой список = все включены)
     */
    Q_INVOKABLE QStringList getEnabledCategories(const QString &apiId) const;
    
    /**
     * Установить включенные категории для API
     */
    Q_INVOKABLE void setEnabledCategories(const QString &apiId, const QStringList &categories);
    
    /**
     * Проверить, включена ли категория для API
     */
    Q_INVOKABLE bool isCategoryEnabled(const QString &apiId, const QString &category) const;
    
    /**
     * Включить/отключить категорию для API
     */
    Q_INVOKABLE void setCategoryEnabled(const QString &apiId, const QString &category, bool enabled);
    
    /**
     * Включен ли NSFW для конкретного API
     */
    Q_INVOKABLE bool isApiNsfwEnabled(const QString &apiId) const;
    
    /**
     * Установить NSFW для конкретного API
     */
    Q_INVOKABLE void setApiNsfwEnabled(const QString &apiId, bool enabled);
    
    /**
     * Получить кастомные (загруженные) теги для API
     */
    Q_INVOKABLE QStringList getCustomTags(const QString &apiId) const;
    
    /**
     * Сохранить кастомные теги для API
     */
    Q_INVOKABLE void setCustomTags(const QString &apiId, const QStringList &tags);
    
    /**
     * Есть ли кастомные теги для API
     */
    Q_INVOKABLE bool hasCustomTags(const QString &apiId) const;
    
    // ========== Настраиваемые лимиты ==========
    int maxImagesInMemory() const;
    void setMaxImagesInMemory(int count);
    
    qint64 maxMemoryCacheSize() const;  // В байтах
    void setMaxMemoryCacheSize(qint64 size);
    
    int maxConcurrentDownloads() const;
    void setMaxConcurrentDownloads(int count);
    
    int maxConcurrentRequests() const;
    void setMaxConcurrentRequests(int count);
    
    double memoryLimitMB() const;
    void setMemoryLimitMB(double limitMB);
    
signals:
    void nsfwEnabledChanged();
    void autoRefreshChanged();
    void refreshIntervalChanged();
    void imageSizeChanged();
    void themeChanged();
    void sidebarCollapsedChanged();
    void reducedMotionChanged();
    void systemReducedMotionChanged();
    void animateHomeArtworkChanged();
    void languageChanged(const QString &language);
    void autoplayGifChanged();
    void slideshowEnabledChanged();
    void slideshowIntervalChanged();
    void autoScanTagsChanged();
    void autoScanTagsIntervalChanged();
    void customApisChanged();
    void providerSettingsChanged();
    void apiUpdated(const QString &id);
    void apiRemoved(const QString &id, bool authenticated);
    void categoriesChanged(const QString &apiId);
    void apiNsfwChanged(const QString &apiId);
    void maxImagesInMemoryChanged();
    void maxMemoryCacheSizeChanged();
    void maxConcurrentDownloadsChanged();
    void maxConcurrentRequestsChanged();
    void memoryLimitMBChanged();
    
private:
    bool m_systemReducedMotion = false;
    void saveCustomApis(const QVariantList &apis);
    void migrateSettings();  // Миграция настроек при изменении версии
    
    std::unique_ptr<QSettings> m_settings;
};

#endif // SETTINGSMANAGER_H
