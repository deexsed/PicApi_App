#ifndef HISTORYMANAGER_H
#define HISTORYMANAGER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QMutex>
#include <QPointer>
#include <QTimer>
#include "../core/interfaces/IHistoryManager.h"
#include "../core/Constants.h"

class LockManager;
class ResourceManager;
class ImageManager;

/**
 * @brief Менеджер для управления историей просмотра изображений
 * 
 * Отвечает за:
 * - Добавление изображений в историю
 * - Управление размером истории (лимит)
 * - Сохранение/загрузку истории из настроек
 * - Предоставление списка истории
 */
class HistoryManager : public IHistoryManager
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    
public:
    explicit HistoryManager(QObject *parent = nullptr);
    ~HistoryManager() override = default;
    
    // Установить менеджеры
    void setLockManager(LockManager *lockManager);
    void setResourceManager(ResourceManager *resourceManager);
    void setImageManager(ImageManager *imageManager);
    
    // Управление историей
    Q_INVOKABLE void addToHistory(const QString &imageId) override;
    Q_INVOKABLE QStringList getHistoryIds() const override;
    Q_INVOKABLE void clearHistory() override;
    int count() const override;
    
    // Загрузка/сохранение
    void loadHistory();
    void loadHistoryMeta();  // Загрузить метаданные истории и добавить изображения в ImageManager
    void saveHistory();
    
signals:
    void historyChanged();
    void countChanged();
    
private:
    QMutex* getMutex() const;
    
    QPointer<LockManager> m_lockManager;
    QPointer<ResourceManager> m_resourceManager;
    QPointer<ImageManager> m_imageManager;
    QStringList m_history;
    
    void saveHistoryMeta();  // Сохранить метаданные изображений из истории
    QTimer *m_saveMetaTimer;  // Таймер для отложенного сохранения метаданных
    
    // Внутренний мьютекс (fallback если LockManager не установлен)
    mutable QMutex m_mutex;
    mutable QMutex *m_cachedMutex = nullptr;
    
    // Константы вынесены в Constants.h
};

#endif // HISTORYMANAGER_H

