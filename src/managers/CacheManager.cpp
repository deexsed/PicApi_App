#include "CacheManager.h"
#include "LockManager.h"
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QBuffer>
#include <QMutexLocker>
#include <QDesktopServices>
#include <QUrl>
#include <algorithm>

CacheManager::CacheManager(QObject *parent)
    : QObject(parent)
    , m_memoryCache(MAX_MEMORY_CACHE_ITEMS)
{
    // Инициализировать пути кэша
    m_cacheBaseDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    m_imagesDir = m_cacheBaseDir + "/images";
    m_thumbnailsDir = m_cacheBaseDir + "/thumbnails";
    m_temporaryDir = m_cacheBaseDir + "/temporary";  // Временный кэш для галереи
    
    // Создать директории
    QDir().mkpath(m_imagesDir);
    QDir().mkpath(m_thumbnailsDir);
    QDir().mkpath(m_temporaryDir);
}

CacheManager::~CacheManager() = default;

bool CacheManager::saveToCache(const QString &imageId, const QByteArray &data)
{
    QString path = getCachePath(imageId);
    QDir().mkpath(QFileInfo(path).absolutePath());
    
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    
    qint64 written = file.write(data);
    file.close();
    
    if (written != data.size()) {
        return false;
    }
    
    // Также сохранить миниатюру
    saveThumbnailToCache(imageId, data);
    
    // Обновить статистику
    QMutexLocker locker(getMutex());
    emit diskCacheSizeChanged();
    
    return true;
}

bool CacheManager::saveThumbnailToCache(const QString &imageId, const QByteArray &data)
{
    // Загрузить изображение
    QImage image;
    if (!image.loadFromData(data)) {
        return false;
    }
    
    // Масштабировать до максимума MAX_THUMBNAIL_SIZE, сохраняя пропорции
    if (image.width() > MAX_THUMBNAIL_SIZE || image.height() > MAX_THUMBNAIL_SIZE) {
        image = image.scaled(MAX_THUMBNAIL_SIZE, MAX_THUMBNAIL_SIZE, 
                            Qt::KeepAspectRatio, Qt::FastTransformation);
    }
    
    // Сохранить миниатюру в формате JPEG для экономии места
    QString thumbPath = getThumbnailCachePath(imageId);
    QDir().mkpath(QFileInfo(thumbPath).absolutePath());
    
    QImageWriter writer(thumbPath);
    writer.setFormat("jpg");
    writer.setQuality(85);  // Качество 85% - хороший баланс между размером и качеством
    return writer.write(image);
}

QByteArray CacheManager::loadFromCache(const QString &imageId) const
{
    QString path = getCachePath(imageId);
    QFile file(path);
    
    if (file.open(QIODevice::ReadOnly)) {
        return file.readAll();
    }
    
    return QByteArray();
}

QByteArray CacheManager::loadThumbnailFromCache(const QString &imageId) const
{
    QString path = getThumbnailCachePath(imageId);
    QFile file(path);
    
    if (file.open(QIODevice::ReadOnly)) {
        return file.readAll();
    }
    
    return QByteArray();
}

QByteArray CacheManager::loadFromMemoryCache(const QString &imageId) const
{
    QMutexLocker locker(getMutex());
    QByteArray *cached = m_memoryCache.object(imageId);
    if (cached) {
        return *cached;
    }
    return QByteArray();
}

bool CacheManager::isCached(const QString &imageId) const
{
    // Проверить временный кэш (приоритет) - проверяем оба варианта (GIF и обычный)
    if (isTemporaryCached(imageId, false) || isTemporaryCached(imageId, true)) {
        return true;
    }
    
    // Проверить кэш в памяти
    if (isInMemoryCache(imageId)) {
        return true;
    }
    
    // Проверить кэш на диске
    QString path = getCachePath(imageId);
    return QFile::exists(path);
}

bool CacheManager::isThumbnailCached(const QString &imageId) const
{
    QString path = getThumbnailCachePath(imageId);
    return QFile::exists(path);
}

bool CacheManager::isInMemoryCache(const QString &imageId) const
{
    QMutexLocker locker(getMutex());
    return m_memoryCache.contains(imageId);
}

void CacheManager::addToMemoryCache(const QString &imageId, const QByteArray &data)
{
    QMutexLocker locker(getMutex());
    
    // Проверить размер данных
    qint64 dataSize = calculateDataSize(data);
    
    // Принудительно очистить старые данные, если превышен лимит
    qint64 cleanupThreshold = static_cast<qint64>(MAX_MEMORY_CACHE_SIZE * 0.9);
    if (m_totalMemoryCacheSize + dataSize > cleanupThreshold) {
        enforceMemoryLimits();
    }
    
    // Добавить в кэш
    QByteArray *cachedData = new QByteArray(data);
    m_memoryCache.insert(imageId, cachedData);
    
    // Обновить статистику
    m_memoryCacheSizes[imageId] = dataSize;
    m_totalMemoryCacheSize += dataSize;
    
    emit memoryCacheCountChanged();
    emit memoryCacheSizeChanged();
}

