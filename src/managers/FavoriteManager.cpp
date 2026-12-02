#include "FavoriteManager.h"

#include "ImageManager.h"
#include "ImageMetadataPersistence.h"
#include "LockManager.h"

#include <QDateTime>
#include <QMutexLocker>
#include <QSettings>

namespace {
const auto favoritesKey = QStringLiteral("favorites");
const auto metadataKey = QStringLiteral("favoritesMeta");
}

FavoriteManager::FavoriteManager(QObject *parent)
    : IFavoriteManager(parent)
{
    QSettings settings;
    for (const auto &id : settings.value(favoritesKey).toStringList()) {
        if (!id.isEmpty() && !m_favorites.contains(id)) {
            m_favorites.insert(id);
            m_order.append(id);
        }
    }
    for (const auto &entry : ImageMetadataPersistence::deserializeMetadata(settings.value(metadataKey).toByteArray())) {
        if (!entry.url.isEmpty() && m_favorites.contains(entry.id))
            m_entries.insert(entry.id, entry);
    }

    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(1000);
    connect(&m_saveTimer, &QTimer::timeout, this, &FavoriteManager::save);
}

FavoriteManager::~FavoriteManager()
{
    if (m_saveTimer.isActive())
        save();
}

void FavoriteManager::setLockManager(LockManager *manager)
{
    m_lockManager = manager;
}

void FavoriteManager::setImageManager(ImageManager *manager)
{
    if (manager == m_imageManager)
        return;
    if (m_imageManager)
        disconnect(m_imageManager, &ImageManager::imageAdded, this, &FavoriteManager::collectMetadata);
    m_imageManager = manager;
    if (!manager)
        return;

    connect(manager, &ImageManager::imageAdded, this, &FavoriteManager::collectMetadata);
    for (const auto &id : getFavoriteIds()) {
        if (const auto *image = manager->getImageInfoById(id))
            collectMetadata(*image);
    }
}

QMutex *FavoriteManager::mutex() const
{
    return m_lockManager ? m_lockManager->getMutex(QStringLiteral("favorites")) : &m_mutex;
}

void FavoriteManager::toggleFavorite(const QString &imageId)
{
    if (imageId.isEmpty())
        return;

    bool added;
    {
        QMutexLocker locker(mutex());
        added = !m_favorites.remove(imageId);
        if (added) {
            m_favorites.insert(imageId);
            m_order.prepend(imageId);
        } else {
            m_order.removeAll(imageId);
            m_entries.remove(imageId);
        }
    }
    if (added && m_imageManager) {
        if (const auto *image = m_imageManager->getImageInfoById(imageId))
            collectMetadata(*image);
    }

    m_saveTimer.start();
    emit favoriteToggled(imageId, added);
    emit countChanged();
}

void FavoriteManager::collectMetadata(const ImageInfo &image)
{
    if (image.url.isEmpty())
        return;

    const auto id = image.id;
    {
        QMutexLocker locker(mutex());
        if (!m_favorites.contains(image.id) || m_entries.contains(image.id))
            return;
        auto entry = image;
        entry.timestamp = QDateTime::currentMSecsSinceEpoch();
        m_entries.insert(entry.id, entry);
    }

    m_saveTimer.start();
    emit entryChanged(id);
}

bool FavoriteManager::isFavorite(const QString &imageId) const
{
    QMutexLocker locker(mutex());
    return m_favorites.contains(imageId);
}

QStringList FavoriteManager::getFavoriteIds() const
{
    QMutexLocker locker(mutex());
    return m_order;
}

QVariantMap FavoriteManager::getEntry(const QString &imageId) const
{
    QMutexLocker locker(mutex());
    const auto entry = m_entries.constFind(imageId);
    return entry == m_entries.cend() ? QVariantMap() : entry->toVariantMap();
}

bool FavoriteManager::restoreImage(const QString &imageId)
{
    if (!m_imageManager)
        return false;

    ImageInfo entry;
    {
        QMutexLocker locker(mutex());
        entry = m_entries.value(imageId);
    }
    if (entry.url.isEmpty())
        return false;
    if (!m_imageManager->getImageInfoById(imageId))
        m_imageManager->rememberImageMetadata(entry);
    return true;
}

int FavoriteManager::count() const
{
    QMutexLocker locker(mutex());
    return m_order.size();
}

void FavoriteManager::save()
{
    QStringList ids;
    QList<ImageInfo> entries;
    {
        QMutexLocker locker(mutex());
        ids = m_order;
        entries.reserve(m_entries.size());
        for (const auto &id : ids) {
            const auto entry = m_entries.constFind(id);
            if (entry != m_entries.cend())
                entries.append(*entry);
        }
    }

    QSettings settings;
    settings.setValue(favoritesKey, ids);
    settings.setValue(metadataKey, ImageMetadataPersistence::serializeMetadata(entries));
}
