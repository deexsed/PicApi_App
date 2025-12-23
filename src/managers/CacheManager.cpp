#include "CacheManager.h"
#include "LockManager.h"
#include "ResourceManager.h"
#include "../core/ProgressManager.h"
#include "../core/Logger.h"
#include "../core/Profiler.h"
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
#include <QSqlError>
#include <QSqlQuery>
#include <QDateTime>
#include <algorithm>
#include <QList>
#include <functional>
#include <QTimer>
#include <QCryptographicHash>

CacheManager::CacheManager(QObject *parent)
    : ICacheManager(parent)
    , m_memoryCache(Constants::MAX_MEMORY_CACHE_ITEMS)
{
    // Инициализировать путь к базе данных
    QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir().mkpath(cacheDir);
    m_databasePath = cacheDir + "/cache.db";
    
    // Ленивая инициализация БД - будет выполнена при первом использовании
}

CacheManager::~CacheManager()
{
    closeDatabase();
}

bool CacheManager::ensureDatabaseInitialized() const
{
    // Двойная проверка блокировки для оптимизации
    if (m_databaseInitialized && m_database.isOpen()) {
        return true;
    }
    
    // Использовать внутренний мьютекс для инициализации, так как LockManager может быть еще не установлен
    QMutexLocker locker(&m_mutex);
    
    // Повторная проверка после блокировки
    if (m_databaseInitialized && m_database.isOpen()) {
        return true;
    }
    
    // Закрыть существующее соединение, если есть
    if (m_database.isOpen()) {
        m_database.close();
    }
    if (!m_connectionName.isEmpty()) {
        QSqlDatabase::removeDatabase(m_connectionName);
        m_connectionName.clear();
    }
    
    // Создать новое соединение с уникальным именем на основе указателя
    m_connectionName = QString("CacheConnection_%1").arg(reinterpret_cast<quintptr>(this), 0, 16);
    m_database = QSqlDatabase::addDatabase("QSQLITE", m_connectionName);
    m_database.setDatabaseName(m_databasePath);
    
    // RAII обертка для автоматического закрытия соединения при ошибках
    DatabaseConnectionGuard guard(m_database, m_connectionName);
    
    if (!guard.open()) {
        LOG_ERROR(Logger::CATEGORY_DATABASE, 
            QString("Failed to open cache database: %1").arg(m_database.lastError().text()));
        guard.setShouldClose(true);  // Закрыть при ошибке
        return false;
    }
    
    // Создать таблицы
    QSqlQuery query(m_database);
    
    // Таблица для постоянного кэша изображений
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
        guard.setShouldClose(true);  // Закрыть при ошибке
        return false;
    }
    
    // Таблица для миниатюр
    QString createThumbnailsTable = QString(
        "CREATE TABLE IF NOT EXISTS %1 ("
        "id TEXT PRIMARY KEY,"
        "data BLOB NOT NULL,"
        "size INTEGER NOT NULL,"
        "created_at INTEGER NOT NULL"
        ")"
    ).arg(TABLE_THUMBNAILS);
    
    if (!query.exec(createThumbnailsTable)) {
        LOG_ERROR(Logger::CATEGORY_DATABASE, 
            QString("Failed to create thumbnails table: %1").arg(query.lastError().text()));
        guard.setShouldClose(true);  // Закрыть при ошибке
        return false;
    }
    
    // Таблица для временного кэша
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
        guard.setShouldClose(true);  // Закрыть при ошибке
        return false;
    }
    
    // Создать индексы для оптимизации (не критично, если не удастся)
    query.exec(QString("CREATE INDEX IF NOT EXISTS idx_images_created ON %1(created_at)").arg(TABLE_IMAGES));
    query.exec(QString("CREATE INDEX IF NOT EXISTS idx_thumbnails_created ON %1(created_at)").arg(TABLE_THUMBNAILS));
    query.exec(QString("CREATE INDEX IF NOT EXISTS idx_temporary_created ON %1(created_at)").arg(TABLE_TEMPORARY));
    
    // Успешная инициализация - не закрывать соединение
    guard.setShouldClose(false);
    m_databaseInitialized = true;
    return true;
}

