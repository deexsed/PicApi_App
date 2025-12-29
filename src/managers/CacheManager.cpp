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
    
    // Включить WAL режим для лучшей производительности параллельных операций
    // WAL позволяет одновременное чтение и запись, уменьшает блокировки
    if (!query.exec("PRAGMA journal_mode=WAL")) {
        LOG_WARNING(Logger::CATEGORY_DATABASE, 
            QString("Failed to enable WAL mode: %1").arg(query.lastError().text()));
    }
    
    // Настройки для оптимизации производительности и экономии места
    query.exec("PRAGMA synchronous=NORMAL");  // Баланс между безопасностью и скоростью
    query.exec("PRAGMA cache_size=10000");    // Увеличить кэш страниц (~40 МБ)
    query.exec("PRAGMA temp_store=MEMORY");   // Временные таблицы в памяти
    
    // Оптимизация размера страницы для больших BLOB (изображения)
    // Больший размер страницы уменьшает фрагментацию и overhead для больших данных
    query.exec("PRAGMA page_size=65536");     // 64 KB страницы (максимум для SQLite)
    
    // Отключить авто-вакуум для экономии места (будем делать вручную при необходимости)
    query.exec("PRAGMA auto_vacuum=NONE");     // Отключить авто-вакуум
    
    // Оптимизация для работы с большими BLOB
    query.exec("PRAGMA mmap_size=268435456");  // 256 МБ mmap для быстрого доступа к данным
    
    // Создать индексы для оптимизации (не критично, если не удастся)
    query.exec(QString("CREATE INDEX IF NOT EXISTS idx_images_created ON %1(created_at)").arg(TABLE_IMAGES));
    query.exec(QString("CREATE INDEX IF NOT EXISTS idx_temporary_created ON %1(created_at)").arg(TABLE_TEMPORARY));
    // Индекс по size для быстрой очистки больших файлов
    query.exec(QString("CREATE INDEX IF NOT EXISTS idx_images_size ON %1(size)").arg(TABLE_IMAGES));
    query.exec(QString("CREATE INDEX IF NOT EXISTS idx_temporary_size ON %1(size)").arg(TABLE_TEMPORARY));
    
    LOG_DEBUG(Logger::CATEGORY_DATABASE, "SQLite optimized: WAL mode enabled, indexes created");
    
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

