#include "ImageCleanupStrategy.h"
#include "FavoriteManager.h"
#include "HistoryManager.h"
#include "../core/Constants.h"
#include <QDateTime>
#include <algorithm>

ImageCleanupStrategy::ImageCleanupStrategy(QObject *parent)
    : QObject(parent)
{
}

void ImageCleanupStrategy::setFavoriteManager(FavoriteManager *favoriteManager)
{
    m_favoriteManager = favoriteManager;
}

void ImageCleanupStrategy::setHistoryManager(HistoryManager *historyManager)
{
    m_historyManager = historyManager;
}

bool ImageCleanupStrategy::shouldRemoveImage(const ImageInfo &img, 
                                            bool checkAge, 
                                            qint64 maxAge, 
                                            qint64 currentTime) const
{
    // Не удалять избранные
    if (m_favoriteManager && m_favoriteManager->isFavorite(img.id)) {
        return false;
    }
    
    // Не удалять из истории
    if (m_historyManager && m_historyManager->getHistoryIds().contains(img.id)) {
        return false;
    }
    
    // Проверить возраст изображения, если требуется
    if (checkAge && maxAge > 0 && currentTime > 0) {
        if (currentTime - img.timestamp <= maxAge) {
            return false;  // Слишком новое для удаления
        }
    }
    
    return true;
}

QList<int> ImageCleanupStrategy::findImagesToRemove(const QList<ImageInfo> &images,
                                                    int removeCount,
                                                    bool checkAge,
                                                    qint64 maxAge,
                                                    int maxCheck) const
{
    QList<int> indicesToRemove;
    QSet<int> indicesToRemoveSet;  // Для O(1) проверки
    
    qint64 currentTime = checkAge ? QDateTime::currentMSecsSinceEpoch() : 0;
    int checked = 0;
    int checkLimit = (maxCheck > 0) ? maxCheck : images.size();
    
    // Сначала пытаемся удалить изображения, которые не важны
    for (int i = 0; i < images.size() && indicesToRemove.size() < removeCount && checked < checkLimit; ++i) {
        const ImageInfo &img = images.at(i);
        ++checked;
        
        // Проверить, нужно ли удалять это изображение
        if (shouldRemoveImage(img, checkAge, maxAge, currentTime)) {
            indicesToRemove.append(i);
            indicesToRemoveSet.insert(i);
        }
    }
    
    // Если не набрали достаточно и не проверяем возраст, удаляем самые старые (первые в списке)
    if (!checkAge && indicesToRemove.size() < removeCount) {
        for (int i = 0; i < images.size() && indicesToRemove.size() < removeCount; ++i) {
            if (!indicesToRemoveSet.contains(i)) {
                indicesToRemove.append(i);
                indicesToRemoveSet.insert(i);
            }
        }
    }
    
    // Сортировать в обратном порядке для безопасного удаления
    std::sort(indicesToRemove.begin(), indicesToRemove.end());
    std::reverse(indicesToRemove.begin(), indicesToRemove.end());
    
    return indicesToRemove;
}

