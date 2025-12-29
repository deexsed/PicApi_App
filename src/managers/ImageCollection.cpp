#include "ImageCollection.h"
#include "LockManager.h"
#include "../core/Logger.h"
#include "../core/Constants.h"
#include <QCryptographicHash>
#include <QMutexLocker>
#include <algorithm>

ImageCollection::ImageCollection(QObject *parent)
    : QObject(parent)
{
}

void ImageCollection::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
    m_cachedMutex = nullptr;  // Сбросить кэш при изменении
}

QMutex* ImageCollection::getMutex() const
{
    if (m_cachedMutex) {
        return m_cachedMutex;
    }
    
    if (m_lockManager) {
        m_cachedMutex = m_lockManager->getMutex("image_collection");
        return m_cachedMutex;
    }
    m_cachedMutex = const_cast<QMutex*>(&m_mutex);
    return m_cachedMutex;
}

QString ImageCollection::calculateUrlHash(const QString &url) const
{
    // Оптимизация: toHex() возвращает ASCII, можно использовать fromLatin1 вместо fromUtf8
    QByteArray hash = QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha256);
    return QString::fromLatin1(hash.toHex());
}

bool ImageCollection::addImage(const ImageInfo &info)
{
    QMutexLocker locker(getMutex());
    
    // Вычислить хэш URL (всегда, без кэширования для экономии памяти)
    QString hashStr = calculateUrlHash(info.url);
    
    // Проверить дубликаты
    if (m_urlHashes.contains(hashStr)) {
        return false;  // Дубликат
    }
    
    // Добавить в коллекцию
    int newIndex = m_images.size();
    m_images.append(info);
    m_imageIndexMap[info.id] = newIndex;
    m_urlHashes.insert(hashStr);
    
    locker.unlock();
    emit countChanged(m_images.size());
    
    return true;
}

bool ImageCollection::removeImage(const QString &imageId)
{
    QMutexLocker locker(getMutex());
    
    auto it = m_imageIndexMap.find(imageId);
    if (it == m_imageIndexMap.end()) {
        return false;  // Не найдено
    }
    
    int index = it.value();
    if (index < 0 || index >= m_images.size()) {
        return false;
    }
    
    const ImageInfo &img = m_images.at(index);
    QString hashStr = calculateUrlHash(img.url);
    
    // Удалить из коллекции
    m_urlHashes.remove(hashStr);
    m_imageIndexMap.remove(imageId);
    m_images.removeAt(index);
    
    // Обновить индексы для элементов после удаленного
    for (int i = index; i < m_images.size(); ++i) {
        m_imageIndexMap[m_images.at(i).id] = i;
    }
    
    locker.unlock();
    emit countChanged(m_images.size());
    
    return true;
}

ImageInfo* ImageCollection::findImage(const QString &imageId)
{
    QMutexLocker locker(getMutex());
    
    auto it = m_imageIndexMap.find(imageId);
    if (it != m_imageIndexMap.end()) {
        int index = it.value();
        if (index >= 0 && index < m_images.size()) {
            return &m_images[index];
        }
    }
    return nullptr;
}

const ImageInfo* ImageCollection::findImage(const QString &imageId) const
{
    QMutexLocker locker(getMutex());
    
    auto it = m_imageIndexMap.find(imageId);
    if (it != m_imageIndexMap.end()) {
        int index = it.value();
        if (index >= 0 && index < m_images.size()) {
            return &m_images.at(index);
        }
    }
    return nullptr;
}

const QList<ImageInfo>& ImageCollection::getAllImagesRef() const
{
    // ВНИМАНИЕ: Вызывающий код должен удерживать мьютекс!
    return m_images;
}

QList<ImageInfo> ImageCollection::getAllImages() const
{
    QMutexLocker locker(getMutex());
    return m_images;
}

int ImageCollection::count() const
{
    QMutexLocker locker(getMutex());
    return m_images.size();
}

void ImageCollection::clear()
{
    QMutexLocker locker(getMutex());
    m_images.clear();
    m_imageIndexMap.clear();
    m_urlHashes.clear();
    
    locker.unlock();
    emit countChanged(0);
}

bool ImageCollection::isDuplicate(const QString &url) const
{
    QMutexLocker locker(getMutex());
    QString hashStr = calculateUrlHash(url);
    return m_urlHashes.contains(hashStr);
}

void ImageCollection::updateTimestamp(const QString &imageId, qint64 timestamp)
{
    QMutexLocker locker(getMutex());
    
    auto it = m_imageIndexMap.find(imageId);
    if (it != m_imageIndexMap.end()) {
        int index = it.value();
        if (index >= 0 && index < m_images.size()) {
            m_images[index].timestamp = timestamp;
        }
    }
}

void ImageCollection::updateDimensions(const QString &imageId, int width, int height)
{
    QMutexLocker locker(getMutex());
    
    auto it = m_imageIndexMap.find(imageId);
    if (it != m_imageIndexMap.end()) {
        int index = it.value();
        if (index >= 0 && index < m_images.size()) {
            m_images[index].width = width;
            m_images[index].height = height;
        }
    }
}

int ImageCollection::enforceMaxSize(int maxSize)
{
    if (maxSize < 0) {
        maxSize = Constants::MAX_IMAGES_IN_MEMORY;
    }
    
    QMutexLocker locker(getMutex());
    
    m_lastRemovedIds.clear();
    
    if (m_images.size() <= maxSize) {
        return 0;  // Лимит не превышен
    }
    
    // Сортируем по timestamp (старые изображения в начале)
    // Создаем список индексов для сортировки
    QVector<int> indices(m_images.size());
    std::iota(indices.begin(), indices.end(), 0);
    
    std::sort(indices.begin(), indices.end(), [this](int a, int b) {
        return m_images[a].timestamp < m_images[b].timestamp;
    });
    
    // Удаляем самые старые изображения
    int toRemove = m_images.size() - maxSize;
    int removed = 0;
    
    // Собираем ID для удаления
    QStringList idsToRemove;
    for (int i = 0; i < toRemove && i < indices.size(); ++i) {
        int idx = indices[i];
        if (idx >= 0 && idx < m_images.size()) {
            idsToRemove.append(m_images[idx].id);
        }
    }
    
    locker.unlock();
    
    // Удаляем изображения (removeImage сам блокирует мьютекс)
    for (const QString &id : idsToRemove) {
        if (removeImage(id)) {
            m_lastRemovedIds.append(id);
            ++removed;
        }
    }
    
    if (removed > 0) {
        LOG_DEBUG(Logger::CATEGORY_GENERAL, 
            QString("ImageCollection: enforced max size, removed %1 old images").arg(removed));
    }
    
    return removed;
}

QStringList ImageCollection::getLastRemovedIds() const
{
    QMutexLocker locker(getMutex());
    return m_lastRemovedIds;
}

