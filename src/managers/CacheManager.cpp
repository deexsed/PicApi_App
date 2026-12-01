#include "CacheManager.h"
#include "LockManager.h"
#include "ResourceManager.h"
#include "../core/ProgressManager.h"
#include "../core/Logger.h"
#include "../core/Profiler.h"
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QBuffer>
#include <QMutexLocker>
#include <QDesktopServices>
#include <QUrl>
#include <QSqlError>
#include <QSqlQuery>
#include <QDateTime>
#include <algorithm>
#include <QList>
#include <functional>
#include <QTimer>
#include <QCryptographicHash>
#include <atomic>

CacheManager::CacheManager(QObject *parent)
    : ICacheManager(parent)
    , m_memoryCache(Constants::MAX_MEMORY_CACHE_ITEMS)
{
    QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir().mkpath(cacheDir);
    m_databasePath = cacheDir + "/cache.db";
    
}

CacheManager::~CacheManager() = default;

namespace {
class CacheConnection final
{
public:
    explicit CacheConnection(const QString &path)
        : m_name(nextName())
        , m_database(QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_name))
    {
        m_database.setDatabaseName(path);
        if (!m_database.open()) {
            LOG_ERROR(Logger::CATEGORY_DATABASE,
                      QString("Failed to open cache database: %1").arg(m_database.lastError().text()));
        }
    }

    CacheConnection(const CacheConnection &) = delete;
    CacheConnection &operator=(const CacheConnection &) = delete;

    ~CacheConnection()
    {
        m_database.close();
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_name);
    }

    QSqlDatabase &database() { return m_database; }

private:
    static QString nextName()
    {
        static std::atomic<quint64> sequence{0};
        return QStringLiteral("PicAPI-Cache-%1").arg(sequence.fetch_add(1, std::memory_order_relaxed));
    }

    const QString m_name;
    QSqlDatabase m_database;
};
}

bool CacheManager::ensureSchema(QSqlDatabase &database) const
{
    if (!database.isOpen()) {
        return false;
    }

    QMutexLocker locker(&m_schemaMutex);
    if (m_schemaInitialized) {
        return true;
    }

    QSqlQuery query(database);

    QString createImagesTable = QString(
        "CREATE TABLE IF NOT EXISTS %1 ("
        "id TEXT PRIMARY KEY,"
        "data BLOB NOT NULL,"
        "size INTEGER NOT NULL,"
        "created_at INTEGER NOT NULL"
        ")"
    ).arg(TABLE_IMAGES);
    
    if (!query.exec(createImagesTable)) {
        LOG_ERROR(Logger::CATEGORY_DATABASE, 
            QString("Failed to create images table: %1").arg(query.lastError().text()));
        return false;
    }
    
    QString createTemporaryTable = QString(
        "CREATE TABLE IF NOT EXISTS %1 ("
        "id TEXT PRIMARY KEY,"
        "data BLOB NOT NULL,"
        "size INTEGER NOT NULL,"
        "is_gif INTEGER NOT NULL DEFAULT 0,"
        "created_at INTEGER NOT NULL"
        ")"
    ).arg(TABLE_TEMPORARY);
    
    if (!query.exec(createTemporaryTable)) {
        LOG_ERROR(Logger::CATEGORY_DATABASE, 
            QString("Failed to create temporary table: %1").arg(query.lastError().text()));
        return false;
    }
    
    if (!query.exec("PRAGMA journal_mode=WAL")) {
        LOG_WARNING(Logger::CATEGORY_DATABASE, 
            QString("Failed to enable WAL mode: %1").arg(query.lastError().text()));
    }
    
    
    query.exec(QString("CREATE INDEX IF NOT EXISTS idx_images_created ON %1(created_at)").arg(TABLE_IMAGES));
    query.exec(QString("CREATE INDEX IF NOT EXISTS idx_temporary_created ON %1(created_at)").arg(TABLE_TEMPORARY));
    query.exec(QString("CREATE INDEX IF NOT EXISTS idx_images_size ON %1(size)").arg(TABLE_IMAGES));
    query.exec(QString("CREATE INDEX IF NOT EXISTS idx_temporary_size ON %1(size)").arg(TABLE_TEMPORARY));
    
    LOG_DEBUG(Logger::CATEGORY_DATABASE, "SQLite optimized: WAL mode enabled, indexes created");
    
    m_schemaInitialized = true;
    return true;
}

