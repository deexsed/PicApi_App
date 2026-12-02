#ifndef IMAGECLEANUPSTRATEGY_H
#define IMAGECLEANUPSTRATEGY_H

#include <QObject>
#include <QList>
#include <QPointer>
#include "ApiManager.h"

class FavoriteManager;
class HistoryManager;

/**
 * @brief Стратегия очистки изображений
 * 
 * Отвечает за:
 * - Определение, какие изображения можно удалить
 * - Выбор изображений для удаления по различным критериям
 * 
 * Принцип Single Responsibility: отвечает только за логику очистки изображений.
 * Принцип Strategy: позволяет использовать разные стратегии очистки.
 */
class ImageCleanupStrategy : public QObject
{
    Q_OBJECT
    
public:
    explicit ImageCleanupStrategy(QObject *parent = nullptr);
    ~ImageCleanupStrategy() override = default;
    
    /**
     * @brief Установить менеджер избранного
     */
    void setFavoriteManager(FavoriteManager *favoriteManager);
    
    /**
     * @brief Установить менеджер истории
     */
    void setHistoryManager(HistoryManager *historyManager);
    
    /**
     * @brief Проверить, можно ли удалить изображение
     * @param img Информация об изображении
     * @param checkAge Проверять ли возраст
     * @param maxAge Максимальный возраст в миллисекундах
     * @param currentTime Текущее время в миллисекундах
     * @return true если можно удалить
     */
    bool shouldRemoveImage(const ImageInfo &img, 
                          bool checkAge = false, 
                          qint64 maxAge = 0, 
                          qint64 currentTime = 0) const;
    
    /**
     * @brief Найти изображения для удаления
     * @param images Список всех изображений
     * @param removeCount Количество изображений для удаления
     * @param checkAge Проверять ли возраст
     * @param maxAge Максимальный возраст в миллисекундах
     * @param maxCheck Максимальное количество проверок
     * @return Список индексов изображений для удаления
     */
    QList<int> findImagesToRemove(const QList<ImageInfo> &images,
                                  int removeCount,
                                  bool checkAge = false,
                                  qint64 maxAge = 0,
                                  int maxCheck = -1) const;
    
private:
    QPointer<FavoriteManager> m_favoriteManager;
    QPointer<HistoryManager> m_historyManager;
};

#endif // IMAGECLEANUPSTRATEGY_H