void CacheManager::removeFromMemoryCache(const QString &imageId)
{
    QMutexLocker locker(getMutex());
    
    if (m_memoryCache.contains(imageId)) {
        qint64 size = m_memoryCacheSizes.value(imageId, 0);
        m_memoryCache.remove(imageId);
        m_memoryCacheSizes.remove(imageId);
        m_totalMemoryCacheSize -= size;
        
        emit memoryCacheCountChanged();
        emit memoryCacheSizeChanged();
    }
}

void CacheManager::clearMemoryCache()
{
    QMutexLocker locker(getMutex());
    
    m_memoryCache.clear();
    m_memoryCacheSizes.clear();
    m_totalMemoryCacheSize = 0;
    
    locker.unlock();
    
    emit memoryCacheCountChanged();
    emit memoryCacheSizeChanged();
    emit cacheCleared();
}

void CacheManager::clearDiskCache()
{
    QDir imagesDir(m_imagesDir);
    if (imagesDir.exists()) {
        imagesDir.removeRecursively();
        imagesDir.mkpath(".");
    }
    
    QDir thumbnailsDir(m_thumbnailsDir);
    if (thumbnailsDir.exists()) {
        thumbnailsDir.removeRecursively();
        thumbnailsDir.mkpath(".");
    }
    
    // Временный кэш НЕ очищается здесь (очищается только при выходе)
    
    emit diskCacheSizeChanged();
}

void CacheManager::clearAllCache()
{
    clearMemoryCache();
    clearDiskCache();
}

QString CacheManager::getCachePath(const QString &imageId) const
{
    return QString("%1/%2").arg(m_imagesDir, imageId);
}

QString CacheManager::getThumbnailCachePath(const QString &imageId) const
{
    return QString("%1/%2.jpg").arg(m_thumbnailsDir, imageId);
}

bool CacheManager::saveToTemporaryCache(const QString &imageId, const QByteArray &data, bool isGif)
{
    QString tempPath = getTemporaryCachePath(imageId, isGif);
    QDir().mkpath(QFileInfo(tempPath).absolutePath());
    
    // Для GIF сохраняем оригинальные данные как есть
    if (isGif) {
        QFile file(tempPath);
        if (!file.open(QIODevice::WriteOnly)) {
            return false;
        }
        qint64 written = file.write(data);
        file.close();
        
        bool success = (written == data.size());
        if (success) {
            QMutexLocker locker(getMutex());
            emit diskCacheSizeChanged();
            emit temporaryCacheSizeChanged();
            emit temporaryCacheCountChanged();
        }
        return success;
    }
    
    // Для обычных изображений создаем оптимизированную миниатюру
    QImage image;
    if (!image.loadFromData(data)) {
        return false;
    }
    
    // Масштабировать до максимума MAX_THUMBNAIL_SIZE, сохраняя пропорции
    if (image.width() > MAX_THUMBNAIL_SIZE || image.height() > MAX_THUMBNAIL_SIZE) {
        image = image.scaled(MAX_THUMBNAIL_SIZE, MAX_THUMBNAIL_SIZE, 
                            Qt::KeepAspectRatio, Qt::FastTransformation);
    }
    
    // Сохранить во временный кэш в формате JPEG для экономии места
    QImageWriter writer(tempPath);
    writer.setFormat("jpg");
    writer.setQuality(85);  // Качество 85% - хороший баланс между размером и качеством
    
    bool success = writer.write(image);
    
    if (success) {
        QMutexLocker locker(getMutex());
        emit diskCacheSizeChanged();
        emit temporaryCacheSizeChanged();
        emit temporaryCacheCountChanged();
    }
    
    return success;
}

QByteArray CacheManager::loadFromTemporaryCache(const QString &imageId, bool isGif) const
{
    QString path = getTemporaryCachePath(imageId, isGif);
    QFile file(path);
    
    if (file.open(QIODevice::ReadOnly)) {
        return file.readAll();
    }
    
    return QByteArray();
}

bool CacheManager::isTemporaryCached(const QString &imageId, bool isGif) const
{
    QString path = getTemporaryCachePath(imageId, isGif);
    return QFile::exists(path);
}

void CacheManager::clearTemporaryCache()
{
    QDir tempDir(m_temporaryDir);
    if (tempDir.exists()) {
        tempDir.removeRecursively();
        tempDir.mkpath(".");
    }
    
    emit diskCacheSizeChanged();
    emit temporaryCacheSizeChanged();
    emit temporaryCacheCountChanged();
}

QString CacheManager::getTemporaryCachePath(const QString &imageId, bool isGif) const
{
    if (isGif) {
        return QString("%1/%2.gif").arg(m_temporaryDir, imageId);
    }
    return QString("%1/%2.jpg").arg(m_temporaryDir, imageId);
}