QByteArray CacheManager::compressData(const QByteArray &data, bool isGif) const
{
    if (data.isEmpty()) {
        return QByteArray();
    }
    
    bool isAlreadyCompressed = false;
    int compressionLevel = Constants::ZLIB_COMPRESSION_LEVEL;
    
    if (isGif) {
        if (data.size() > 6 && (data.startsWith("GIF87a") || data.startsWith("GIF89a"))) {
            QByteArray testCompressed = qCompress(data, 1);
            if (testCompressed.size() >= data.size() * 0.95) {
                isAlreadyCompressed = true;
            } else {
                compressionLevel = 1;
            }
        }
    } else {
        if (data.size() > 2) {
            if (data.startsWith("\xFF\xD8\xFF")) {
                isAlreadyCompressed = true;
            }
            else if (data.startsWith("\x89PNG")) {
                compressionLevel = Constants::ZLIB_COMPRESSION_LEVEL;
            }
            else if (data.startsWith("RIFF") && data.mid(8, 4) == "WEBP") {
                isAlreadyCompressed = true;
            }
        }
    }
    
    if (isAlreadyCompressed) {
        return data;
    }
    
    QByteArray compressed;
    {
        if (data.size() > 100 * 1024) {  // > 100 KB
            PROFILE_OPERATION(QString("Compress large data: %1 KB (level %2)").arg(data.size() / 1024).arg(compressionLevel), Logger::CATEGORY_CACHE);
        }
        compressed = qCompress(data, compressionLevel);
    }
    
    if (compressed.isEmpty()) {
        LOG_WARNING(Logger::CATEGORY_CACHE, "Compression failed");
        return data;
    }
    
    if (compressed.size() >= data.size()) {
        return data;
    }
    
    return compressed;
}

QByteArray CacheManager::decompressData(const QByteArray &compressedData) const
{
    if (compressedData.isEmpty()) {
        return QByteArray();
    }
    
    if (compressedData.size() > 6) {
        if (compressedData.startsWith("GIF87a") || compressedData.startsWith("GIF89a")) {
            return compressedData;
        }
        if (compressedData.startsWith("\xFF\xD8\xFF")) {
            return compressedData;
        }
        if (compressedData.startsWith("\x89PNG")) {
            return compressedData;
        }
        if (compressedData.startsWith("RIFF") && compressedData.mid(8, 4) == "WEBP") {
            return compressedData;
        }
    }
    
    QByteArray decompressed;
    {
        if (compressedData.size() > 100 * 1024) {  // > 100 KB
            PROFILE_OPERATION(QString("Decompress large data: %1 KB").arg(compressedData.size() / 1024), Logger::CATEGORY_CACHE);
        }
        decompressed = qUncompress(compressedData);
    }
    
    if (decompressed.isEmpty()) {
        return compressedData;
    }
    
    return decompressed;
}

bool CacheManager::saveToDatabase(const QString &tableName, const QString &imageId, const QByteArray &data)
{
    PROFILE_OPERATION(QString("Save to database: %1/%2").arg(tableName, imageId), Logger::CATEGORY_DATABASE);
    
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return false;
    }
    
    if (!isValidTableName(tableName)) {
        LOG_WARNING(Logger::CATEGORY_DATABASE, 
            QString("Invalid table name: %1").arg(tableName));
        return false;
    }
    
    bool isGif = (data.size() > 6 && (data.startsWith("GIF87a") || data.startsWith("GIF89a")));
    QByteArray compressedData;
    {
        PROFILE_OPERATION(QString("Compress data: %1").arg(imageId), Logger::CATEGORY_CACHE);
        compressedData = compressData(data, isGif);
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(database);
    query.prepare(QString(
        "INSERT OR REPLACE INTO %1 (id, data, size, created_at) VALUES (?, ?, ?, ?)"
    ).arg(tableName));
    
    query.addBindValue(imageId);
    query.addBindValue(compressedData);
    query.addBindValue(compressedData.size());
    query.addBindValue(QDateTime::currentSecsSinceEpoch());
    
    if (!query.exec()) {
        LOG_ERROR(Logger::CATEGORY_DATABASE, 
            QString("Failed to save to database: %1").arg(query.lastError().text()));
        return false;
    }
    
    LOG_DEBUG(Logger::CATEGORY_DATABASE, 
        QString("Successfully saved to database: table=%1, id=%2, size=%3 bytes").arg(tableName, imageId).arg(compressedData.size()));
    
    return true;
}

bool CacheManager::saveBatchToDatabase(const QList<BatchItem> &items)
{
    PROFILE_OPERATION_INFO(QString("Batch save to database: %1 items").arg(items.size()), Logger::CATEGORY_DATABASE);
    
    if (items.isEmpty()) {
        return true;
    }
    
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return false;
    }
    
    for (const BatchItem &item : items) {
        if (!isValidTableName(item.tableName)) {
            LOG_WARNING(Logger::CATEGORY_DATABASE, 
                QString("Invalid table name in batch: %1").arg(item.tableName));
            return false;
        }
    }
    
    QList<BatchItem> compressedItems;
    for (const BatchItem &item : items) {
        BatchItem compressedItem = item;
        bool isGif = (item.data.size() > 6 && (item.data.startsWith("GIF87a") || item.data.startsWith("GIF89a")));
        compressedItem.data = compressData(item.data, isGif);
        compressedItems.append(compressedItem);
    }
    
    QMutexLocker locker(getMutex());
    
    if (!database.transaction()) {
        LOG_ERROR(Logger::CATEGORY_DATABASE, 
            QString("Failed to start transaction for batch save: %1").arg(database.lastError().text()));
        return false;
    }
    
    QSqlQuery query(database);
    qint64 currentTime = QDateTime::currentSecsSinceEpoch();
    
    for (const BatchItem &item : compressedItems) {
        query.prepare(QString(
            "INSERT OR REPLACE INTO %1 (id, data, size, created_at) VALUES (?, ?, ?, ?)"
        ).arg(item.tableName));
        
        query.addBindValue(item.imageId);
        query.addBindValue(item.data);
        query.addBindValue(item.data.size());
        query.addBindValue(currentTime);
        
        if (!query.exec()) {
            LOG_ERROR(Logger::CATEGORY_DATABASE, 
                QString("Failed to save item in batch: %1").arg(query.lastError().text()));
            database.rollback();
            return false;
        }
    }
    
    if (!database.commit()) {
        LOG_ERROR(Logger::CATEGORY_DATABASE, 
            QString("Failed to commit batch transaction: %1").arg(database.lastError().text()));
        database.rollback();
        return false;
    }
    
    return true;
}

