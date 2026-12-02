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
#include <QFutureWatcher>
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
#include <QtConcurrentRun>
#include <atomic>

CacheManager::CacheManager(QObject *parent)
    : ICacheManager(parent)
    , m_memoryCache(Constants::MAX_MEMORY_CACHE_SIZE)
{
    QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir().mkpath(cacheDir);
    m_databasePath = cacheDir + "/cache.db";
    m_fallbackPool.setMaxThreadCount(2);
}

CacheManager::~CacheManager()
{
    if (m_resourceManager)
        m_resourceManager->waitForBackgroundTasks();
    m_fallbackPool.waitForDone();
}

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
            qCCritical(logDatabase).noquote() << QString("Failed to open cache database: %1").arg(m_database.lastError().text());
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
        qCCritical(logDatabase).noquote() << QString("Failed to create images table: %1").arg(query.lastError().text());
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
        qCCritical(logDatabase).noquote() << QString("Failed to create temporary table: %1").arg(query.lastError().text());
        return false;
    }
    
    if (!query.exec("PRAGMA journal_mode=WAL")) {
        qCWarning(logDatabase).noquote() << QString("Failed to enable WAL mode: %1").arg(query.lastError().text());
    }
    
    
    query.exec(QString("CREATE INDEX IF NOT EXISTS idx_images_created ON %1(created_at)").arg(TABLE_IMAGES));
    query.exec(QString("CREATE INDEX IF NOT EXISTS idx_temporary_created ON %1(created_at)").arg(TABLE_TEMPORARY));
    query.exec(QString("CREATE INDEX IF NOT EXISTS idx_images_size ON %1(size)").arg(TABLE_IMAGES));
    query.exec(QString("CREATE INDEX IF NOT EXISTS idx_temporary_size ON %1(size)").arg(TABLE_TEMPORARY));
    
    qCDebug(logDatabase) << "SQLite optimized: WAL mode enabled, indexes created";
    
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
    
    const QByteArray compressed = qCompress(data, compressionLevel);
    
    if (compressed.isEmpty()) {
        qCWarning(logCache) << "Compression failed";
        return data;
    }
    
    if (compressed.size() >= data.size()) {
        return data;
    }
    
    return compressed;
}

namespace {
bool isEncodedImage(const QByteArray &data)
{
    return data.startsWith("GIF87a") || data.startsWith("GIF89a")
        || data.startsWith("\xFF\xD8\xFF") || data.startsWith("\x89PNG")
        || (data.size() >= 12 && data.startsWith("RIFF") && QByteArrayView(data).sliced(8, 4) == "WEBP");
}
}

QByteArray CacheManager::decompressData(const QByteArray &compressedData) const
{
    if (compressedData.size() < 5 || isEncodedImage(compressedData))
        return compressedData;

    const QByteArray decompressed = qUncompress(compressedData);
    
    if (decompressed.isEmpty()) {
        return compressedData;
    }
    
    return decompressed;
}

bool CacheManager::saveToDatabase(const QString &tableName, const QString &imageId, const QByteArray &data)
{
    const Profiler profile([&] { return QString("Save to database: %1/%2").arg(tableName, imageId); });
    
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return false;
    }
    
    if (!isValidTableName(tableName)) {
        qCWarning(logDatabase).noquote() << QString("Invalid table name: %1").arg(tableName);
        return false;
    }
    
    bool isGif = (data.size() > 6 && (data.startsWith("GIF87a") || data.startsWith("GIF89a")));
    QByteArray compressedData;
    {
        const Profiler profile([&] { return QString("Compress data: %1").arg(imageId); });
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
        qCCritical(logDatabase).noquote() << QString("Failed to save to database: %1").arg(query.lastError().text());
        return false;
    }
    
    qCDebug(logDatabase).noquote() << QString("Successfully saved to database: table=%1, id=%2, size=%3 bytes").arg(tableName, imageId).arg(compressedData.size());
    
    return true;
}

bool CacheManager::saveBatchToDatabase(const QList<BatchItem> &items)
{
    const Profiler profile([&] { return QString("Batch save to database: %1 items").arg(items.size()); });
    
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
            qCWarning(logDatabase).noquote() << QString("Invalid table name in batch: %1").arg(item.tableName);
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
        qCCritical(logDatabase).noquote() << QString("Failed to start transaction for batch save: %1").arg(database.lastError().text());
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
            qCCritical(logDatabase).noquote() << QString("Failed to save item in batch: %1").arg(query.lastError().text());
            database.rollback();
            return false;
        }
    }
    
    if (!database.commit()) {
        qCCritical(logDatabase).noquote() << QString("Failed to commit batch transaction: %1").arg(database.lastError().text());
        database.rollback();
        return false;
    }
    
    return true;
}

