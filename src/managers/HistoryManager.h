#pragma once

#include "../core/interfaces/IHistoryManager.h"
#include "ApiManager.h"

#include <QHash>
#include <QMutex>
#include <QPointer>
#include <QTimer>
#include <QVariantMap>

class LockManager;
class ImageManager;

class HistoryManager final : public IHistoryManager
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QStringList imageIds READ getHistoryIds NOTIFY historyChanged)

public:
    explicit HistoryManager(QObject *parent = nullptr);
    ~HistoryManager() override;

    void setLockManager(LockManager *manager);
    void setImageManager(ImageManager *manager);

    Q_INVOKABLE void addToHistory(const QString &imageId) override;
    Q_INVOKABLE QStringList getHistoryIds() const override;
    Q_INVOKABLE void clearHistory() override;
    Q_INVOKABLE QVariantMap getEntry(const QString &imageId) const;
    Q_INVOKABLE bool restoreImage(const QString &imageId);
    Q_INVOKABLE void removeEntry(const QString &imageId);
    int count() const override;

signals:
    void entryChanged(const QString &id);

private:
    QMutex *mutex() const;
    void save();

    QPointer<LockManager> m_lockManager;
    QPointer<ImageManager> m_imageManager;
    QStringList m_history;
    QHash<QString, ImageInfo> m_entries;
    QTimer m_saveTimer;
    mutable QMutex m_mutex;
};
