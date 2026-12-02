#include "HistoryManager.h"

#include "ImageManager.h"
#include "ImageMetadataPersistence.h"
#include "LockManager.h"
#include "../core/Constants.h"

#include <QDateTime>
#include <QMutexLocker>
#include <QSettings>

namespace {
const auto historyKey = QStringLiteral("history");
const auto metadataKey = QStringLiteral("historyMeta");
}

HistoryManager::HistoryManager(QObject *parent)
    : IHistoryManager(parent)
{
    QSettings settings;
    const auto ids = settings.value(historyKey).toStringList();
    for (const auto &id : ids) {
        if (!id.isEmpty() && !m_history.contains(id))
            m_history.append(id);
        if (m_history.size() == Constants::MAX_HISTORY_SIZE)
            break;
    }

    const auto entries = ImageMetadataPersistence::deserializeMetadata(settings.value(metadataKey).toByteArray());
    for (const auto &entry : entries) {
        if (!entry.url.isEmpty() && m_history.contains(entry.id))
            m_entries.insert(entry.id, entry);
    }

    m_saveTimer.setInterval(Constants::HISTORY_SAVE_META_INTERVAL_MS);
    m_saveTimer.setSingleShot(true);
    connect(&m_saveTimer, &QTimer::timeout, this, &HistoryManager::save);
}

HistoryManager::~HistoryManager()
{
    if (m_saveTimer.isActive())
        save();
}

void HistoryManager::setLockManager(LockManager *manager)
{
    m_lockManager = manager;
}

void HistoryManager::setImageManager(ImageManager *manager)
{
    m_imageManager = manager;
    if (!manager)
        return;

    const auto ids = getHistoryIds();
    for (auto it = ids.crbegin(); it != ids.crend(); ++it) {
        const auto entry = m_entries.constFind(*it);
        if (entry != m_entries.cend() && !manager->getImageInfoById(*it))
            manager->addImage(*entry);
    }
}

QMutex *HistoryManager::mutex() const
{
    return m_lockManager ? m_lockManager->getMutex(QStringLiteral("history")) : &m_mutex;
}

void HistoryManager::addToHistory(const QString &imageId)
{
    if (imageId.isEmpty())
        return;

    ImageInfo entry;
    if (m_imageManager) {
        if (const auto *image = m_imageManager->getImageInfoById(imageId))
            entry = *image;
    }

    bool moved = false;
    bool countChangedByVisit = false;
    bool restore = false;
    {
        QMutexLocker locker(mutex());
        if (entry.id.isEmpty()) {
            entry = m_entries.value(imageId);
            restore = !entry.id.isEmpty();
        }
        if (!entry.id.isEmpty()) {
            entry.timestamp = QDateTime::currentMSecsSinceEpoch();
            m_entries.insert(imageId, entry);
        }

        moved = m_history.isEmpty() || m_history.constFirst() != imageId;
        if (moved) {
            const auto previousCount = m_history.size();
            m_history.removeAll(imageId);
            m_history.prepend(imageId);
            if (m_history.size() > Constants::MAX_HISTORY_SIZE)
                m_entries.remove(m_history.takeLast());
            countChangedByVisit = previousCount != m_history.size();
        }
    }

    if (m_imageManager) {
        if (restore)
            m_imageManager->rememberImageMetadata(entry);
        m_imageManager->updateImageTimestamp(imageId);
    }
    m_saveTimer.start();
    if (moved)
        emit historyChanged();
    else if (!entry.id.isEmpty())
        emit entryChanged(imageId);
    if (countChangedByVisit)
        emit countChanged();
}

QStringList HistoryManager::getHistoryIds() const
{
    QMutexLocker locker(mutex());
    return m_history;
}

QVariantMap HistoryManager::getEntry(const QString &imageId) const
{
    QMutexLocker locker(mutex());
    const auto entry = m_entries.constFind(imageId);
    return entry == m_entries.cend() ? QVariantMap() : entry->toVariantMap();
}

bool HistoryManager::restoreImage(const QString &imageId)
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

void HistoryManager::removeEntry(const QString &imageId)
{
    {
        QMutexLocker locker(mutex());
        if (!m_history.removeOne(imageId))
            return;
        m_entries.remove(imageId);
    }
    m_saveTimer.start();
    emit historyChanged();
    emit countChanged();
}

void HistoryManager::clearHistory()
{
    {
        QMutexLocker locker(mutex());
        if (m_history.isEmpty())
            return;
        m_history.clear();
        m_entries.clear();
    }

    m_saveTimer.stop();
    save();
    emit historyChanged();
    emit countChanged();
}

int HistoryManager::count() const
{
    QMutexLocker locker(mutex());
    return m_history.size();
}

void HistoryManager::save()
{
    QStringList ids;
    QList<ImageInfo> entries;
    {
        QMutexLocker locker(mutex());
        ids = m_history;
        entries.reserve(m_entries.size());
        for (const auto &id : ids) {
            const auto entry = m_entries.constFind(id);
            if (entry != m_entries.cend())
                entries.append(*entry);
        }
    }

    QSettings settings;
    settings.setValue(historyKey, ids);
    settings.setValue(metadataKey, ImageMetadataPersistence::serializeMetadata(entries));
}
