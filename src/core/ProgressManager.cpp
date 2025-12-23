#include "ProgressManager.h"
#include "../core/Logger.h"
#include <QMutexLocker>
#include <QTimer>
#include <algorithm>

ProgressManager::ProgressManager(QObject *parent)
    : QObject(parent)
    , m_currentProgress(0.0)
    , m_isActive(false)
{
}

void ProgressManager::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
}

void ProgressManager::startOperation(const QString &operationId, const QString &operationName, int totalSteps)
{
    if (operationId.isEmpty() || operationName.isEmpty()) {
        LOG_WARNING(Logger::CATEGORY_GENERAL, "ProgressManager: Invalid operation parameters");
        return;
    }
    
    QMutexLocker locker(getMutex());
    
    OperationInfo info;
    info.operationId = operationId;
    info.operationName = operationName;
    info.totalSteps = totalSteps;
    info.currentStep = 0;
    info.progressPercent = 0.0;
    info.statusText = operationName;
    info.isActive = true;
    
    m_operations[operationId] = info;
    
    // Если это первая активная операция, сделать её текущей
    if (m_currentOperationId.isEmpty()) {
        m_currentOperationId = operationId;
        m_currentProgress = 0.0;
        m_isActive = true;
        m_statusText = operationName;
        
        locker.unlock();
        
        emit currentOperationChanged();
        emit progressChanged();
        emit isActiveChanged();
        emit statusTextChanged();
        emit operationStarted(operationId, operationName);
    } else {
        locker.unlock();
        emit operationStarted(operationId, operationName);
    }
    
    LOG_DEBUG(Logger::CATEGORY_GENERAL, 
        QString("ProgressManager: Started operation '%1' (id: %2, steps: %3)")
            .arg(operationName, operationId).arg(totalSteps));
}

void ProgressManager::updateProgress(const QString &operationId, int currentStep, const QString &statusText)
{
    QMutexLocker locker(getMutex());
    
    if (!m_operations.contains(operationId)) {
        LOG_WARNING(Logger::CATEGORY_GENERAL, 
            QString("ProgressManager: Operation '%1' not found").arg(operationId));
        return;
    }
    
    OperationInfo &info = m_operations[operationId];
    info.currentStep = currentStep;
    
    // Вычислить прогресс в процентах
    if (info.totalSteps > 0) {
        info.progressPercent = (static_cast<double>(currentStep) / static_cast<double>(info.totalSteps)) * 100.0;
        info.progressPercent = qBound(0.0, info.progressPercent, 100.0);
    } else {
        // Неопределенный прогресс - не обновляем процент
    }
    
    if (!statusText.isEmpty()) {
        info.statusText = statusText;
    }
    
    // Если это текущая операция, обновить публичные свойства
    if (operationId == m_currentOperationId) {
        m_currentProgress = info.progressPercent;
        m_statusText = info.statusText;
        
        locker.unlock();
        
        emit progressChanged();
        emit statusTextChanged();
    }
}

void ProgressManager::updateProgressPercent(const QString &operationId, double percent, const QString &statusText)
{
    QMutexLocker locker(getMutex());
    
    if (!m_operations.contains(operationId)) {
        LOG_WARNING(Logger::CATEGORY_GENERAL, 
            QString("ProgressManager: Operation '%1' not found").arg(operationId));
        return;
    }
    
    OperationInfo &info = m_operations[operationId];
    info.progressPercent = qBound(0.0, percent, 100.0);
    
    if (!statusText.isEmpty()) {
        info.statusText = statusText;
    }
    
    // Если это текущая операция, обновить публичные свойства
    if (operationId == m_currentOperationId) {
        m_currentProgress = info.progressPercent;
        m_statusText = info.statusText;
        
        locker.unlock();
        
        emit progressChanged();
        emit statusTextChanged();
    }
}

void ProgressManager::finishOperation(const QString &operationId, bool success, const QString &message)
{
    QMutexLocker locker(getMutex());
    
    if (!m_operations.contains(operationId)) {
        LOG_WARNING(Logger::CATEGORY_GENERAL, 
            QString("ProgressManager: Operation '%1' not found").arg(operationId));
        return;
    }
    
    OperationInfo &info = m_operations[operationId];
    info.isActive = false;
    
    // Если это текущая операция, завершить её
    bool wasCurrent = (operationId == m_currentOperationId);
    
    if (wasCurrent) {
        // Завершить текущую операцию
        info.progressPercent = success ? 100.0 : 0.0;
        m_currentProgress = info.progressPercent;
        if (!message.isEmpty()) {
            m_statusText = message;
        } else {
            m_statusText = success ? tr("%1 completed").arg(info.operationName) : tr("%1 failed").arg(info.operationName);
        }
        
        locker.unlock();
        
        emit progressChanged();
        emit statusTextChanged();
        emit operationFinished(operationId, success, message);
        
        // Найти следующую активную операцию
        locker.relock();
        updateCurrentOperation();
        locker.unlock();
        
        emit currentOperationChanged();
        emit isActiveChanged();
    } else {
        locker.unlock();
        emit operationFinished(operationId, success, message);
    }
    
    // Удалить операцию из списка через небольшую задержку (чтобы UI успел обновиться)
    QTimer::singleShot(1000, this, [this, operationId]() {
        QMutexLocker locker(getMutex());
        m_operations.remove(operationId);
    });
    
    LOG_DEBUG(Logger::CATEGORY_GENERAL, 
        QString("ProgressManager: Finished operation '%1' (success: %2)")
            .arg(operationId).arg(success));
}

void ProgressManager::cancelOperation(const QString &operationId)
{
    finishOperation(operationId, false, tr("Operation cancelled"));
    emit operationCancelled(operationId);
}

QString ProgressManager::currentOperation() const
{
    QMutexLocker locker(getMutex());
    if (m_currentOperationId.isEmpty() || !m_operations.contains(m_currentOperationId)) {
        return QString();
    }
    return m_operations[m_currentOperationId].operationName;
}

double ProgressManager::progress() const
{
    QMutexLocker locker(getMutex());
    return m_currentProgress;
}

bool ProgressManager::isActive() const
{
    QMutexLocker locker(getMutex());
    return m_isActive;
}

QString ProgressManager::statusText() const
{
    QMutexLocker locker(getMutex());
    return m_statusText;
}

QMutex* ProgressManager::getMutex() const
{
    if (m_lockManager) {
        return m_lockManager->getMutex("progress");
    }
    return const_cast<QMutex*>(&m_mutex);
}

void ProgressManager::updateCurrentOperation()
{
    // Найти первую активную операцию
    QString nextOperationId;
    for (auto it = m_operations.begin(); it != m_operations.end(); ++it) {
        if (it.value().isActive) {
            nextOperationId = it.key();
            break;
        }
    }
    
    if (nextOperationId != m_currentOperationId) {
        m_currentOperationId = nextOperationId;
        
        if (m_currentOperationId.isEmpty()) {
            // Нет активных операций
            m_currentProgress = 0.0;
            m_isActive = false;
            m_statusText = QString();
        } else {
            // Обновить данные текущей операции
            const OperationInfo &info = m_operations[m_currentOperationId];
            m_currentProgress = info.progressPercent;
            m_isActive = true;
            m_statusText = info.statusText;
        }
    } else if (m_currentOperationId.isEmpty()) {
        // Нет активных операций
        m_currentProgress = 0.0;
        m_isActive = false;
        m_statusText = QString();
    }
}

