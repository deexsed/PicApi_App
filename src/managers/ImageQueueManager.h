#ifndef IMAGEQUEUEMANAGER_H
#define IMAGEQUEUEMANAGER_H

#include <QObject>
#include <QStringList>
#include <QMutex>
#include <QPointer>
#include "../core/Constants.h"

class LockManager;
class ImageDownloader;

/**
 * @brief Компонент для управления очередью загрузок изображений
 * 
 * Отвечает за:
 * - Управление очередью загрузок
 * - Координация с ImageDownloader для параллельных загрузок
 * - Обработка очереди с учетом лимитов
 * 
 * Принцип Single Responsibility: отвечает только за управление очередью загрузок.
 */
class ImageQueueManager : public QObject
{
    Q_OBJECT
    
public:
    explicit ImageQueueManager(QObject *parent = nullptr);
    ~ImageQueueManager() override = default;
    
    /**
     * @brief Установить менеджер блокировок
     */
    void setLockManager(LockManager *lockManager);
    
    /**
     * @brief Установить загрузчик изображений
     */
    void setImageDownloader(ImageDownloader *downloader);
    
    /**
     * @brief Добавить изображение в очередь
     */
    void enqueue(const QString &imageId);
    
    /**
     * @brief Добавить изображение в начало очереди (приоритетная загрузка)
     * Используется для видимых изображений
     */
    void enqueuePriority(const QString &imageId);
    
    /**
     * @brief Переместить изображение в начало очереди
     */
    void prioritize(const QString &imageId);
    
    /**
     * @brief Удалить изображение из очереди
     */
    void dequeue(const QString &imageId);
    
    /**
     * @brief Удалить изображение из очереди (алиас для dequeue)
     */
    void remove(const QString &imageId);
    
    /**
     * @brief Проверить, есть ли изображение в очереди
     */
    bool contains(const QString &imageId) const;
    
    /**
     * @brief Очистить очередь
     */
    void clear();
    
    /**
     * @brief Получить количество элементов в очереди
     */
    int count() const;
    
    /**
     * @brief Обработать очередь (запустить загрузки до лимита)
     * @param getImageInfo Функция для получения информации об изображении (imageId -> {url, isGif})
     */
    void processQueue(std::function<void(const QString&, const QString&, bool)> downloadCallback);
    
    /**
     * @brief Получить мьютекс для потокобезопасности
     */
    QMutex* getMutex() const;
    
signals:
    /**
     * @brief Сигнал об изменении размера очереди
     */
    void queueSizeChanged(int size);
    
private:
    QPointer<LockManager> m_lockManager;
    QPointer<ImageDownloader> m_imageDownloader;
    QStringList m_queue;
    
    // Внутренние мьютексы (fallback если LockManager не установлен)
    mutable QMutex m_mutex;
    mutable QMutex *m_cachedMutex = nullptr;
};

#endif // IMAGEQUEUEMANAGER_H

