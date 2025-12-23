#ifndef IAPIMANAGER_H
#define IAPIMANAGER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

// Forward declaration для ImageInfo
struct ImageInfo;

/**
 * @brief Интерфейс для менеджера API
 * 
 * Определяет контракт для работы с внешними API.
 * Позволяет легко подменять реализацию для тестирования.
 */
class IApiManager : public QObject
{
    Q_OBJECT
    
public:
    explicit IApiManager(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~IApiManager() = default;
    
    // Свойства
    /**
     * @brief Проверить, выполняется ли загрузка
     * @return true если есть активные запросы
     */
    virtual bool isLoading() const = 0;
    
    /**
     * @brief Получить текущий выбранный API
     * @return ID текущего API или пустая строка
     */
    virtual QString currentApi() const = 0;
    
    /**
     * @brief Получить текущий выбранный тег
     * @return Текущий тег или пустая строка
     */
    virtual QString currentTag() const = 0;
    
    /**
     * @brief Получить сообщение об ошибке
     * @return Текст последней ошибки или пустая строка
     */
    virtual QString errorMessage() const = 0;
    
    /**
     * @brief Установить текущий API
     * @param api ID API для установки
     */
    virtual void setCurrentApi(const QString &api) = 0;
    
    /**
     * @brief Установить текущий тег
     * @param tag Тег для установки
     */
    virtual void setCurrentTag(const QString &tag) = 0;
    
    // Основные методы API
    /**
     * @brief Получить одно изображение из указанного API
     * @param apiId ID провайдера API
     * @param category Категория/тег для запроса (опционально)
     * @param nsfw Включить NSFW контент
     * @note Результат приходит через сигнал imageReceived()
     */
    virtual void fetchImage(const QString &apiId, const QString &category = QString(), bool nsfw = false) = 0;
    
    /**
     * @brief Получить несколько изображений из указанного API
     * @param apiId ID провайдера API
     * @param count Количество изображений для загрузки
     * @param category Категория/тег для запроса (опционально)
     * @param nsfw Включить NSFW контент
     * @note Результаты приходят через сигнал imageReceived()
     */
    virtual void fetchImages(const QString &apiId, int count = 10, const QString &category = QString(), bool nsfw = false) = 0;
    
    /**
     * @brief Получить изображения из всех включенных API
     * @param enabledApis Список ID включенных провайдеров
     * @param countPerApi Количество изображений на каждый API
     * @param nsfw Включить NSFW контент
     * @note Результаты приходят через сигнал imageReceived()
     */
    virtual void fetchFromEnabledApis(const QStringList &enabledApis, int countPerApi = 5, bool nsfw = false) = 0;
    
    /**
     * @brief Отменить все активные запросы
     */
    virtual void cancelAllRequests() = 0;
    
    // Информация о провайдерах
    /**
     * @brief Получить список всех доступных провайдеров
     * @return Список провайдеров с их метаданными
     */
    virtual QVariantList getAvailableProviders() const = 0;
    
    /**
     * @brief Получить список категорий/тегов для указанного API
     * @param apiId ID провайдера API
     * @return Список доступных категорий/тегов
     */
    virtual QStringList getCategories(const QString &apiId) const = 0;
    
    /**
     * @brief Загрузить теги с API (если поддерживается)
     * @param apiId ID провайдера API
     * @note Результат приходит через сигнал tagsReceived()
     */
    virtual void fetchTags(const QString &apiId) = 0;
    
    /**
     * @brief Проверить, поддерживает ли API загрузку тегов
     * @param apiId ID провайдера API
     * @return true если API поддерживает загрузку тегов
     */
    virtual bool supportsTagsFetch(const QString &apiId) const = 0;
    
    /**
     * @brief Автоматический поиск тегов по базовому URL
     * @param baseUrl Базовый URL API для поиска
     * @note Пробует стандартные эндпоинты. Результат приходит через сигнал tagsDiscovered()
     */
    virtual void discoverTags(const QString &baseUrl) = 0;
    
    /**
     * @brief Отменить поиск тегов
     */
    virtual void cancelTagsDiscovery() = 0;
    
signals:
    void isLoadingChanged();
    void currentApiChanged();
    void currentTagChanged();
    void errorMessageChanged();
    void imageReceived(const ImageInfo &info);
    void tagsReceived(const QString &apiId, const QStringList &tags);
    void tagsDiscovered(const QString &baseUrl, const QStringList &tags);
    void requestError(const QString &apiId, const QString &error);
};

#endif // IAPIMANAGER_H