QByteArray CacheManager::loadFromDatabase(const QString &tableName, const QString &imageId) const
{
    PROFILE_OPERATION(QString("Load from database: %1/%2").arg(tableName, imageId), Logger::CATEGORY_DATABASE);
    
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return QByteArray();
    }
    
    if (!isValidTableName(tableName)) {
        LOG_WARNING(Logger::CATEGORY_DATABASE, 
            QString("Invalid table name: %1").arg(tableName));
        return QByteArray();
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(database);
    query.prepare(QString("SELECT data FROM %1 WHERE id = ?").arg(tableName));
    query.addBindValue(imageId);
    
    if (!query.exec() || !query.next()) {
        return QByteArray();
    }
    
    QByteArray compressedData = query.value(0).toByteArray();
    locker.unlock();
    
    if (compressedData.isEmpty()) {
        return QByteArray();
    }
    
    QByteArray result;
    {
        PROFILE_OPERATION(QString("Decompress data: %1").arg(imageId), Logger::CATEGORY_CACHE);
        result = decompressData(compressedData);
    }
    return result;
}

bool CacheManager::existsInDatabase(const QString &tableName, const QString &imageId) const
{
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return false;
    }
    
    if (!isValidTableName(tableName)) {
        LOG_WARNING(Logger::CATEGORY_DATABASE, 
            QString("Invalid table name: %1").arg(tableName));
        return false;
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(database);
    query.prepare(QString("SELECT 1 FROM %1 WHERE id = ? LIMIT 1").arg(tableName));
    query.addBindValue(imageId);
    
    if (!query.exec()) {
        return false;
    }
    
    return query.next();
}

bool CacheManager::clearTable(const QString &tableName)
{
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return false;
    }
    
    if (!isValidTableName(tableName)) {
        LOG_WARNING(Logger::CATEGORY_DATABASE, 
            QString("Invalid table name: %1").arg(tableName));
        return false;
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(database);
    if (!query.exec(QString("DELETE FROM %1").arg(tableName))) {
        LOG_ERROR(Logger::CATEGORY_DATABASE, 
            QString("Failed to clear table: %1").arg(query.lastError().text()));
        return false;
    }

    query.exec("VACUUM");
    return true;
}

qint64 CacheManager::getTableSize(const QString &tableName) const
{
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return 0;
    }
    
    if (!isValidTableName(tableName)) {
        LOG_WARNING(Logger::CATEGORY_DATABASE, 
            QString("Invalid table name: %1").arg(tableName));
        return 0;
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(database);
    query.prepare(QString("SELECT SUM(size) FROM %1").arg(tableName));
    
    if (!query.exec() || !query.next()) {
        return 0;
    }
    
    return query.value(0).toLongLong();
}

int CacheManager::getTableCount(const QString &tableName) const
{
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return 0;
    }
    
    if (!isValidTableName(tableName)) {
        LOG_WARNING(Logger::CATEGORY_DATABASE, 
            QString("Invalid table name: %1").arg(tableName));
        return 0;
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(database);
    query.prepare(QString("SELECT COUNT(*) FROM %1").arg(tableName));
    
    if (!query.exec() || !query.next()) {
        return 0;
    }
    
    return query.value(0).toInt();
}

