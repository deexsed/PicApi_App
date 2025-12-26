#ifndef IMAGEPROVIDER_H
#define IMAGEPROVIDER_H

#include <QQuickImageProvider>
#include <QPointer>
#include <QCache>
#include <QMutex>
#include <QMap>
#include <QSet>
#include "../core/Constants.h"

class ImageManager;
class LockManager;

class ImageProvider : public QQuickImageProvider
{
public:
    explicit ImageProvider(ImageManager *imageManager);
    ~ImageProvider() override = default;
    
    void setLockManager(LockManager *lockManager);
    
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
    
    /**
     * @brief Удалить изображение из кэша (для оптимизации памяти)
     * @param imageId ID изображения
     */
    void removeFromCache(const QString &imageId);
    
    /**
     * @brief Очистить весь кэш
     */
    void clearCache();
    
private:
    QPointer<ImageManager> m_imageManager;
    LockManager *m_lockManager = nullptr;  // Менеджер блокировок
    mutable QCache<QString, QImage> m_imageCache;  // Кэш QImage объектов
    mutable QMap<QString, QSet<QString>> m_imageIdToCacheKeys;  // Маппинг imageId -> cacheKeys для эффективного удаления
    mutable QMutex m_cacheMutex;  // Внутренний мьютекс (fallback если LockManager не установлен)
    mutable qint64 m_cacheSize = 0;  // Текущий размер кэша в байтах
    
    // Вспомогательный метод для получения мьютекса через LockManager
    QMutex* getCacheMutex() const;
    
    // Внутренний метод удаления из кэша (без блокировки мьютекса)
    void removeFromCacheInternal(const QString &imageId);
    
    // Константы вынесены в Constants.h
};

#endif // IMAGEPROVIDER_H