QByteArray CacheManager::compressData(const QByteArray &data, bool isGif) const
{
    if (data.isEmpty()) {
        return QByteArray();
    }
    
    // Определить формат изображения для оптимального сжатия
    bool isAlreadyCompressed = false;
    int compressionLevel = Constants::ZLIB_COMPRESSION_LEVEL;
    
    if (isGif) {
        // GIF уже сжат алгоритмом LZW, дополнительное сжатие обычно неэффективно
        // Проверяем, действительно ли это GIF
        if (data.size() > 6 && (data.startsWith("GIF87a") || data.startsWith("GIF89a"))) {
            // Для GIF используем минимальное сжатие или не сжимаем вообще
            // Проверим, эффективно ли сжатие (если сжатый размер больше исходного, не сжимаем)
            QByteArray testCompressed = qCompress(data, 1);  // Минимальное сжатие для проверки
            if (testCompressed.size() >= data.size() * 0.95) {
                // Сжатие неэффективно (< 5% экономии), не сжимаем
                isAlreadyCompressed = true;
            } else {
                compressionLevel = 1;  // Минимальное сжатие для GIF
            }
        }
    } else {
        // Проверить формат для других изображений
        if (data.size() > 2) {
            // JPEG: начинается с FF D8 FF
            if (data.startsWith("\xFF\xD8\xFF")) {
                // JPEG уже сжат, дополнительное сжатие неэффективно
                isAlreadyCompressed = true;
            }
            // PNG: начинается с 89 50 4E 47
            else if (data.startsWith("\x89PNG")) {
                // PNG уже сжат (zlib), но может быть дополнительно сжат
                // Используем стандартный уровень сжатия
                compressionLevel = Constants::ZLIB_COMPRESSION_LEVEL;
            }
            // WebP: начинается с RIFF...WEBP
            else if (data.startsWith("RIFF") && data.mid(8, 4) == "WEBP") {
                // WebP уже сжат, дополнительное сжатие неэффективно
                isAlreadyCompressed = true;
            }
        }
    }
    
    // Если формат уже сжат и сжатие неэффективно, вернуть исходные данные
    if (isAlreadyCompressed) {
        return data;
    }
    
    // Применить сжатие
    QByteArray compressed;
    {
        // Профилирование только для больших данных (чтобы не засорять логи)
        if (data.size() > 100 * 1024) {  // > 100 KB
            PROFILE_OPERATION(QString("Compress large data: %1 KB (level %2)").arg(data.size() / 1024).arg(compressionLevel), Logger::CATEGORY_CACHE);
        }
        compressed = qCompress(data, compressionLevel);
    }
    
    if (compressed.isEmpty()) {
        LOG_WARNING(Logger::CATEGORY_CACHE, "Compression failed");
        return data;  // Вернуть несжатые данные при ошибке
    }
    
    // Если сжатие неэффективно (сжатый размер больше или равен исходному), вернуть исходные данные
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
    
    // Проверить, были ли данные сжаты (qCompress добавляет заголовок)
    // Если данные начинаются с формата изображения, они не были сжаты
    if (compressedData.size() > 6) {
        // GIF: начинается с GIF87a или GIF89a
        if (compressedData.startsWith("GIF87a") || compressedData.startsWith("GIF89a")) {
            return compressedData;  // Данные не были сжаты
        }
        // JPEG: начинается с FF D8 FF
        if (compressedData.startsWith("\xFF\xD8\xFF")) {
            return compressedData;  // Данные не были сжаты
        }
        // PNG: начинается с 89 50 4E 47
        if (compressedData.startsWith("\x89PNG")) {
            return compressedData;  // Данные не были сжаты
        }
        // WebP: начинается с RIFF...WEBP
        if (compressedData.startsWith("RIFF") && compressedData.mid(8, 4) == "WEBP") {
            return compressedData;  // Данные не были сжаты
        }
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
        // Если распаковка не удалась, возможно данные не были сжаты
        // Вернуть исходные данные
        return compressedData;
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
    // Определить тип изображения для оптимального сжатия
    bool isGif = (data.size() > 6 && (data.startsWith("GIF87a") || data.startsWith("GIF89a")));
    QByteArray compressedData;
    {
        PROFILE_OPERATION(QString("Compress data: %1").arg(imageId), Logger::CATEGORY_CACHE);
        compressedData = compressData(data, isGif);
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
        // Определить формат для оптимального сжатия
        bool isGif = (item.data.size() > 6 && (item.data.startsWith("GIF87a") || item.data.startsWith("GIF89a")));
        compressedItem.data = compressData(item.data, isGif);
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
        
        emit diskCacheSizeChanged();
        enforceDiskCacheLimitsAsync();  // Автоочистка при превышении лимита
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
        enforceDiskCacheLimitsAsync();  // Автоочистка при превышении лимита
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
    
    emit diskCacheSizeChanged();
    enforceDiskCacheLimitsAsync();  // Автоочистка при превышении лимита
    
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
        m_progressManager->startOperation(operationId, tr("Clearing disk cache"), 1);
    }
    
    // Очистить таблицу изображений
    if (m_progressManager) {
        m_progressManager->updateProgress(operationId, 1, tr("Clearing images..."));
    }
    clearTable(TABLE_IMAGES);
    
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
    // Использовать переданный параметр isGif для оптимального сжатия
    QByteArray compressedData = compressData(data, isGif);
    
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
        // Оптимизация: кэшируем путь к временной директории
        static QString cachedTempDir;
        if (cachedTempDir.isEmpty()) {
            cachedTempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
        }
        QString tempDir = cachedTempDir;
        
        // Оптимизация: используем более эффективный способ создания безопасного ID
        QByteArray hashBytes = QCryptographicHash::hash(imageId.toUtf8(), QCryptographicHash::Md5);
        QString safeId = QString::fromLatin1(hashBytes.toHex());  // toHex() возвращает ASCII
        QString tempFile = QString("%1/picapi_%2.gif").arg(tempDir, safeId);
        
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
    
    // Проверить лимиты временного кэша после каждого 10-го сохранения
    static int saveCounter = 0;
    if (++saveCounter >= 10) {
        saveCounter = 0;
        enforceTemporaryCacheLimitsAsync();
    }
    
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
    
    // Очистить временные GIF файлы на диске
    QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    QDir dir(tempDir);
    QStringList filters;
    filters << "picapi_*.gif";
    QFileInfoList files = dir.entryInfoList(filters, QDir::Files);
    int removedCount = 0;
    for (const QFileInfo &fileInfo : files) {
        if (QFile::remove(fileInfo.absoluteFilePath())) {
            ++removedCount;
        }
    }
    if (removedCount > 0) {
        LOG_DEBUG(Logger::CATEGORY_CACHE, 
            QString("Removed %1 temporary GIF files").arg(removedCount));
    }
    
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
    
    // Начать отслеживание прогресса
    if (m_progressManager) {
        m_progressManager->startOperation(operationId, tr("Cleaning up old files"), 2);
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
                m_progressManager->updateProgress(operationId, 2, tr("Optimizing database..."));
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

void CacheManager::cleanupOldFilesAsync(int keepImages)
{
    // Выполнить очистку старых файлов в фоновом потоке через ResourceManager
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
    if (!ensureDatabaseInitialized()) {
        return;
    }
    
    QMutexLocker locker(getMutex());
    
    // Получить текущий размер временного кэша
    QSqlQuery sizeQuery(m_database);
    sizeQuery.prepare(QString("SELECT SUM(size) FROM %1").arg(TABLE_TEMPORARY));
    if (!sizeQuery.exec() || !sizeQuery.next()) {
        return;
    }
    
    qint64 currentSize = sizeQuery.value(0).toLongLong();
    qint64 threshold = static_cast<qint64>(Constants::MAX_TEMPORARY_CACHE_SIZE_BYTES * Constants::TEMPORARY_CACHE_CLEANUP_THRESHOLD);
    
    // Проверить, нужна ли очистка по размеру
    bool needsSizeCleanup = currentSize > threshold;
    
    // Удалить записи старше 24 часов
    qint64 maxAge = QDateTime::currentSecsSinceEpoch() - Constants::MAX_TEMPORARY_CACHE_AGE_SECONDS;
    QSqlQuery ageQuery(m_database);
    ageQuery.prepare(QString("DELETE FROM %1 WHERE created_at < ?").arg(TABLE_TEMPORARY));
    ageQuery.addBindValue(maxAge);
    
    int deletedByAge = 0;
    if (ageQuery.exec()) {
        deletedByAge = ageQuery.numRowsAffected();
    }
    
    // Если нужна очистка по размеру, удалить старые записи
    int deletedBySize = 0;
    if (needsSizeCleanup) {
        // Удалять самые старые записи пока не достигнем 70% от лимита
        qint64 targetSize = static_cast<qint64>(Constants::MAX_TEMPORARY_CACHE_SIZE_BYTES * 0.7);
        
        while (currentSize > targetSize) {
            // Удалить самую старую запись
            QSqlQuery deleteQuery(m_database);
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
            
            // Пересчитать размер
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
    if (!ensureDatabaseInitialized()) {
        return;
    }
    
    QMutexLocker locker(getMutex());
    
    // Получить текущий размер постоянного кэша
    QSqlQuery sizeQuery(m_database);
    sizeQuery.prepare(QString("SELECT SUM(size) FROM %1").arg(TABLE_IMAGES));
    if (!sizeQuery.exec() || !sizeQuery.next()) {
        return;
    }
    
    qint64 currentSize = sizeQuery.value(0).toLongLong();
    qint64 threshold = static_cast<qint64>(Constants::MAX_DISK_CACHE_SIZE_BYTES * Constants::DISK_CACHE_CLEANUP_THRESHOLD);
    
    // Проверить, нужна ли очистка
    if (currentSize <= threshold) {
        return;
    }
    
    LOG_INFO(Logger::CATEGORY_CACHE, 
        QString("Disk cache cleanup triggered: %1 MB > threshold %2 MB")
            .arg(currentSize / (1024.0 * 1024.0), 0, 'f', 2)
            .arg(threshold / (1024.0 * 1024.0), 0, 'f', 2));
    
    // Целевой размер - 70% от максимума
    qint64 targetSize = static_cast<qint64>(Constants::MAX_DISK_CACHE_SIZE_BYTES * 0.7);
    int deletedCount = 0;
    
    while (currentSize > targetSize) {
        // Удалить самую старую запись
        QSqlQuery deleteQuery(m_database);
        deleteQuery.prepare(QString(
            "DELETE FROM %1 WHERE id = (SELECT id FROM %1 ORDER BY created_at ASC LIMIT 1)"
        ).arg(TABLE_IMAGES));
        
        if (!deleteQuery.exec() || deleteQuery.numRowsAffected() == 0) {
            break;
        }
        
        ++deletedCount;
        
        // Пересчитать размер каждые 100 удалений для производительности
        if (deletedCount % 100 == 0) {
            sizeQuery.exec();
            if (sizeQuery.next()) {
                currentSize = sizeQuery.value(0).toLongLong();
            } else {
                break;
            }
        } else {
            // Примерно оценить удалённый размер (~500 КБ на изображение)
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
           tableName == TABLE_TEMPORARY;
}