void CacheManager::closeDatabase()
{
    QMutexLocker locker(getMutex());
    
    // Закрыть соединение, если открыто
    if (m_database.isOpen()) {
        m_database.close();
    }
    
    // Удалить соединение из реестра Qt
    if (!m_connectionName.isEmpty()) {
        // Проверить, что соединение действительно существует перед удалением
        if (QSqlDatabase::contains(m_connectionName)) {
        QSqlDatabase::removeDatabase(m_connectionName);
        }
        m_connectionName.clear();
    }
    
    // Сбросить флаг инициализации
    m_databaseInitialized = false;
}

QByteArray CacheManager::compressData(const QByteArray &data) const
{
    if (data.isEmpty()) {
        return QByteArray();
    }
    
    // Использовать встроенную функцию Qt для сжатия (использует zlib)
    QByteArray compressed;
    {
        // Профилирование только для больших данных (чтобы не засорять логи)
        if (data.size() > 100 * 1024) {  // > 100 KB
            PROFILE_OPERATION(QString("Compress large data: %1 KB").arg(data.size() / 1024), Logger::CATEGORY_CACHE);
        }
        compressed = qCompress(data, Constants::ZLIB_COMPRESSION_LEVEL);
    }
    
    if (compressed.isEmpty()) {
        LOG_WARNING(Logger::CATEGORY_CACHE, "Compression failed");
        return data;  // Вернуть несжатые данные при ошибке
    }
    
    return compressed;
}

QByteArray CacheManager::decompressData(const QByteArray &compressedData) const
{
    if (compressedData.isEmpty()) {
        return QByteArray();
    }
    
    // Использовать встроенную функцию Qt для распаковки (использует zlib)
    QByteArray decompressed;
    {
        // Профилирование только для больших данных
        if (compressedData.size() > 100 * 1024) {  // > 100 KB
            PROFILE_OPERATION(QString("Decompress large data: %1 KB").arg(compressedData.size() / 1024), Logger::CATEGORY_CACHE);
        }
        decompressed = qUncompress(compressedData);
    }
    
    if (decompressed.isEmpty()) {
        LOG_WARNING(Logger::CATEGORY_CACHE, "Decompression failed");
        return QByteArray();
    }
    
    return decompressed;
}

bool CacheManager::saveToDatabase(const QString &tableName, const QString &imageId, const QByteArray &data)
{
    PROFILE_OPERATION(QString("Save to database: %1/%2").arg(tableName, imageId), Logger::CATEGORY_DATABASE);
    
    if (!ensureDatabaseInitialized()) {
        return false;
    }
    
    // Валидация имени таблицы для защиты от SQL Injection
    if (!isValidTableName(tableName)) {
        LOG_WARNING(Logger::CATEGORY_DATABASE, 
            QString("Invalid table name: %1").arg(tableName));
        return false;
    }
    
    // Сжать данные вне блокировки (это может быть долго)
    QByteArray compressedData;
    {
        PROFILE_OPERATION(QString("Compress data: %1").arg(imageId), Logger::CATEGORY_CACHE);
        compressedData = compressData(data);
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(m_database);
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
    
    if (!ensureDatabaseInitialized()) {
        return false;
    }
    
    // Валидация всех имен таблиц перед началом транзакции
    for (const BatchItem &item : items) {
        if (!isValidTableName(item.tableName)) {
            LOG_WARNING(Logger::CATEGORY_DATABASE, 
                QString("Invalid table name in batch: %1").arg(item.tableName));
            return false;
        }
    }
    
    // Сжать все данные вне блокировки (это может быть долго)
    QList<BatchItem> compressedItems;
    for (const BatchItem &item : items) {
        BatchItem compressedItem = item;
        compressedItem.data = compressData(item.data);
        compressedItems.append(compressedItem);
    }
    
    QMutexLocker locker(getMutex());
    
    // Использовать транзакцию для батчинга операций (значительно улучшает производительность)
    if (!m_database.transaction()) {
        LOG_ERROR(Logger::CATEGORY_DATABASE, 
            QString("Failed to start transaction for batch save: %1").arg(m_database.lastError().text()));
        return false;
    }
    
    QSqlQuery query(m_database);
    qint64 currentTime = QDateTime::currentSecsSinceEpoch();
    
    // Выполнить все операции в одной транзакции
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
            m_database.rollback();
            return false;
        }
    }
    
    // Зафиксировать транзакцию
    if (!m_database.commit()) {
        LOG_ERROR(Logger::CATEGORY_DATABASE, 
            QString("Failed to commit batch transaction: %1").arg(m_database.lastError().text()));
        m_database.rollback();
        return false;
    }
    
    return true;
}

