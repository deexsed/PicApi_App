#ifndef IMAGEVISIBILITYTRACKER_H
#define IMAGEVISIBILITYTRACKER_H

#include <QObject>
#include <QSet>
#include <QTimer>
#include <QMutex>
#include <QPointer>
#include "../core/Constants.h"

class LockManager;
class CacheManager;
class ImageProvider;

/**
 * @brief Компонент для отслеживания видимости изображений
 * 
 * Отвечает за:
 * - Отслеживание видимых изображений
 * - Автоматическая выгрузка невидимых изображений из памяти
 * - Оптимизация использования памяти
 * 
 * Принцип Single Responsibility: отвечает только за управление видимостью изображений.
 */
class ImageVisibilityTracker : public QObject
{
    Q_OBJECT
    
public:
    explicit ImageVisibilityTracker(QObject *parent = nullptr);
    ~ImageVisibilityTracker() override = default;
    
    /**
     * @brief Установить менеджер блокировок
     */
    void setLockManager(LockManager *lockManager);
    
    /**
     * @brief Установить менеджер кэширования
     */
    void setCacheManager(CacheManager *cacheManager);
    
    /**
     * @brief Установить провайдер изображений
     */
    void setImageProvider(ImageProvider *provider);
    
    /**
     * @brief Отметить изображение как видимое
     */
    void markVisible(const QString &imageId);
    
    /**
     * @brief Отметить изображение как невидимое
     */
    void markInvisible(const QString &imageId);
    
    /**
     * @brief Проверить, видимо ли изображение
     */
    bool isVisible(const QString &imageId) const;
    
    /**
     * @brief Удалить изображение из отслеживания (при удалении из коллекции)
     */
    void removeImage(const QString &imageId);
    
    /**
     * @brief Очистить все отслеживание
     */
    void clear();
    
    /**
     * @brief Получить мьютекс для потокобезопасности
     */
    QMutex* getMutex() const;
    
signals:
    /**
     * @brief Сигнал о необходимости выгрузить изображение из памяти
     */
    void imageShouldUnload(const QString &imageId);
    
private slots:
    /**
     * @brief Периодическая очистка невидимых изображений
     */
    void unloadInvisibleImages();
    
private:
    /**
     * @brief Выгрузить изображение из памяти
     */
    void unloadImageFromMemory(const QString &imageId);
    
    /**
     * @brief Выгрузить изображение из временного кэша
     */
    void unloadTemporaryCache(const QString &imageId);
    
    QPointer<LockManager> m_lockManager;
    QPointer<CacheManager> m_cacheManager;
    ImageProvider *m_imageProvider = nullptr;
    
    QSet<QString> m_visibleImages;
    QSet<QString> m_recentlyVisible;  // Недавно видимые (для задержки выгрузки)
    QTimer *m_cleanupTimer;
    QTimer *m_unloadTimer;  // Таймер для отложенной выгрузки
    
    // Внутренние мьютексы (fallback если LockManager не установлен)
    mutable QMutex m_mutex;
    mutable QMutex *m_cachedMutex = nullptr;
};

#endif // IMAGEVISIBILITYTRACKER_H