bool CacheManager::saveToCache(const QString &imageId, const QByteArray &data)
{
    QString originalFormat = detectImageFormat(data);
    bool isGif = (originalFormat == "gif");
    
    if (isGif) {
        if (!saveToDatabase(TABLE_IMAGES, imageId, data)) {
            return false;
        }
        
        emit diskCacheSizeChanged();
        enforceDiskCacheLimitsAsync();
        return true;
    }
    
    QImage image;
    if (!image.loadFromData(data)) {
        if (!saveToDatabase(TABLE_IMAGES, imageId, data)) {
            return false;
        }
        
        emit diskCacheSizeChanged();
        enforceDiskCacheLimitsAsync();
        return true;
    }
    
    if (image.width() > Constants::MAX_CACHE_IMAGE_SIZE || image.height() > Constants::MAX_CACHE_IMAGE_SIZE) {
        image = image.scaled(Constants::MAX_CACHE_IMAGE_SIZE, Constants::MAX_CACHE_IMAGE_SIZE, 
                            Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    
    bool hasAlpha = hasAlphaChannel(image);
    QString optimalFormat = chooseOptimalFormat(image, hasAlpha);
    
    if (hasAlpha && (originalFormat == "png" || originalFormat == "webp")) {
        optimalFormat = originalFormat;
    }
    
    QByteArray imageData;
    QBuffer buffer(&imageData);
    buffer.open(QIODevice::WriteOnly);
    
    QImageWriter writer(&buffer, optimalFormat.toUtf8());
    
    if (optimalFormat == "webp") {
        bool hasAlpha = hasAlphaChannel(image);
        if (hasAlpha) {
            writer.setQuality(Constants::WEBP_QUALITY_LOSSLESS);
        } else {
            writer.setQuality(Constants::WEBP_QUALITY_LOSSY);
        }
        writer.setOptimizedWrite(true);
    } else if (optimalFormat == "png") {
        writer.setQuality(Constants::PNG_COMPRESSION_LEVEL * 10);
        writer.setOptimizedWrite(true);
        writer.setCompression(Constants::PNG_COMPRESSION_LEVEL);
    } else if (optimalFormat == "jpg" || optimalFormat == "jpeg") {
        writer.setQuality(Constants::JPEG_QUALITY_FULL);
        writer.setOptimizedWrite(true);
        writer.setProgressiveScanWrite(true);
    }
    
    if (!writer.write(image)) {
        return false;
    }
    
    if (!saveToDatabase(TABLE_IMAGES, imageId, imageData)) {
        return false;
    }
    
    emit diskCacheSizeChanged();
    enforceDiskCacheLimitsAsync();
    
    return true;
}

void CacheManager::saveToCacheAsync(const QString &imageId, const QByteArray &data)
{
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this, imageId, data]() {
            saveToCache(imageId, data);
        });
    } else {
        QThreadPool::globalInstance()->start([this, imageId, data]() {
            saveToCache(imageId, data);
        });
    }
}

QByteArray CacheManager::loadFromCache(const QString &imageId) const
{
    return loadFromDatabase(TABLE_IMAGES, imageId);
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
    if (isTemporaryCached(imageId, false) || isTemporaryCached(imageId, true)) {
        return true;
    }
    
    if (isInMemoryCache(imageId)) {
        return true;
    }
    
    return existsInDatabase(TABLE_IMAGES, imageId);
}

bool CacheManager::isInMemoryCache(const QString &imageId) const
{
    QMutexLocker locker(getMutex());
    return m_memoryCache.contains(imageId);
}

void CacheManager::addToMemoryCache(const QString &imageId, const QByteArray &data)
{
    QMutexLocker locker(getMutex());
    
    qint64 dataSize = calculateDataSize(data);
    
    qint64 cleanupThreshold = static_cast<qint64>(Constants::MAX_MEMORY_CACHE_SIZE * Constants::CACHE_CLEANUP_THRESHOLD);
    if (m_totalMemoryCacheSize + dataSize > cleanupThreshold) {
        enforceMemoryLimits();
    }
    
    QByteArray *cachedData = new QByteArray(data);
    m_memoryCache.insert(imageId, cachedData);
    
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
    const QString operationId = "clearMemoryCache";
    
    if (m_progressManager) {
        m_progressManager->startOperation(operationId, tr("Clearing memory cache"), 1);
    }
    
    QMutexLocker locker(getMutex());
    
    m_memoryCache.clear();
    m_memoryCacheSizes.clear();
    m_totalMemoryCacheSize = 0;
    
    locker.unlock();
    
    if (m_progressManager) {
        m_progressManager->finishOperation(operationId, true, tr("Memory cache cleared"));
    }
    
    emit memoryCacheCountChanged();
    emit memoryCacheSizeChanged();
    emit cacheCleared();
}

bool CacheManager::clearDiskCacheImpl()
{
    const QString operationId = "clearDiskCache";
    
    if (m_progressManager) {
        m_progressManager->startOperation(operationId, tr("Clearing disk cache"), 1);
    }
    
    if (m_progressManager) {
        m_progressManager->updateProgress(operationId, 1, tr("Clearing images..."));
    }
    const bool success = clearTable(TABLE_IMAGES);
    
    if (m_progressManager) {
        m_progressManager->finishOperation(operationId, success, success ? tr("Disk cache cleared") : tr("Cache cleanup failed"));
    }
    
    emit diskCacheSizeChanged();
    return success;
}

void CacheManager::clearDiskCache()
{
    clearDiskCacheImpl();
}

void CacheManager::clearAllCache()
{
    const QString operationId = "clearAllCache";
    
    if (m_progressManager) {
        m_progressManager->startOperation(operationId, tr("Clearing all cache"), 2);
    }
    
    if (m_progressManager) {
        m_progressManager->updateProgress(operationId, 1, tr("Clearing memory cache..."));
    }
    clearMemoryCache();
    
    if (m_progressManager) {
        m_progressManager->updateProgress(operationId, 2, tr("Clearing disk cache..."));
    }
    const bool success = clearDiskCacheImpl();
    
    if (m_progressManager) {
        m_progressManager->finishOperation(operationId, success, success ? tr("All cache cleared") : tr("Cache cleanup failed"));
    }
}

