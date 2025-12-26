#ifndef IMAGEMETADATAPERSISTENCE_H
#define IMAGEMETADATAPERSISTENCE_H

#include <QObject>
#include <QList>
#include <QByteArray>
#include <QPointer>
#include "ApiManager.h"

class ResourceManager;

/**
 * @brief Компонент для сохранения и загрузки метаданных изображений
 * 
 * Отвечает за:
 * - Сохранение метаданных изображений в QSettings
 * - Загрузка метаданных из QSettings
 * - Сериализация/десериализация метаданных
 * 
 * Принцип Single Responsibility: отвечает только за персистентность метаданных.
 */
class ImageMetadataPersistence : public QObject
{
    Q_OBJECT
    
public:
    explicit ImageMetadataPersistence(QObject *parent = nullptr);
    ~ImageMetadataPersistence() override = default;
    
    /**
     * @brief Установить менеджер ресурсов
     */
    void setResourceManager(ResourceManager *resourceManager);
    
    /**
     * @brief Сохранить метаданные изображений
     * @param images Список изображений для сохранения
     * @param async Сохранять асинхронно
     */
    void saveMetadata(const QList<ImageInfo> &images, bool async = true);
    
    /**
     * @brief Загрузить метаданные изображений
     * @return Список изображений
     */
    QList<ImageInfo> loadMetadata() const;
    
    /**
     * @brief Очистить сохраненные метаданные
     */
    void clearMetadata();
    
private:
    /**
     * @brief Сериализовать метаданные в JSON
     */
    QByteArray serializeMetadata(const QList<ImageInfo> &images) const;
    
    /**
     * @brief Десериализовать метаданные из JSON
     */
    QList<ImageInfo> deserializeMetadata(const QByteArray &data) const;
    
    QPointer<ResourceManager> m_resourceManager;
    
    static constexpr const char* SETTINGS_KEY = "cachedImagesMeta";
};

#endif // IMAGEMETADATAPERSISTENCE_H