QByteArray CacheManager::loadFromDatabase(const QString &tableName, const QString &imageId) const
{
    PROFILE_OPERATION(QString("Load from database: %1/%2").arg(tableName, imageId), Logger::CATEGORY_DATABASE);
    
    if (!ensureDatabaseInitialized()) {
        return QByteArray();
    }
    
    // Валидация имени таблицы для защиты от SQL Injection
    if (!isValidTableName(tableName)) {
        LOG_WARNING(Logger::CATEGORY_DATABASE, 
            QString("Invalid table name: %1").arg(tableName));
        return QByteArray();
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(m_database);
    query.prepare(QString("SELECT data FROM %1 WHERE id = ?").arg(tableName));
    query.addBindValue(imageId);
    
    if (!query.exec() || !query.next()) {
        return QByteArray();
    }
    
    QByteArray compressedData = query.value(0).toByteArray();
    locker.unlock();
    
    // Распаковать данные вне блокировки (это может быть долго)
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
    if (!ensureDatabaseInitialized()) {
        return false;
    }
    
    // Валидация имени таблицы для защиты от SQL Injection
    if (!isValidTableName(tableName)) {
        LOG_WARNING(Logger::CATEGORY_DATABASE, 
            QString("Invalid table name: %1").arg(tableName));
        return false;
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(m_database);
    query.prepare(QString("SELECT 1 FROM %1 WHERE id = ? LIMIT 1").arg(tableName));
    query.addBindValue(imageId);
    
    if (!query.exec()) {
        return false;
    }
    
    return query.next();
}

void CacheManager::clearTable(const QString &tableName)
{
    if (!ensureDatabaseInitialized()) {
        return;
    }
    
    // Валидация имени таблицы для защиты от SQL Injection
    if (!isValidTableName(tableName)) {
        LOG_WARNING(Logger::CATEGORY_DATABASE, 
            QString("Invalid table name: %1").arg(tableName));
        return;
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(m_database);
    if (!query.exec(QString("DELETE FROM %1").arg(tableName))) {
        LOG_ERROR(Logger::CATEGORY_DATABASE, 
            QString("Failed to clear table: %1").arg(query.lastError().text()));
}

    // Оптимизировать базу данных после очистки
    query.exec("VACUUM");
}

qint64 CacheManager::getTableSize(const QString &tableName) const
{
    if (!ensureDatabaseInitialized()) {
        return 0;
    }
    
    // Валидация имени таблицы для защиты от SQL Injection
    if (!isValidTableName(tableName)) {
        LOG_WARNING(Logger::CATEGORY_DATABASE, 
            QString("Invalid table name: %1").arg(tableName));
        return 0;
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(m_database);
    query.prepare(QString("SELECT SUM(size) FROM %1").arg(tableName));
    
    if (!query.exec() || !query.next()) {
        return 0;
    }
    
    return query.value(0).toLongLong();
}

int CacheManager::getTableCount(const QString &tableName) const
{
    if (!ensureDatabaseInitialized()) {
        return 0;
    }
    
    // Валидация имени таблицы для защиты от SQL Injection
    if (!isValidTableName(tableName)) {
        LOG_WARNING(Logger::CATEGORY_DATABASE, 
            QString("Invalid table name: %1").arg(tableName));
        return 0;
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(m_database);
    query.prepare(QString("SELECT COUNT(*) FROM %1").arg(tableName));
    
    if (!query.exec() || !query.next()) {
        return 0;
    }
    
    return query.value(0).toInt();
}

bool CacheManager::saveToCache(const QString &imageId, const QByteArray &data)
{
    // Определить формат исходного изображения
    QString originalFormat = detectImageFormat(data);
    bool isGif = (originalFormat == "gif");
    
    // Для GIF сохраняем как есть (без обработки)
    if (isGif) {
        if (!saveToDatabase(TABLE_IMAGES, imageId, data)) {
            return false;
        }
        
        // Также сохранить миниатюру
        saveThumbnailToCache(imageId, data);
        
        emit diskCacheSizeChanged();
        return true;
    }
    
    // Для остальных изображений: загрузить и оптимизировать
    QImage image;
    if (!image.loadFromData(data)) {
        // Если не удалось загрузить как изображение, сохранить как есть
        if (!saveToDatabase(TABLE_IMAGES, imageId, data)) {
            return false;
        }
        
        emit diskCacheSizeChanged();
        return true;
    }
    
    // Если изображение большое, масштабировать до MAX_CACHE_IMAGE_SIZE
    if (image.width() > Constants::MAX_CACHE_IMAGE_SIZE || image.height() > Constants::MAX_CACHE_IMAGE_SIZE) {
        image = image.scaled(Constants::MAX_CACHE_IMAGE_SIZE, Constants::MAX_CACHE_IMAGE_SIZE, 
                            Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    
    // Определить, есть ли альфа-канал
    bool hasAlpha = hasAlphaChannel(image);
    
    // Выбрать оптимальный формат сохранения
    QString optimalFormat = chooseOptimalFormat(image, hasAlpha);
    
    // Если исходный формат поддерживает альфа-канал и он есть, сохранить в исходном формате
    if (hasAlpha && (originalFormat == "png" || originalFormat == "webp")) {
        optimalFormat = originalFormat;
    }
    
    // Сохранить изображение в выбранном формате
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
    
    // Также сохранить миниатюру
    saveThumbnailToCache(imageId, data);
    
    emit diskCacheSizeChanged();
    
    return true;
}

void CacheManager::saveToCacheAsync(const QString &imageId, const QByteArray &data)
{
    // Выполнить сохранение в фоновом потоке через ResourceManager
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this, imageId, data]() {
            saveToCache(imageId, data);
        });
    } else {
        // Fallback на глобальный пул потоков
        QThreadPool::globalInstance()->start([this, imageId, data]() {
            saveToCache(imageId, data);
        });
    }
}

bool CacheManager::saveThumbnailToCache(const QString &imageId, const QByteArray &data)
{
    // Загрузить изображение
    QImage image;
    if (!image.loadFromData(data)) {
        return false;
    }
    
    // Масштабировать до максимума MAX_THUMBNAIL_SIZE, сохраняя пропорции
    if (image.width() > Constants::MAX_THUMBNAIL_SIZE_CACHE || image.height() > Constants::MAX_THUMBNAIL_SIZE_CACHE) {
        image = image.scaled(Constants::MAX_THUMBNAIL_SIZE_CACHE, Constants::MAX_THUMBNAIL_SIZE_CACHE, 
                            Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    
    // Определить, есть ли альфа-канал
    bool hasAlpha = hasAlphaChannel(image);
    
    // Выбрать оптимальный формат для миниатюры
    QString format = chooseOptimalFormat(image, hasAlpha);
    
    // Для миниатюр предпочитаем WebP или JPEG (меньше размер)
    if (!hasAlpha) {
        QList<QByteArray> supportedFormats = QImageWriter::supportedImageFormats();
        if (supportedFormats.contains("webp")) {
            format = "webp";
        } else {
            format = "jpg";
        }
    } else {
        // Для миниатюр с альфа-каналом используем WebP или PNG
        QList<QByteArray> supportedFormats = QImageWriter::supportedImageFormats();
        if (supportedFormats.contains("webp")) {
            format = "webp";
        } else {
            format = "png";
        }
    }
    
    // Сохранить миниатюру
    QByteArray thumbnailData;
    QBuffer buffer(&thumbnailData);
    buffer.open(QIODevice::WriteOnly);
    
    QImageWriter writer(&buffer, format.toUtf8());
    
    if (format == "webp") {
        bool hasAlpha = hasAlphaChannel(image);
        if (hasAlpha) {
            writer.setQuality(Constants::WEBP_QUALITY_LOSSLESS);
        } else {
            writer.setQuality(Constants::WEBP_QUALITY_LOSSY);
        }
        writer.setOptimizedWrite(true);
    } else if (format == "png") {
        writer.setQuality(Constants::PNG_COMPRESSION_LEVEL * 10);
        writer.setOptimizedWrite(true);
        writer.setCompression(Constants::PNG_COMPRESSION_LEVEL);
    } else if (format == "jpg" || format == "jpeg") {
        writer.setQuality(Constants::JPEG_QUALITY_THUMBNAIL);
        writer.setOptimizedWrite(true);
        writer.setProgressiveScanWrite(true);
    }
    
    if (!writer.write(image)) {
        return false;
    }
    
    return saveToDatabase(TABLE_THUMBNAILS, imageId, thumbnailData);
}

QByteArray CacheManager::loadFromCache(const QString &imageId) const
{
    return loadFromDatabase(TABLE_IMAGES, imageId);
}

QByteArray CacheManager::loadThumbnailFromCache(const QString &imageId) const
{
    return loadFromDatabase(TABLE_THUMBNAILS, imageId);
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
    
    // Проверить кэш в БД
    return existsInDatabase(TABLE_IMAGES, imageId);
}

bool CacheManager::isThumbnailCached(const QString &imageId) const
{
    return existsInDatabase(TABLE_THUMBNAILS, imageId);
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
    qint64 cleanupThreshold = static_cast<qint64>(Constants::MAX_MEMORY_CACHE_SIZE * Constants::CACHE_CLEANUP_THRESHOLD);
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
    const QString operationId = "clearMemoryCache";
    
    // Начать отслеживание прогресса
    if (m_progressManager) {
        m_progressManager->startOperation(operationId, tr("Clearing memory cache"), 1);
    }
    
    QMutexLocker locker(getMutex());
    
    m_memoryCache.clear();
    m_memoryCacheSizes.clear();
    m_totalMemoryCacheSize = 0;
    
    locker.unlock();
    
    // Завершить отслеживание прогресса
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
    
    // Начать отслеживание прогресса
    if (m_progressManager) {
        m_progressManager->startOperation(operationId, tr("Clearing disk cache"), 2);
    }
    
    // Очистить таблицу изображений
    if (m_progressManager) {
        m_progressManager->updateProgress(operationId, 1, tr("Clearing images..."));
    }
    clearTable(TABLE_IMAGES);
    
    // Очистить таблицу миниатюр
    if (m_progressManager) {
        m_progressManager->updateProgress(operationId, 2, tr("Clearing thumbnails..."));
    }
    clearTable(TABLE_THUMBNAILS);
    
    // Завершить отслеживание прогресса
    if (m_progressManager) {
        m_progressManager->finishOperation(operationId, true, tr("Disk cache cleared"));
    }
    
    emit diskCacheSizeChanged();
}

void CacheManager::clearAllCache()
{
    const QString operationId = "clearAllCache";
    
    // Начать отслеживание прогресса
    if (m_progressManager) {
        m_progressManager->startOperation(operationId, tr("Clearing all cache"), 2);
    }
    
    // Очистить кэш в памяти
    if (m_progressManager) {
        m_progressManager->updateProgress(operationId, 1, tr("Clearing memory cache..."));
    }
    clearMemoryCache();
    
    // Очистить дисковый кэш
    if (m_progressManager) {
        m_progressManager->updateProgress(operationId, 2, tr("Clearing disk cache..."));
    }
    clearDiskCache();
    
    // Завершить отслеживание прогресса
    if (m_progressManager) {
        m_progressManager->finishOperation(operationId, true, tr("All cache cleared"));
    }
}

void CacheManager::clearMemoryCacheAsync()
{
    // Выполнить очистку кэша в памяти в фоновом потоке через ResourceManager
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
    // Выполнить очистку дискового кэша в фоновом потоке через ResourceManager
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
    // Выполнить полную очистку кэша в фоновом потоке через ResourceManager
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
    if (!ensureDatabaseInitialized()) {
        return false;
    }
    
    // Сжать данные вне блокировки (это может быть долго)
    QByteArray compressedData = compressData(data);
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(m_database);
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
    
    // Для GIF создать временный файл сразу после сохранения в БД
    // Это нужно для AnimatedImage, который не поддерживает провайдеры
    if (isGif && !data.isEmpty()) {
        locker.unlock(); // Разблокировать перед операциями с файлами
        QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
        QString safeId = QString::fromUtf8(QCryptographicHash::hash(imageId.toUtf8(), QCryptographicHash::Md5).toHex());
        QString tempFile = QString("%1/picapi_%2.gif").arg(tempDir).arg(safeId);
        
        QFile file(tempFile);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(data);
        file.close();
        }
        locker.relock();
    }
        
            emit diskCacheSizeChanged();
            emit temporaryCacheSizeChanged();
            emit temporaryCacheCountChanged();
    
    return true;
    }
    
void CacheManager::saveToTemporaryCacheAsync(const QString &imageId, const QByteArray &data, bool isGif)
{
    // Выполнить сохранение в фоновом потоке через ResourceManager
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

void CacheManager::saveThumbnailToCacheAsync(const QString &imageId, const QByteArray &data)
{
    // Выполнить сохранение миниатюры в фоновом потоке через ResourceManager
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this, imageId, data]() {
            saveThumbnailToCache(imageId, data);
        });
        } else {
        QThreadPool::globalInstance()->start([this, imageId, data]() {
            saveThumbnailToCache(imageId, data);
        });
    }
}

void CacheManager::loadFromCacheAsync(const QString &imageId, std::function<void(const QByteArray&)> callback) const
{
    // Выполнить загрузку в фоновом потоке через ResourceManager
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this, imageId, callback]() {
            QByteArray data = loadFromCache(imageId);
            // Вызвать callback в главном потоке через QTimer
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

void CacheManager::loadThumbnailFromCacheAsync(const QString &imageId, std::function<void(const QByteArray&)> callback) const
{
    // Выполнить загрузку миниатюры в фоновом потоке через ResourceManager
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this, imageId, callback]() {
            QByteArray data = loadThumbnailFromCache(imageId);
            // Вызвать callback в главном потоке
            QTimer::singleShot(0, const_cast<CacheManager*>(this), [callback, data]() {
                callback(data);
            });
        });
    } else {
        QThreadPool::globalInstance()->start([this, imageId, callback]() {
            QByteArray data = loadThumbnailFromCache(imageId);
            QTimer::singleShot(0, const_cast<CacheManager*>(this), [callback, data]() {
                callback(data);
            });
        });
    }
}

void CacheManager::loadFromTemporaryCacheAsync(const QString &imageId, bool isGif, std::function<void(const QByteArray&)> callback) const
{
    // Выполнить загрузку из временного кэша в фоновом потоке через ResourceManager
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this, imageId, isGif, callback]() {
            QByteArray data = loadFromTemporaryCache(imageId, isGif);
            // Вызвать callback в главном потоке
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
    if (!ensureDatabaseInitialized()) {
        return QByteArray();
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(m_database);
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
    
    // Распаковать данные
    return decompressData(compressedData);
}

bool CacheManager::isTemporaryCached(const QString &imageId, bool isGif) const
{
    if (!ensureDatabaseInitialized()) {
        return false;
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(m_database);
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
    
    // Начать отслеживание прогресса
    if (m_progressManager) {
        m_progressManager->startOperation(operationId, tr("Clearing temporary cache"), 1);
    }
    
    clearTable(TABLE_TEMPORARY);
    
    // Завершить отслеживание прогресса
    if (m_progressManager) {
        m_progressManager->finishOperation(operationId, true, tr("Temporary cache cleared"));
    }
    
    emit diskCacheSizeChanged();
    emit temporaryCacheSizeChanged();
    emit temporaryCacheCountChanged();
}

void CacheManager::clearTemporaryCacheAsync()
{
    // Выполнить очистку временного кэша в фоновом потоке через ResourceManager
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
    // Возвращаем специальный URL для использования с ImageProvider
    // Реальный путь к файлу больше не используется
    return QString("cached://%1").arg(imageId);
    }
    
QString CacheManager::getThumbnailCachePath(const QString &imageId) const
{
    // Возвращаем специальный URL для миниатюры
    return QString("cached://thumbnail/%1").arg(imageId);
}

QString CacheManager::getTemporaryCachePath(const QString &imageId, bool isGif) const
{
    // Возвращаем специальный URL для временного кэша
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
    qint64 thumbnailsSize = getTableSize(TABLE_THUMBNAILS);
    qint64 totalSize = imagesSize + thumbnailsSize;
    
    return static_cast<double>(totalSize) / (1024.0 * 1024.0);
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
    if (!ensureDatabaseInitialized()) {
        return 0;
    }
    
    QMutexLocker locker(getMutex());
    
    QSqlQuery query(m_database);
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

QString CacheManager::getThumbnailsCachePath() const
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

void CacheManager::cleanupOldFiles(int keepImages, int keepThumbnails)
{
    PROFILE_OPERATION_INFO(QString("Cleanup old files: keepImages=%1, keepThumbnails=%2").arg(keepImages).arg(keepThumbnails), Logger::CATEGORY_DATABASE);
    
    const QString operationId = "cleanupOldFiles";
    
    // Начать отслеживание прогресса
    if (m_progressManager) {
        m_progressManager->startOperation(operationId, tr("Cleaning up old files"), 3);
    }
    
    if (!ensureDatabaseInitialized()) {
        if (m_progressManager) {
            m_progressManager->finishOperation(operationId, false, tr("Database initialization error"));
        }
        return;
    }
    
    QMutexLocker locker(getMutex());
    
    // Использовать транзакцию для группировки операций (улучшает производительность)
    if (!m_database.transaction()) {
        LOG_ERROR(Logger::CATEGORY_DATABASE, 
            QString("Failed to start transaction for cleanup: %1").arg(m_database.lastError().text()));
        locker.unlock();
        if (m_progressManager) {
            m_progressManager->finishOperation(operationId, false, tr("Transaction start error"));
        }
        return;
    }
    
    QSqlQuery query(m_database);
    bool success = true;
    
    // Удалить старые изображения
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
    
    // Удалить старые миниатюры
    if (m_progressManager) {
        locker.unlock();
        m_progressManager->updateProgress(operationId, 2, tr("Removing old thumbnails..."));
        locker.relock();
    }
    
    query.prepare(QString(
        "DELETE FROM %1 WHERE id NOT IN ("
        "  SELECT id FROM %1 ORDER BY created_at DESC LIMIT ?"
        ")"
    ).arg(TABLE_THUMBNAILS));
    query.addBindValue(keepThumbnails);
    
    if (!query.exec()) {
        LOG_ERROR(Logger::CATEGORY_DATABASE, 
            QString("Failed to cleanup old thumbnails: %1").arg(query.lastError().text()));
        success = false;
            }
    
    // Зафиксировать транзакцию или откатить при ошибке
    if (success) {
        if (!m_database.commit()) {
            LOG_ERROR(Logger::CATEGORY_DATABASE, 
                QString("Failed to commit transaction: %1").arg(m_database.lastError().text()));
            m_database.rollback();
            success = false;
        } else {
            // Оптимизировать базу данных только после успешной транзакции
            if (m_progressManager) {
                locker.unlock();
                m_progressManager->updateProgress(operationId, 3, tr("Optimizing database..."));
                locker.relock();
            }
    query.exec("VACUUM");
        }
    } else {
        m_database.rollback();
    }
    
    locker.unlock();
    
    // Завершить отслеживание прогресса
    if (m_progressManager) {
        m_progressManager->finishOperation(operationId, success, success ? tr("Old files cleaned up") : tr("Cleanup error"));
    }
    
    emit diskCacheSizeChanged();
}

void CacheManager::cleanupOldFilesAsync(int keepImages, int keepThumbnails)
{
    // Выполнить очистку старых файлов в фоновом потоке через ResourceManager
    if (m_resourceManager) {
        m_resourceManager->runInBackground([this, keepImages, keepThumbnails]() {
            cleanupOldFiles(keepImages, keepThumbnails);
        });
    } else {
        QThreadPool::globalInstance()->start([this, keepImages, keepThumbnails]() {
            cleanupOldFiles(keepImages, keepThumbnails);
        });
    }
}

void CacheManager::enforceMemoryLimits()
{
    // Удалить самые старые элементы до достижения целевого размера
    qint64 targetSize = static_cast<qint64>(Constants::MAX_MEMORY_CACHE_SIZE * Constants::CACHE_CLEANUP_TARGET);
    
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

QString CacheManager::detectImageFormat(const QByteArray &data) const
{
    if (data.size() < 12) {
        return QString();
    }
    
    // Проверка по магическим байтам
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
    
    // Попытка определить через QImageReader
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
        // Для изображений с альфа-каналом используем WebP (если поддерживается) или PNG
        QList<QByteArray> supportedFormats = QImageWriter::supportedImageFormats();
        if (supportedFormats.contains("webp")) {
            return "webp";
        }
        return "png";
    } else {
        // Для изображений без альфа-канала используем WebP (если поддерживается) или JPEG
        QList<QByteArray> supportedFormats = QImageWriter::supportedImageFormats();
        if (supportedFormats.contains("webp")) {
            return "webp";
        }
        return "jpg";
    }
}

bool CacheManager::isValidTableName(const QString &tableName) const
{
    // Whitelist разрешенных имен таблиц для защиты от SQL Injection
    // Проверяем, что имя таблицы совпадает с одной из констант
    return tableName == TABLE_IMAGES || 
           tableName == TABLE_THUMBNAILS || 
           tableName == TABLE_TEMPORARY;
}
