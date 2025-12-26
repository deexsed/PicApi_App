#ifndef IMAGECOLLECTION_H
#define IMAGECOLLECTION_H

#include <QObject>
#include <QList>
#include <QMap>
#include <QSet>
#include <QMutex>
#include <QPointer>
#include "ApiManager.h"

class LockManager;

/**
 * @brief Компонент для управления коллекцией изображений
 * 
 * Отвечает за:
 * - Хранение списка изображений
 * - Быстрый поиск по ID (O(1))
 * - Проверка дубликатов по URL
 * - Добавление/удаление изображений
 * 
 * Принцип Single Responsibility: отвечает только за управление коллекцией изображений.
 */
class ImageCollection : public QObject
{
    Q_OBJECT
    
public:
    explicit ImageCollection(QObject *parent = nullptr);
    ~ImageCollection() override = default;
    
    /**
     * @brief Установить менеджер блокировок
     */
    void setLockManager(LockManager *lockManager);
    
    /**
     * @brief Добавить изображение в коллекцию
     * @param info Информация об изображении
     * @return true если добавлено, false если дубликат
     */
    bool addImage(const ImageInfo &info);
    
    /**
     * @brief Удалить изображение из коллекции
     * @param imageId ID изображения
     * @return true если удалено, false если не найдено
     */
    bool removeImage(const QString &imageId);
    
    /**
     * @brief Найти изображение по ID
     * @param imageId ID изображения
     * @return Указатель на ImageInfo или nullptr
     */
    ImageInfo* findImage(const QString &imageId);
    
    /**
     * @brief Найти изображение по ID (константная версия)
     */
    const ImageInfo* findImage(const QString &imageId) const;
    
    /**
     * @brief Получить все изображения (константная ссылка для избежания копий)
     * @warning Не храните эту ссылку дольше scope текущего вызова!
     */
    const QList<ImageInfo>& getAllImagesRef() const;
    
    /**
     * @brief Получить все изображения (копия для безопасного использования в потоках)
     * @deprecated Используйте getAllImagesRef() для оптимизации памяти
     */
    QList<ImageInfo> getAllImages() const;
    
    /**
     * @brief Получить количество изображений
     */
    int count() const;
    
    /**
     * @brief Очистить коллекцию
     */
    void clear();
    
    /**
     * @brief Проверить, является ли URL дубликатом
     */
    bool isDuplicate(const QString &url) const;
    
    /**
     * @brief Обновить временную метку изображения
     */
    void updateTimestamp(const QString &imageId, qint64 timestamp);
    
    /**
     * @brief Обновить размеры изображения
     */
    void updateDimensions(const QString &imageId, int width, int height);
    
    /**
     * @brief Получить мьютекс для потокобезопасности
     */
    QMutex* getMutex() const;
    
    /**
     * @brief Применить ограничение размера коллекции
     * Удаляет старые изображения при превышении лимита
     * @param maxSize Максимальный размер (по умолчанию MAX_IMAGES_IN_MEMORY)
     * @return Количество удаленных изображений
     */
    int enforceMaxSize(int maxSize = -1);
    
    /**
     * @brief Получить список ID удаленных при очистке изображений
     */
    QStringList getLastRemovedIds() const;
    
signals:
    /**
     * @brief Сигнал об изменении количества изображений
     */
    void countChanged(int count);
    
private:
    /**
     * @brief Вычислить хэш URL
     */
    QString calculateUrlHash(const QString &url) const;
    
    QPointer<LockManager> m_lockManager;
    QList<ImageInfo> m_images;
    QMap<QString, int> m_imageIndexMap;  // imageId -> index для O(1) поиска
    QSet<QString> m_urlHashes;  // Для проверки дубликатов
    QStringList m_lastRemovedIds;  // ID последних удаленных изображений
    
    // Внутренние мьютексы (fallback если LockManager не установлен)
    mutable QMutex m_mutex;
    mutable QMutex *m_cachedMutex = nullptr;
};

#endif // IMAGECOLLECTION_H