void CacheManager::clearMemoryCacheAsync()
{
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this]() {
            clearMemoryCache();
        });
    } else {
        QThreadPool::globalInstance()->start([this]() {
            clearMemoryCache();
        });
    }
}

void CacheManager::clearDiskCacheAsync()
{
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this]() {
            clearDiskCache();
        });
    } else {
        QThreadPool::globalInstance()->start([this]() {
            clearDiskCache();
        });
    }
}

void CacheManager::clearAllCacheAsync()
{
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this]() {
            clearAllCache();
        });
    } else {
        QThreadPool::globalInstance()->start([this]() {
            clearAllCache();
        });
    }
}

bool CacheManager::saveToTemporaryCache(const QString &imageId, const QByteArray &data, bool isGif)
{
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return false;
    }
    
    QByteArray compressedData = compressData(data, isGif);
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(database);
    query.prepare(QString(
        "INSERT OR REPLACE INTO %1 (id, data, size, is_gif, created_at) VALUES (?, ?, ?, ?, ?)"
    ).arg(TABLE_TEMPORARY));
    
    query.addBindValue(imageId);
    query.addBindValue(compressedData);
    query.addBindValue(compressedData.size());
    query.addBindValue(isGif ? 1 : 0);
    query.addBindValue(QDateTime::currentSecsSinceEpoch());
    
    if (!query.exec()) {
        LOG_ERROR(Logger::CATEGORY_CACHE, 
            QString("Failed to save to temporary cache: %1").arg(query.lastError().text()));
            return false;
        }
    
    if (isGif && !data.isEmpty()) {
        const auto hash = QCryptographicHash::hash(imageId.toUtf8(), QCryptographicHash::Md5).toHex();
        const QDir tempDirectory(QStandardPaths::writableLocation(QStandardPaths::TempLocation));
        const QString path = tempDirectory.filePath(QStringLiteral("picapi_%1.gif").arg(QString::fromLatin1(hash)));
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
            LOG_WARNING(Logger::CATEGORY_CACHE, QString("Failed to write temporary GIF: %1").arg(file.errorString()));
        }
    }

    const bool enforceLimits = ++m_temporarySaveCounter >= 10;
    if (enforceLimits) {
        m_temporarySaveCounter = 0;
    }
    locker.unlock();

    emit diskCacheSizeChanged();
    emit temporaryCacheSizeChanged();
    emit temporaryCacheCountChanged();
    if (enforceLimits) {
        enforceTemporaryCacheLimitsAsync();
    }

    return true;
}
    
void CacheManager::saveToTemporaryCacheAsync(const QString &imageId, const QByteArray &data, bool isGif)
{
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this, imageId, data, isGif]() {
            saveToTemporaryCache(imageId, data, isGif);
        });
    } else {
        QThreadPool::globalInstance()->start([this, imageId, data, isGif]() {
            saveToTemporaryCache(imageId, data, isGif);
        });
    }
}

void CacheManager::loadFromCacheAsync(const QString &imageId, std::function<void(const QByteArray&)> callback) const
{
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this, imageId, callback]() {
            QByteArray data = loadFromCache(imageId);
            QTimer::singleShot(0, const_cast<CacheManager*>(this), [callback, data]() {
                callback(data);
            });
        });
    } else {
        QThreadPool::globalInstance()->start([this, imageId, callback]() {
            QByteArray data = loadFromCache(imageId);
            QTimer::singleShot(0, const_cast<CacheManager*>(this), [callback, data]() {
                callback(data);
            });
        });
    }
}

void CacheManager::loadFromTemporaryCacheAsync(const QString &imageId, bool isGif, std::function<void(const QByteArray&)> callback) const
{
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this, imageId, isGif, callback]() {
            QByteArray data = loadFromTemporaryCache(imageId, isGif);
            QTimer::singleShot(0, const_cast<CacheManager*>(this), [callback, data]() {
                callback(data);
            });
        });
    } else {
        QThreadPool::globalInstance()->start([this, imageId, isGif, callback]() {
            QByteArray data = loadFromTemporaryCache(imageId, isGif);
            QTimer::singleShot(0, const_cast<CacheManager*>(this), [callback, data]() {
                callback(data);
            });
        });
    }
}

QByteArray CacheManager::loadFromTemporaryCache(const QString &imageId, bool isGif) const
{
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return QByteArray();
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(database);
    query.prepare(QString("SELECT data FROM %1 WHERE id = ? AND is_gif = ?").arg(TABLE_TEMPORARY));
    query.addBindValue(imageId);
    query.addBindValue(isGif ? 1 : 0);
    
    if (!query.exec() || !query.next()) {
        return QByteArray();
    }
    
    QByteArray compressedData = query.value(0).toByteArray();
    if (compressedData.isEmpty()) {
    return QByteArray();
    }
    
    return decompressData(compressedData);
}