QByteArray CacheManager::loadFromDatabase(const QString &tableName, const QString &imageId) const
{
    const Profiler profile([&] { return QString("Load from database: %1/%2").arg(tableName, imageId); });
    
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return QByteArray();
    }
    
    if (!isValidTableName(tableName)) {
        qCWarning(logDatabase).noquote() << QString("Invalid table name: %1").arg(tableName);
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
        const Profiler profile([&] { return QString("Decompress data: %1").arg(imageId); });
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
        qCWarning(logDatabase).noquote() << QString("Invalid table name: %1").arg(tableName);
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

bool CacheManager::clearTables(const QStringList &tables)
{
    for (const auto &table : tables) {
        if (!isValidTableName(table))
            return false;
    }

    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database))
        return false;

    QMutexLocker locker(getMutex());
    if (!database.transaction())
        return false;
    QSqlQuery query(database);
    for (const auto &table : tables) {
        if (!query.exec(QStringLiteral("DELETE FROM %1").arg(table))) {
            qCCritical(logDatabase) << "Failed to clear cache table" << table << query.lastError().text();
            database.rollback();
            return false;
        }
    }
    if (!database.commit()) {
        qCCritical(logDatabase) << "Failed to commit cache cleanup:" << database.lastError().text();
        database.rollback();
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
        qCWarning(logDatabase).noquote() << QString("Invalid table name: %1").arg(tableName);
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
        qCWarning(logDatabase).noquote() << QString("Invalid table name: %1").arg(tableName);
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
        m_fallbackPool.start([this, imageId, data]() {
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
    QMutexLocker locker(&m_memoryMutex);
    QByteArray *cached = m_memoryCache.object(imageId);
    if (cached) {
        return *cached;
    }
    return QByteArray();
}

bool CacheManager::isCached(const QString &imageId) const
{
    return isInMemoryCache(imageId)
        || existsInDatabase(TABLE_TEMPORARY, imageId)
        || existsInDatabase(TABLE_IMAGES, imageId);
}

bool CacheManager::isInMemoryCache(const QString &imageId) const
{
    QMutexLocker locker(&m_memoryMutex);
    return m_memoryCache.contains(imageId);
}

bool CacheManager::addToMemoryCache(const QString &imageId, const QByteArray &data)
{
    if (data.isEmpty() || data.size() > Constants::MAX_MEMORY_CACHE_SIZE)
        return false;

    {
        QMutexLocker locker(&m_memoryMutex);
        if (!m_memoryCache.insert(imageId, new QByteArray(data), data.size()))
            return false;
    }
    emit memoryCacheCountChanged();
    emit memoryCacheSizeChanged();
    return true;
}

void CacheManager::removeFromMemoryCache(const QString &imageId)
{
    QMutexLocker locker(&m_memoryMutex);
    const bool removed = m_memoryCache.remove(imageId);
    locker.unlock();
    if (removed) {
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
    
    QMutexLocker locker(&m_memoryMutex);
    
    m_memoryCache.clear();
    
    locker.unlock();
    
    if (m_progressManager) {
        m_progressManager->finishOperation(operationId, true, tr("Memory cache cleared"));
    }
    
    emit memoryCacheCountChanged();
    emit memoryCacheSizeChanged();
    emit cacheCleared();
}

void CacheManager::clearDiskCache()
{
    const QString operationId = "clearDiskCache";
    
    if (m_progressManager) {
        m_progressManager->startOperation(operationId, tr("Clearing disk cache"), 1);
    }
    
    if (m_progressManager) {
        m_progressManager->updateProgress(operationId, 1, tr("Clearing images..."));
    }
    const bool success = clearTables({TABLE_IMAGES});
    
    if (m_progressManager) {
        m_progressManager->finishOperation(operationId, success, success ? tr("Disk cache cleared") : tr("Cache cleanup failed"));
    }
    
    emit diskCacheSizeChanged();
}

void CacheManager::clearAllCache()
{
    emit temporaryGifCacheAboutToBeCleared();
    clearAllCacheImpl();
}

void CacheManager::clearAllCacheImpl()
{
    const QString operationId = "clearAllCache";
    
    if (m_progressManager) {
        m_progressManager->startOperation(operationId, tr("Clearing all cache"), 3);
    }
    
    if (m_progressManager) {
        m_progressManager->updateProgress(operationId, 1, tr("Clearing memory cache..."));
    }
    clearMemoryCache();
    
    if (m_progressManager) {
        m_progressManager->updateProgress(operationId, 2, tr("Clearing disk cache..."));
    }
    const bool rowsCleared = clearTables({TABLE_IMAGES, TABLE_TEMPORARY});
    if (m_progressManager) {
        m_progressManager->updateProgress(operationId, 3, tr("Clearing temporary cache"));
    }
    const bool gifFilesCleared = clearTemporaryGifFiles();
    const bool success = rowsCleared && gifFilesCleared;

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
        m_fallbackPool.start([this]() {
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
        m_fallbackPool.start([this]() {
            clearDiskCache();
        });
    }
}

void CacheManager::clearAllCacheAsync()
{
    queueGifCacheCleanup(true);
}

void CacheManager::queueGifCacheCleanup(bool allCaches)
{
    emit temporaryGifCacheAboutToBeCleared();
    const auto cleanup = [this, allCaches] {
        if (allCaches)
            clearAllCacheImpl();
        else
            clearTemporaryCacheImpl();
    };
    // AnimatedImage retires its QMovie with deleteLater, so let the GUI release the file first.
    QMetaObject::invokeMethod(this, [this, cleanup] {
        if (m_resourceManager)
            m_resourceManager->runInBackground(cleanup);
        else
            m_fallbackPool.start(cleanup);
    }, Qt::QueuedConnection);
}

bool CacheManager::saveToTemporaryCache(const QString &imageId, const QByteArray &data, bool isGif)
{
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return false;
    }
    
    const QByteArray storedData = isEncodedImage(data) ? data : compressData(data, isGif);
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(database);
    query.prepare(QString(
        "INSERT OR REPLACE INTO %1 (id, data, size, is_gif, created_at) VALUES (?, ?, ?, ?, ?)"
    ).arg(TABLE_TEMPORARY));
    
    query.addBindValue(imageId);
    query.addBindValue(storedData);
    query.addBindValue(storedData.size());
    query.addBindValue(isGif ? 1 : 0);
    query.addBindValue(QDateTime::currentSecsSinceEpoch());
    
    if (!query.exec()) {
        qCCritical(logCache).noquote() << QString("Failed to save to temporary cache: %1").arg(query.lastError().text());
            return false;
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
        m_fallbackPool.start([this, imageId, data, isGif]() {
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
        m_fallbackPool.start([this, imageId, callback]() {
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
        m_fallbackPool.start([this, imageId, isGif, callback]() {
            QByteArray data = loadFromTemporaryCache(imageId, isGif);
            QTimer::singleShot(0, const_cast<CacheManager*>(this), [callback, data]() {
                callback(data);
            });
        });
    }
}

QUrl CacheManager::temporaryGifUrl(const QString &imageId)
{
    const auto hash = QCryptographicHash::hash(imageId.toUtf8(), QCryptographicHash::Md5).toHex();
    const QDir directory(QStandardPaths::writableLocation(QStandardPaths::TempLocation));
    return QUrl::fromLocalFile(directory.filePath(QStringLiteral("picapi_%1.gif").arg(QString::fromLatin1(hash))));
}

bool CacheManager::writeTemporaryGif(const QString &imageId, const QByteArray &data)
{
    QSaveFile file(temporaryGifUrl(imageId).toLocalFile());
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
}

QByteArray CacheManager::loadPreviewData(const QString &imageId) const
{
    if (const auto memory = loadFromMemoryCache(imageId); !memory.isEmpty())
        return memory;

    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database))
        return {};

    QSqlQuery query(database);
    query.prepare(QStringLiteral("SELECT data FROM %1 WHERE id = ? AND created_at >= ? AND length(data) > 0 "
                                 "UNION ALL SELECT data FROM %2 WHERE id = ? LIMIT 1")
                  .arg(TABLE_TEMPORARY, TABLE_IMAGES));
    query.addBindValue(imageId);
    query.addBindValue(QDateTime::currentSecsSinceEpoch() - Constants::MAX_TEMPORARY_CACHE_AGE_SECONDS);
    query.addBindValue(imageId);
    if (!query.exec() || !query.next())
        return {};
    return decompressData(query.value(0).toByteArray());
}

QSet<QString> CacheManager::cachedGalleryIds() const
{
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database))
        return {};

    QSqlQuery query(database);
    query.prepare(QStringLiteral("SELECT id FROM %1 WHERE created_at >= ? AND length(data) > 0 "
                                 "UNION ALL SELECT id FROM %2 WHERE length(data) > 0")
                  .arg(TABLE_TEMPORARY, TABLE_IMAGES));
    query.addBindValue(QDateTime::currentSecsSinceEpoch() - Constants::MAX_TEMPORARY_CACHE_AGE_SECONDS);
    QSet<QString> ids;
    if (query.exec()) {
        while (query.next())
            ids.insert(query.value(0).toString());
    }
    return ids;
}

void CacheManager::requestSavedImages(const QStringList &imageIds, const QString &requestId)
{
    auto *watcher = new QFutureWatcher<QStringList>(this);
    connect(watcher, &QFutureWatcher<QStringList>::finished, this, [this, watcher, requestId] {
        const auto ids = watcher->result();
        watcher->deleteLater();
        emit savedImagesReady(requestId, ids);
    });
    watcher->setFuture(QtConcurrent::run([path = m_databasePath, imageIds] {
        QStringList saved;
        if (imageIds.isEmpty() || !QFileInfo::exists(path))
            return saved;
        CacheConnection connection(path);
        QSqlQuery query(connection.database());
        const QStringList placeholders(imageIds.size(), QStringLiteral("?"));
        if (!query.prepare(QStringLiteral("SELECT id FROM %1 WHERE id IN (%2)")
                               .arg(TABLE_IMAGES, placeholders.join(QLatin1Char(',')))))
            return saved;
        for (const auto &id : imageIds)
            query.addBindValue(id);
        if (query.exec()) {
            while (query.next())
                saved.append(query.value(0).toString());
        }
        return saved;
    }));
}

bool CacheManager::requestCacheOverview()
{
    if (m_cacheOverviewPending)
        return false;
    m_cacheOverviewPending = true;
    auto *watcher = new QFutureWatcher<QVariantMap>(this);
    connect(watcher, &QFutureWatcher<QVariantMap>::finished, this, [this, watcher] {
        const auto overview = watcher->result();
        watcher->deleteLater();
        m_cacheOverviewPending = false;
        emit cacheOverviewReady(overview);
    });
    watcher->setFuture(QtConcurrent::run([path = m_databasePath] {
        constexpr double bytesPerMiB = 1024.0 * 1024.0;
        QVariantMap overview{
            {QStringLiteral("savedCount"), 0},
            {QStringLiteral("savedMiB"), 0.0},
            {QStringLiteral("savedLimitMiB"), Constants::MAX_DISK_CACHE_SIZE_BYTES / bytesPerMiB},
            {QStringLiteral("temporaryCount"), 0},
            {QStringLiteral("temporaryMiB"), 0.0},
            {QStringLiteral("temporaryLimitMiB"), Constants::MAX_TEMPORARY_CACHE_SIZE_BYTES / bytesPerMiB}
        };
        if (!QFileInfo::exists(path))
            return overview;
        CacheConnection connection(path);
        QSqlQuery query(connection.database());
        if (query.exec(QStringLiteral("SELECT COUNT(*), COALESCE(SUM(size), 0) FROM %1 "
                                      "UNION ALL SELECT COUNT(*), COALESCE(SUM(size), 0) FROM %2")
                           .arg(TABLE_IMAGES, TABLE_TEMPORARY))
            && query.next()) {
            overview[QStringLiteral("savedCount")] = query.value(0);
            overview[QStringLiteral("savedMiB")] = query.value(1).toLongLong() / bytesPerMiB;
            if (query.next()) {
                overview[QStringLiteral("temporaryCount")] = query.value(0);
                overview[QStringLiteral("temporaryMiB")] = query.value(1).toLongLong() / bytesPerMiB;
            }
        }
        return overview;
    }));
    return true;
}

QByteArray CacheManager::loadFromTemporaryCache(const QString &imageId, bool isGif) const
{
    return loadTemporaryData(imageId, isGif);
}

QByteArray CacheManager::loadTemporaryData(const QString &imageId, std::optional<bool> isGif) const
{
    CacheConnection connection(m_databasePath);
    auto &database = connection.database();
    if (!ensureSchema(database)) {
        return QByteArray();
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(database);
    QString statement = QString("SELECT data FROM %1 WHERE id = ?").arg(TABLE_TEMPORARY);
    if (isGif.has_value()) {
        statement += QStringLiteral(" AND is_gif = ?");
    }
    query.prepare(statement);
    query.addBindValue(imageId);
    if (isGif.has_value()) {
        query.addBindValue(*isGif ? 1 : 0);
    }
    
    if (!query.exec() || !query.next()) {
        return QByteArray();
    }
    
    QByteArray compressedData = query.value(0).toByteArray();
    if (compressedData.isEmpty()) {
    return QByteArray();
    }
    
    locker.unlock();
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
    emit temporaryGifCacheAboutToBeCleared();
    clearTemporaryCacheImpl();
}

void CacheManager::clearTemporaryCacheImpl()
{
    const QString operationId = "clearTemporaryCache";
    
    if (m_progressManager) {
        m_progressManager->startOperation(operationId, tr("Clearing temporary cache"), 1);
    }
    
    const bool rowsCleared = clearTables({TABLE_TEMPORARY});
    const bool gifFilesCleared = clearTemporaryGifFiles();
    const bool success = rowsCleared && gifFilesCleared;
    if (m_progressManager) {
        m_progressManager->finishOperation(operationId, success, success ? tr("Temporary cache cleared") : tr("Cache cleanup failed"));
    }
}

bool CacheManager::clearTemporaryGifFiles()
{
    bool success = true;
    QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    QDir dir(tempDir);
    QStringList filters;
    filters << "picapi_*.gif";
    QFileInfoList files = dir.entryInfoList(filters, QDir::Files);
    int removedCount = 0;
    for (const QFileInfo &fileInfo : files) {
        if (QFile::remove(fileInfo.absoluteFilePath())) {
            ++removedCount;
        } else if (QFileInfo::exists(fileInfo.absoluteFilePath())) {
            success = false;
        }
    }
    if (removedCount > 0) {
        qCDebug(logCache).noquote() << QString("Removed %1 temporary GIF files").arg(removedCount);
    }

    emit diskCacheSizeChanged();
    emit temporaryCacheSizeChanged();
    emit temporaryCacheCountChanged();
    emit cacheCleared();
    emit temporaryGifCacheCleared();
    return success;
}

void CacheManager::clearTemporaryCacheAsync()
{
    queueGifCacheCleanup(false);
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
    QMutexLocker locker(&m_memoryMutex);
    return m_memoryCache.count();
}

qint64 CacheManager::memoryCacheSize() const
{
    QMutexLocker locker(&m_memoryMutex);
    return m_memoryCache.totalCost();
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
    const Profiler profile([&] { return QString("Cleanup old files: keepImages=%1").arg(keepImages); });
    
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
        qCCritical(logDatabase).noquote() << QString("Failed to start transaction for cleanup: %1").arg(database.lastError().text());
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
        qCCritical(logDatabase).noquote() << QString("Failed to cleanup old images: %1").arg(query.lastError().text());
        success = false;
    }
    
    if (success) {
        if (!database.commit()) {
            qCCritical(logDatabase).noquote() << QString("Failed to commit transaction: %1").arg(database.lastError().text());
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
        m_fallbackPool.start([this, keepImages]() {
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
    
    const QDir tempDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation));
    for (const auto &file : tempDir.entryInfoList({QStringLiteral("picapi_*.gif")}, QDir::Files)) {
        if (file.lastModified().toSecsSinceEpoch() < maxAge)
            QFile::remove(file.absoluteFilePath());
    }

    if (deletedByAge > 0 || deletedBySize > 0) {
        qCDebug(logCache).noquote() << QString("Temporary cache cleanup: removed %1 by age, %2 by size (current: %3 MB)")
                .arg(deletedByAge).arg(deletedBySize).arg(currentSize / (1024.0 * 1024.0), 0, 'f', 2);
        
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
        m_fallbackPool.start([this]() {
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
    
    qCDebug(logCache).noquote() << QString("Disk cache cleanup triggered: %1 MB > threshold %2 MB")
            .arg(currentSize / (1024.0 * 1024.0), 0, 'f', 2)
            .arg(threshold / (1024.0 * 1024.0), 0, 'f', 2);
    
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
        qCDebug(logCache).noquote() << QString("Disk cache cleanup: removed %1 old images").arg(deletedCount);
        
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
        m_fallbackPool.start([this]() {
            enforceDiskCacheLimits();
        });
    }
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
