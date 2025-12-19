#ifndef IMAGEPROVIDER_H
#define IMAGEPROVIDER_H

#include <QQuickImageProvider>
#include <QPointer>
#include <QCache>
#include <QMutex>

class ImageManager;
class LockManager;

class ImageProvider : public QQuickImageProvider
{
public:
    explicit ImageProvider(ImageManager *imageManager);
    ~ImageProvider() override = default;
    
    void setLockManager(LockManager *lockManager);
    
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
    
private:
    QPointer<ImageManager> m_imageManager;
    LockManager *m_lockManager = nullptr;  // Менеджер блокировок
    mutable QCache<QString, QImage> m_imageCache;  // Кэш QImage объектов
    mutable QMutex m_cacheMutex;  // Внутренний мьютекс (fallback если LockManager не установлен)
    
    // Вспомогательный метод для получения мьютекса через LockManager
    QMutex* getCacheMutex() const;
    
    static constexpr int MAX_CACHED_IMAGES = 15;  // Максимум кэшированных изображений (уменьшено для экономии ОЗУ)
};

#endif // IMAGEPROVIDER_H