bool CacheManager::isTemporaryCached(const QString &imageId, bool isGif) const
{
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return false;
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(database);
    query.prepare(QString("SELECT 1 FROM %1 WHERE id = ? AND is_gif = ? LIMIT 1").arg(TABLE_TEMPORARY));
    query.addBindValue(imageId);
    query.addBindValue(isGif ? 1 : 0);
    
    if (!query.exec()) {
    return false;
    }
    
    return query.next();
}

void CacheManager::clearTemporaryCache()
{
    const QString operationId = "clearTemporaryCache";
    
    if (m_progressManager) {
        m_progressManager->startOperation(operationId, tr("Clearing temporary cache"), 1);
    }
    
    bool success = clearTable(TABLE_TEMPORARY);
    
    QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    QDir dir(tempDir);
    QStringList filters;
    filters << "picapi_*.gif";
    QFileInfoList files = dir.entryInfoList(filters, QDir::Files);
    int removedCount = 0;
    for (const QFileInfo &fileInfo : files) {
        if (QFile::remove(fileInfo.absoluteFilePath())) {
            ++removedCount;
        } else {
            success = false;
        }
    }
    if (removedCount > 0) {
        LOG_DEBUG(Logger::CATEGORY_CACHE, 
            QString("Removed %1 temporary GIF files").arg(removedCount));
    }
    
    if (m_progressManager) {
        m_progressManager->finishOperation(operationId, success, success ? tr("Temporary cache cleared") : tr("Cache cleanup failed"));
    }
    
    emit diskCacheSizeChanged();
    emit temporaryCacheSizeChanged();
    emit temporaryCacheCountChanged();
}

void CacheManager::clearTemporaryCacheAsync()
{
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this]() {
            clearTemporaryCache();
        });
    } else {
        QThreadPool::globalInstance()->start([this]() {
            clearTemporaryCache();
        });
    }
}

QString CacheManager::getCachePath(const QString &imageId) const
{
    return QString("cached://%1").arg(imageId);
}

QString CacheManager::getTemporaryCachePath(const QString &imageId, bool isGif) const
{
    if (isGif) {
        return QString("cached://temporary/%1.gif").arg(imageId);
    }
    return QString("cached://temporary/%1").arg(imageId);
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

int CacheManager::diskCacheCount() const
{
    return getTableCount(TABLE_IMAGES);
    }
    
double CacheManager::diskCacheSizeMB() const
{
    qint64 imagesSize = getTableSize(TABLE_IMAGES);
    return static_cast<double>(imagesSize) / (1024.0 * 1024.0);
}

double CacheManager::temporaryCacheSizeMB() const
{
    qint64 totalSize = getTableSize(TABLE_TEMPORARY);
    return static_cast<double>(totalSize) / (1024.0 * 1024.0);
}

int CacheManager::temporaryCacheCount() const
{
    return getTableCount(TABLE_TEMPORARY);
}

qint64 CacheManager::getImageSize(const QString &imageId) const
{
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return 0;
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(database);
    query.prepare(QString("SELECT size FROM %1 WHERE id = ?").arg(TABLE_IMAGES));
    query.addBindValue(imageId);
    
    if (!query.exec() || !query.next()) {
        return 0;
    }
    
    return query.value(0).toLongLong();
}

double CacheManager::getImageSizeMB(const QString &imageId) const
{
    qint64 sizeBytes = getImageSize(imageId);
    if (sizeBytes == 0) {
        return 0.0;
    }
    return static_cast<double>(sizeBytes) / (1024.0 * 1024.0);
}

QString CacheManager::getCacheBasePath() const
{
    return QFileInfo(m_databasePath).absolutePath();
}

QString CacheManager::getTemporaryCacheBasePath() const
{
    return QFileInfo(m_databasePath).absolutePath();
}

QString CacheManager::getImagesCachePath() const
{
    return QFileInfo(m_databasePath).absolutePath();
}

void CacheManager::openCacheFolder() const
{
    QUrl url = QUrl::fromLocalFile(getCacheBasePath());
    QDesktopServices::openUrl(url);
}

void CacheManager::openTemporaryCacheFolder() const
{
    QUrl url = QUrl::fromLocalFile(getTemporaryCacheBasePath());
    QDesktopServices::openUrl(url);
}

void CacheManager::setLockManager(LockManager *lockManager)
{
    m_lockManager = lockManager;
}

void CacheManager::setResourceManager(ResourceManager *resourceManager)
{
    m_resourceManager = resourceManager;
}

void CacheManager::setProgressManager(ProgressManager *progressManager)
{
    m_progressManager = progressManager;
}

QMutex* CacheManager::getMutex() const
{
    if (m_lockManager) {
        return m_lockManager->getMutex("cache");
    }
    return const_cast<QMutex*>(&m_mutex);
}

void CacheManager::cleanupOldFiles(int keepImages)
{
    PROFILE_OPERATION_INFO(QString("Cleanup old files: keepImages=%1").arg(keepImages), Logger::CATEGORY_DATABASE);
    
    const QString operationId = "cleanupOldFiles";
    
    if (m_progressManager) {
        m_progressManager->startOperation(operationId, tr("Cleaning up old files"), 2);
    }
    
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        if (m_progressManager) {
            m_progressManager->finishOperation(operationId, false, tr("Database initialization error"));
        }
        return;
    }
    
    QMutexLocker locker(getMutex());
    
    if (!database.transaction()) {
        LOG_ERROR(Logger::CATEGORY_DATABASE, 
            QString("Failed to start transaction for cleanup: %1").arg(database.lastError().text()));
        locker.unlock();
        if (m_progressManager) {
            m_progressManager->finishOperation(operationId, false, tr("Transaction start error"));
        }
        return;
    }
    
    QSqlQuery query(database);
    bool success = true;
    
    if (m_progressManager) {
        locker.unlock();
        m_progressManager->updateProgress(operationId, 1, tr("Removing old images..."));
        locker.relock();
    }
    
    query.prepare(QString(
        "DELETE FROM %1 WHERE id NOT IN ("
        "  SELECT id FROM %1 ORDER BY created_at DESC LIMIT ?"
        ")"
    ).arg(TABLE_IMAGES));
    query.addBindValue(keepImages);
    
    if (!query.exec()) {
        LOG_ERROR(Logger::CATEGORY_DATABASE, 
            QString("Failed to cleanup old images: %1").arg(query.lastError().text()));
        success = false;
    }
    
    if (success) {
        if (!database.commit()) {
            LOG_ERROR(Logger::CATEGORY_DATABASE, 
                QString("Failed to commit transaction: %1").arg(database.lastError().text()));
            database.rollback();
            success = false;
        } else {
            if (m_progressManager) {
                locker.unlock();
                m_progressManager->updateProgress(operationId, 2, tr("Optimizing database..."));
                locker.relock();
            }
    query.exec("VACUUM");
        }
    } else {
        database.rollback();
    }
    
    locker.unlock();
    
    if (m_progressManager) {
        m_progressManager->finishOperation(operationId, success, success ? tr("Old files cleaned up") : tr("Cleanup error"));
    }
    
    emit diskCacheSizeChanged();
}

