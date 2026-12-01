#ifndef IMAGEPROVIDER_H
#define IMAGEPROVIDER_H

#include <QQuickImageProvider>
#include <QPointer>
#include <QCache>
#include <QMutex>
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
    
    void clearCache();
    
private:
    QPointer<ImageManager> m_imageManager;
    LockManager *m_lockManager = nullptr;  // Менеджер блокировок
    QCache<QString, QImage> m_imageCache;
    mutable QMutex m_cacheMutex;

    QMutex *getCacheMutex() const;
};

#endif // IMAGEPROVIDER_H
