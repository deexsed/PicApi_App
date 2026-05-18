#ifndef CONSTANTS_H
#define CONSTANTS_H

#include <QtGlobal>

/**
 * @brief Централизованное хранение всех констант приложения
 * 
 * Все магические числа вынесены в этот файл для удобства настройки и поддержки.
 */

namespace Constants {

// ========== Лимиты памяти и изображений ==========

constexpr int MAX_IMAGES_IN_MEMORY = 200;

constexpr qint64 MAX_MEMORY_CACHE_SIZE = 20 * 1024 * 1024;

constexpr int MAX_MEMORY_CACHE_ITEMS = 20;

constexpr int MAX_CACHED_IMAGES = 15;

constexpr double DEFAULT_MEMORY_LIMIT_MB = 512.0;

// ========== Лимиты загрузки и запросов ==========

constexpr int MAX_CONCURRENT_DOWNLOADS = 3;

constexpr int MAX_CONCURRENT_REQUESTS = 10;

constexpr int MAX_PROCESS_PER_CALL = 5;

constexpr int MAX_DOWNLOAD_QUEUE_SIZE = 100;

constexpr qint64 MAX_TEMPORARY_CACHE_SIZE_BYTES = 3LL * 1024 * 1024 * 1024;

constexpr qint64 MAX_TEMPORARY_CACHE_AGE_SECONDS = 24 * 60 * 60;

constexpr double TEMPORARY_CACHE_CLEANUP_THRESHOLD = 0.8;

constexpr qint64 MAX_DISK_CACHE_SIZE_BYTES = 2LL * 1024 * 1024 * 1024;

constexpr double DISK_CACHE_CLEANUP_THRESHOLD = 0.8;

// ========== Размеры изображений ==========

constexpr int MAX_CACHE_IMAGE_SIZE = 1920;

constexpr int THUMBNAIL_SIZE = 512;

constexpr int MAX_PROVIDER_IMAGE_SIZE = 512;

// ========== Качество сжатия изображений ==========

constexpr int JPEG_QUALITY_FULL = 80;

constexpr int WEBP_QUALITY_LOSSLESS = 100;

constexpr int WEBP_QUALITY_LOSSY = 85;

constexpr int PNG_COMPRESSION_LEVEL = 9;

// ========== Блокировки ==========

constexpr int DEADLOCK_TIMEOUT_MS = 5000;

constexpr int DEFAULT_LOCK_TIMEOUT_MS = 5000;

constexpr int DEFAULT_TRY_LOCK_TIMEOUT_MS = 1000;

constexpr int MAX_LOCK_COUNT = 100;

// ========== История и избранное ==========

constexpr int MAX_HISTORY_SIZE = 100;

// ========== Ресурсы и мониторинг ==========

constexpr double MEMORY_WARNING_THRESHOLD = 0.75;

constexpr double MEMORY_CRITICAL_THRESHOLD = 0.90;

constexpr double CPU_WARNING_THRESHOLD = 70.0;

constexpr double CPU_CRITICAL_THRESHOLD = 85.0;

constexpr int CPU_HISTORY_SIZE = 10;

constexpr int CPU_UPDATE_INTERVAL_MS = 100;

// ========== Процентные пороги для очистки ==========

constexpr double IMAGE_CLEANUP_THRESHOLD = 0.8;

constexpr double IMAGE_CLEANUP_TARGET = 0.7;

constexpr double CACHE_CLEANUP_THRESHOLD = 0.9;

constexpr double CACHE_CLEANUP_TARGET = 0.8;

// ========== Значения по умолчанию для API ==========

constexpr int DEFAULT_FETCH_IMAGES_COUNT = 10;

constexpr int DEFAULT_FETCH_PER_API_COUNT = 5;

// ========== Интервалы таймеров (в миллисекундах) ==========

constexpr int MONITOR_INTERVAL_MS = 2000;

constexpr int MONITOR_INTERVAL_AGGRESSIVE_MS = 1000;

constexpr int CLEANUP_INTERVAL_MS = 15000;

constexpr int CLEANUP_INTERVAL_AGGRESSIVE_MS = 5000;

constexpr int PERIODIC_UNLOAD_INTERVAL_MS = 30 * 1000;

constexpr int PERIODIC_UNLOAD_INTERVAL_AGGRESSIVE_MS = 15 * 1000;

constexpr int IMAGE_CLEANUP_INTERVAL_MS = 5 * 60 * 1000;

constexpr int HISTORY_SAVE_META_INTERVAL_MS = 1000;

constexpr int API_DEFERRED_EXECUTION_MS = 10;

// ========== Пороги для агрессивного режима ==========

constexpr double AGGRESSIVE_MEMORY_THRESHOLD = 0.7;

constexpr double AGGRESSIVE_MODE_DISABLE_THRESHOLD = 0.8;

// ========== CPU мониторинг ==========

constexpr int CPU_MIN_INTERVAL_MS = 100;

constexpr int CPU_MAX_INTERVAL_MS = 5000;

// ========== Ограничения и лимиты ==========

constexpr double MIN_MEMORY_LIMIT_MB = 64.0;

constexpr int MAX_CHECK_PER_CLEANUP = 300;

constexpr qint64 MAX_IMAGE_AGE_MS = 24 * 60 * 60 * 1000;

constexpr int DEFAULT_CLEANUP_KEEP_IMAGES = 200;

constexpr int MIN_THREAD_COUNT = 2;

constexpr int MAX_THREAD_COUNT = 8;

// ========== Сжатие и форматирование ==========

constexpr int ZLIB_COMPRESSION_LEVEL = 9;

constexpr int GIF_HEADER_SIZE = 6;

// ========== Приоритеты ==========

constexpr int DEFAULT_LOCK_PRIORITY = 10;

constexpr int IMAGE_LOCK_PRIORITY = 2;

// ========== Значения по умолчанию для настроек ==========

constexpr int DEFAULT_REFRESH_INTERVAL_SEC = 60;

constexpr int DEFAULT_AUTO_SCAN_TAGS_INTERVAL_HOURS = 24;

constexpr int MIN_AUTO_SCAN_TAGS_INTERVAL_HOURS = 6;

constexpr int DEFAULT_SLIDESHOW_INTERVAL_SEC = 5;

// ========== Конвертация единиц ==========

constexpr double PERCENT_MULTIPLIER = 100.0;

constexpr qint64 FILETIME_TO_MS_DIVISOR = 10000;

constexpr double MEMORY_USAGE_ESTIMATE_FACTOR = 2.0;

// ========== User Action Tracker ==========

constexpr int MAX_ACTION_RECORDS = 1000;

constexpr int ACTION_SAVE_INTERVAL_MS = 30 * 1000;  // 30 секунд

constexpr int ACTION_CLEANUP_INTERVAL_MS = 5 * 60 * 1000;  // 5 минут

constexpr int ERROR_REPORT_ACTION_COUNT = 50;

constexpr qint64 HANG_DETECTION_THRESHOLD_MS = 5000;  // 5 секунд

} // namespace Constants

#endif // CONSTANTS_H