void CacheManager::cleanupOldFilesAsync(int keepImages)
{
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this, keepImages]() {
            cleanupOldFiles(keepImages);
        });
    } else {
        QThreadPool::globalInstance()->start([this, keepImages]() {
            cleanupOldFiles(keepImages);
        });
    }
}

void CacheManager::enforceTemporaryCacheLimits()
{
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return;
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery sizeQuery(database);
    sizeQuery.prepare(QString("SELECT SUM(size) FROM %1").arg(TABLE_TEMPORARY));
    if (!sizeQuery.exec() || !sizeQuery.next()) {
        return;
    }
    
    qint64 currentSize = sizeQuery.value(0).toLongLong();
    qint64 threshold = static_cast<qint64>(Constants::MAX_TEMPORARY_CACHE_SIZE_BYTES * Constants::TEMPORARY_CACHE_CLEANUP_THRESHOLD);
    
    bool needsSizeCleanup = currentSize > threshold;
    
    qint64 maxAge = QDateTime::currentSecsSinceEpoch() - Constants::MAX_TEMPORARY_CACHE_AGE_SECONDS;
    QSqlQuery ageQuery(database);
    ageQuery.prepare(QString("DELETE FROM %1 WHERE created_at < ?").arg(TABLE_TEMPORARY));
    ageQuery.addBindValue(maxAge);
    
    int deletedByAge = 0;
    if (ageQuery.exec()) {
        deletedByAge = ageQuery.numRowsAffected();
    }
    
    int deletedBySize = 0;
    if (needsSizeCleanup) {
        qint64 targetSize = static_cast<qint64>(Constants::MAX_TEMPORARY_CACHE_SIZE_BYTES * 0.7);
        
        while (currentSize > targetSize) {
            QSqlQuery deleteQuery(database);
            deleteQuery.prepare(QString(
                "DELETE FROM %1 WHERE id = (SELECT id FROM %1 ORDER BY created_at ASC LIMIT 1)"
            ).arg(TABLE_TEMPORARY));
            
            if (!deleteQuery.exec()) {
                break;
            }
            
            if (deleteQuery.numRowsAffected() == 0) {
                break;
            }
            
            ++deletedBySize;
            
            sizeQuery.exec();
            if (sizeQuery.next()) {
                currentSize = sizeQuery.value(0).toLongLong();
            } else {
                break;
            }
        }
    }
    
    locker.unlock();
    
    if (deletedByAge > 0 || deletedBySize > 0) {
        LOG_DEBUG(Logger::CATEGORY_CACHE, 
            QString("Temporary cache cleanup: removed %1 by age, %2 by size (current: %3 MB)")
                .arg(deletedByAge).arg(deletedBySize).arg(currentSize / (1024.0 * 1024.0), 0, 'f', 2));
        
        emit temporaryCacheSizeChanged();
        emit temporaryCacheCountChanged();
    }
}

