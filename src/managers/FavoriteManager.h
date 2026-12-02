#pragma once

#include "../core/interfaces/IFavoriteManager.h"
#include "ApiManager.h"

#include <QHash>
#include <QMutex>
#include <QPointer>
#include <QSet>
#include <QTimer>

class ImageManager;
class LockManager;

class FavoriteManager final : public IFavoriteManager
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QStringList imageIds READ getFavoriteIds NOTIFY countChanged)

public:
    explicit FavoriteManager(QObject *parent = nullptr);
    ~FavoriteManager() override;

    void setLockManager(LockManager *manager);
    void setImageManager(ImageManager *manager);

    Q_INVOKABLE void toggleFavorite(const QString &imageId) override;
    Q_INVOKABLE bool isFavorite(const QString &imageId) const override;
    Q_INVOKABLE QStringList getFavoriteIds() const override;
    Q_INVOKABLE QVariantMap getEntry(const QString &imageId) const;
    Q_INVOKABLE bool restoreImage(const QString &imageId);
    int count() const override;

signals:
    void favoriteToggled(const QString &imageId, bool isFavorite);
    void countChanged();
    void entryChanged(const QString &id);

private:
    QMutex *mutex() const;
    void collectMetadata(const ImageInfo &image);
    void save();

    QPointer<LockManager> m_lockManager;
    QPointer<ImageManager> m_imageManager;
    QStringList m_order;
    QSet<QString> m_favorites;
    QHash<QString, ImageInfo> m_entries;
    QTimer m_saveTimer;
    mutable QMutex m_mutex;
};