int CacheManager::memoryCacheCount() const
{
    QMutexLocker locker(getMutex());
    return m_memoryCache.count();
}

qint64 CacheManager::memoryCacheSize() const
{
    QMutexLocker locker(getMutex());
    return m_totalMemoryCacheSize;
}

double CacheManager::diskCacheSizeMB() const
{
    QDir imagesDir(m_imagesDir);
    if (!imagesDir.exists()) {
        return 0.0;
    }
    
    qint64 totalSize = 0;
    QFileInfoList files = imagesDir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
    
    for (const QFileInfo &fileInfo : files) {
        totalSize += fileInfo.size();
    }
    
    // Также посчитать миниатюры
    QDir thumbnailsDir(m_thumbnailsDir);
    if (thumbnailsDir.exists()) {
        QFileInfoList thumbFiles = thumbnailsDir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
        for (const QFileInfo &fileInfo : thumbFiles) {
            totalSize += fileInfo.size();
        }
    }
    
    // Конвертировать в мегабайты
    return static_cast<double>(totalSize) / (1024.0 * 1024.0);
}

double CacheManager::temporaryCacheSizeMB() const
{
    QDir tempDir(m_temporaryDir);
    if (!tempDir.exists()) {
        return 0.0;
    }
    
    qint64 totalSize = 0;
    QFileInfoList files = tempDir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
    
    for (const QFileInfo &fileInfo : files) {
        totalSize += fileInfo.size();
    }
    
    // Конвертировать в мегабайты
    return static_cast<double>(totalSize) / (1024.0 * 1024.0);
}

int CacheManager::temporaryCacheCount() const
{
    QDir tempDir(m_temporaryDir);
    if (!tempDir.exists()) {
        return 0;
    }
    
    QFileInfoList files = tempDir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
    return files.size();
}

QString CacheManager::getCacheBasePath() const
{
    return m_cacheBaseDir;
}

QString CacheManager::getTemporaryCacheBasePath() const
{
    return m_temporaryDir;
}

QString CacheManager::getImagesCachePath() const
{
    return m_imagesDir;
}

QString CacheManager::getThumbnailsCachePath() const
{
    return m_thumbnailsDir;
}

void CacheManager::openCacheFolder() const
{
    QUrl url = QUrl::fromLocalFile(m_cacheBaseDir);
    QDesktopServices::openUrl(url);
}

void CacheManager::openTemporaryCacheFolder() const
{
    QUrl url = QUrl::fromLocalFile(m_temporaryDir);
    QDesktopServices::openUrl(url);
}

void CacheManager::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
}

QMutex* CacheManager::getMutex() const
{
    if (m_lockManager) {
        return m_lockManager->getMutex("cache");
    }
    return const_cast<QMutex*>(&m_mutex);
}

void CacheManager::cleanupOldFiles(int keepImages, int keepThumbnails)
{
    // Очистить старые изображения
    QDir imagesDir(m_imagesDir);
    if (imagesDir.exists()) {
        QFileInfoList files = imagesDir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot, 
                                                      QDir::Time | QDir::Reversed);
        int filesToRemove = files.size() - keepImages;
        if (filesToRemove > 0) {
            for (int i = 0; i < filesToRemove && i < files.size(); ++i) {
                QFile::remove(files.at(i).absoluteFilePath());
            }
        }
    }
    
    // Очистить старые миниатюры
    QDir thumbnailsDir(m_thumbnailsDir);
    if (thumbnailsDir.exists()) {
        QFileInfoList thumbFiles = thumbnailsDir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot, 
                                                                QDir::Time | QDir::Reversed);
        int thumbsToRemove = thumbFiles.size() - keepThumbnails;
        if (thumbsToRemove > 0) {
            for (int i = 0; i < thumbsToRemove && i < thumbFiles.size(); ++i) {
                QFile::remove(thumbFiles.at(i).absoluteFilePath());
            }
        }
    }
    
    emit diskCacheSizeChanged();
}

void CacheManager::enforceMemoryLimits()
{
    // Удалить самые старые элементы до достижения целевого размера
    qint64 targetSize = static_cast<qint64>(MAX_MEMORY_CACHE_SIZE * 0.8);
    
    while (m_totalMemoryCacheSize > targetSize && !m_memoryCacheSizes.isEmpty()) {
        // QMap хранит элементы в порядке добавления, берем первый (самый старый)
        QString oldestId = m_memoryCacheSizes.firstKey();
        qint64 size = m_memoryCacheSizes.value(oldestId, 0);
        
        m_memoryCache.remove(oldestId);
        m_memoryCacheSizes.remove(oldestId);
        m_totalMemoryCacheSize -= size;
    }
}

qint64 CacheManager::calculateDataSize(const QByteArray &data) const
{
    return static_cast<qint64>(data.size());
}