void CacheManager::enforceTemporaryCacheLimitsAsync()
{
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this]() {
            enforceTemporaryCacheLimits();
        });
    } else {
        QThreadPool::globalInstance()->start([this]() {
            enforceTemporaryCacheLimits();
        });
    }
}

void CacheManager::enforceDiskCacheLimits()
{
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return;
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery sizeQuery(database);
    sizeQuery.prepare(QString("SELECT SUM(size) FROM %1").arg(TABLE_IMAGES));
    if (!sizeQuery.exec() || !sizeQuery.next()) {
        return;
    }
    
    qint64 currentSize = sizeQuery.value(0).toLongLong();
    qint64 threshold = static_cast<qint64>(Constants::MAX_DISK_CACHE_SIZE_BYTES * Constants::DISK_CACHE_CLEANUP_THRESHOLD);
    
    if (currentSize <= threshold) {
        return;
    }
    
    LOG_INFO(Logger::CATEGORY_CACHE, 
        QString("Disk cache cleanup triggered: %1 MB > threshold %2 MB")
            .arg(currentSize / (1024.0 * 1024.0), 0, 'f', 2)
            .arg(threshold / (1024.0 * 1024.0), 0, 'f', 2));
    
    qint64 targetSize = static_cast<qint64>(Constants::MAX_DISK_CACHE_SIZE_BYTES * 0.7);
    int deletedCount = 0;
    
    while (currentSize > targetSize) {
        QSqlQuery deleteQuery(database);
        deleteQuery.prepare(QString(
            "DELETE FROM %1 WHERE id = (SELECT id FROM %1 ORDER BY created_at ASC LIMIT 1)"
        ).arg(TABLE_IMAGES));
        
        if (!deleteQuery.exec() || deleteQuery.numRowsAffected() == 0) {
            break;
        }
        
        ++deletedCount;
        
        if (deletedCount % 100 == 0) {
            sizeQuery.exec();
            if (sizeQuery.next()) {
                currentSize = sizeQuery.value(0).toLongLong();
            } else {
                break;
            }
        } else {
            currentSize -= 500 * 1024;
        }
    }
    
    locker.unlock();
    
    if (deletedCount > 0) {
        LOG_INFO(Logger::CATEGORY_CACHE, 
            QString("Disk cache cleanup: removed %1 old images").arg(deletedCount));
        
        emit diskCacheSizeChanged();
    }
}

void CacheManager::enforceDiskCacheLimitsAsync()
{
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this]() {
            enforceDiskCacheLimits();
        });
    } else {
        QThreadPool::globalInstance()->start([this]() {
            enforceDiskCacheLimits();
        });
    }
}

void CacheManager::enforceMemoryLimits()
{
    qint64 targetSize = static_cast<qint64>(Constants::MAX_MEMORY_CACHE_SIZE * Constants::CACHE_CLEANUP_TARGET);
    
    while (m_totalMemoryCacheSize > targetSize && !m_memoryCacheSizes.isEmpty()) {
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

QString CacheManager::detectImageFormat(const QByteArray &data) const
{
    if (data.size() < 12) {
        return QString();
    }
    
    if (data.startsWith("\x89PNG\r\n\x1a\n")) {
        return "png";
    } else if (data.startsWith("RIFF") && data.mid(8, 4) == "WEBP") {
        return "webp";
    } else if (data.startsWith("\xff\xd8\xff")) {
        return "jpg";
    } else if (data.startsWith("GIF87a") || data.startsWith("GIF89a")) {
        return "gif";
    } else if (data.startsWith("BM")) {
        return "bmp";
    }
    
    QBuffer buffer;
    buffer.setData(data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    QString format = reader.format();
    if (!format.isEmpty()) {
        return format.toLower();
    }
    
    return QString();
}

bool CacheManager::hasAlphaChannel(const QImage &image) const
{
    QImage::Format format = image.format();
    return format == QImage::Format_ARGB32 ||
           format == QImage::Format_ARGB32_Premultiplied ||
           format == QImage::Format_ARGB8565_Premultiplied ||
           format == QImage::Format_ARGB6666_Premultiplied ||
           format == QImage::Format_ARGB8555_Premultiplied ||
           format == QImage::Format_RGBA8888 ||
           format == QImage::Format_RGBA8888_Premultiplied ||
           format == QImage::Format_RGBA64 ||
           format == QImage::Format_RGBA64_Premultiplied ||
           image.hasAlphaChannel();
}

QString CacheManager::chooseOptimalFormat(const QImage &image, bool hasAlpha) const
{
    if (hasAlpha) {
        QList<QByteArray> supportedFormats = QImageWriter::supportedImageFormats();
        if (supportedFormats.contains("webp")) {
            return "webp";
        }
        return "png";
    } else {
        QList<QByteArray> supportedFormats = QImageWriter::supportedImageFormats();
        if (supportedFormats.contains("webp")) {
            return "webp";
        }
        return "jpg";
    }
}

bool CacheManager::isValidTableName(const QString &tableName) const
{
    return tableName == TABLE_IMAGES || 
           tableName == TABLE_TEMPORARY;
}
