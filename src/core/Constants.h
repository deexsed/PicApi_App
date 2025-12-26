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

/// Максимальное количество изображений в памяти (ImageManager)
constexpr int MAX_IMAGES_IN_MEMORY = 200;

/// Максимальный размер кэша в памяти (20 МБ)
constexpr qint64 MAX_MEMORY_CACHE_SIZE = 20 * 1024 * 1024;

/// Максимальное количество элементов в кэше памяти (CacheManager)
constexpr int MAX_MEMORY_CACHE_ITEMS = 20;

/// Максимальное количество кэшированных изображений в ImageProvider
constexpr int MAX_CACHED_IMAGES = 15;

/// Лимит памяти по умолчанию (512 МБ)
constexpr double DEFAULT_MEMORY_LIMIT_MB = 512.0;

// ========== Лимиты загрузки и запросов ==========

/// Максимальное количество параллельных загрузок изображений
constexpr int MAX_CONCURRENT_DOWNLOADS = 3;

/// Максимальное количество параллельных API запросов
constexpr int MAX_CONCURRENT_REQUESTS = 10;

/// Максимум запросов за один вызов (ApiManager)
constexpr int MAX_PROCESS_PER_CALL = 5;

/// Максимальный размер очереди загрузок изображений
constexpr int MAX_DOWNLOAD_QUEUE_SIZE = 100;

/// Максимальный размер временного кэша БД в байтах (3 ГБ)
constexpr qint64 MAX_TEMPORARY_CACHE_SIZE_BYTES = 3LL * 1024 * 1024 * 1024;

/// Максимальный возраст записи во временном кэше (24 часа в секундах)
constexpr qint64 MAX_TEMPORARY_CACHE_AGE_SECONDS = 24 * 60 * 60;

/// Порог для запуска очистки временного кэша (80% от MAX_TEMPORARY_CACHE_SIZE_BYTES)
constexpr double TEMPORARY_CACHE_CLEANUP_THRESHOLD = 0.8;

/// Максимальный размер постоянного дискового кэша в байтах (2 ГБ)
constexpr qint64 MAX_DISK_CACHE_SIZE_BYTES = 2LL * 1024 * 1024 * 1024;

/// Порог для запуска очистки дискового кэша (80% от MAX_DISK_CACHE_SIZE_BYTES)
constexpr double DISK_CACHE_CLEANUP_THRESHOLD = 0.8;

// ========== Размеры изображений ==========

/// Максимальный размер изображения в кэше (в пикселях)
constexpr int MAX_CACHE_IMAGE_SIZE = 1920;

/// Размер миниатюры для галереи (оптимизация памяти)
constexpr int THUMBNAIL_SIZE = 512;

/// Максимальный размер QImage в кэше ImageProvider (в пикселях)
constexpr int MAX_PROVIDER_IMAGE_SIZE = 512;

// ========== Качество сжатия изображений ==========

/// Качество JPEG для полных изображений (0-100)
constexpr int JPEG_QUALITY_FULL = 80;

/// Качество WebP без потерь (0-100)
constexpr int WEBP_QUALITY_LOSSLESS = 100;

/// Качество WebP с потерями (0-100)
constexpr int WEBP_QUALITY_LOSSY = 85;

/// Уровень сжатия PNG (0-9)
constexpr int PNG_COMPRESSION_LEVEL = 9;

// ========== Блокировки ==========

/// Таймаут для обнаружения deadlock (в миллисекундах)
constexpr int DEADLOCK_TIMEOUT_MS = 5000;

/// Таймаут по умолчанию для блокировок (в миллисекундах)
constexpr int DEFAULT_LOCK_TIMEOUT_MS = 5000;

/// Таймаут для tryLock по умолчанию (в миллисекундах)
constexpr int DEFAULT_TRY_LOCK_TIMEOUT_MS = 1000;

/// Максимальное количество одновременных блокировок
constexpr int MAX_LOCK_COUNT = 100;

// ========== История и избранное ==========

/// Максимальный размер истории просмотра
constexpr int MAX_HISTORY_SIZE = 100;

// ========== Ресурсы и мониторинг ==========

/// Порог предупреждения об использовании памяти (75% от лимита)
constexpr double MEMORY_WARNING_THRESHOLD = 0.75;

/// Критический порог использования памяти (90% от лимита)
constexpr double MEMORY_CRITICAL_THRESHOLD = 0.90;

/// Порог предупреждения об использовании CPU (70%)
constexpr double CPU_WARNING_THRESHOLD = 70.0;

/// Критический порог использования CPU (85%)
constexpr double CPU_CRITICAL_THRESHOLD = 85.0;

/// Размер истории CPU для расчета среднего значения
constexpr int CPU_HISTORY_SIZE = 10;

/// Интервал обновления метрик CPU (в миллисекундах)
constexpr int CPU_UPDATE_INTERVAL_MS = 100;

// ========== Процентные пороги для очистки ==========

/// Порог для начала очистки изображений (80% от MAX_IMAGES_IN_MEMORY)
constexpr double IMAGE_CLEANUP_THRESHOLD = 0.8;

/// Целевой размер после очистки изображений (70% от MAX_IMAGES_IN_MEMORY)
constexpr double IMAGE_CLEANUP_TARGET = 0.7;

/// Порог для начала очистки кэша памяти (90% от MAX_MEMORY_CACHE_SIZE)
constexpr double CACHE_CLEANUP_THRESHOLD = 0.9;

/// Целевой размер после очистки кэша памяти (80% от MAX_MEMORY_CACHE_SIZE)
constexpr double CACHE_CLEANUP_TARGET = 0.8;

// ========== Значения по умолчанию для API ==========

/// Количество изображений по умолчанию при запросе
constexpr int DEFAULT_FETCH_IMAGES_COUNT = 10;

/// Количество изображений на API по умолчанию
constexpr int DEFAULT_FETCH_PER_API_COUNT = 5;

// ========== Интервалы таймеров (в миллисекундах) ==========

/// Интервал мониторинга ресурсов в обычном режиме
constexpr int MONITOR_INTERVAL_MS = 2000;

/// Интервал мониторинга ресурсов в агрессивном режиме
constexpr int MONITOR_INTERVAL_AGGRESSIVE_MS = 1000;

/// Интервал автоматической очистки памяти в обычном режиме (15 секунд - более агрессивно)
constexpr int CLEANUP_INTERVAL_MS = 15000;

/// Интервал автоматической очистки памяти в агрессивном режиме (5 секунд)
constexpr int CLEANUP_INTERVAL_AGGRESSIVE_MS = 5000;

/// Интервал периодической выгрузки памяти в обычном режиме (30 секунд - более агрессивно)
constexpr int PERIODIC_UNLOAD_INTERVAL_MS = 30 * 1000;

/// Интервал периодической выгрузки памяти в агрессивном режиме (15 секунд)
constexpr int PERIODIC_UNLOAD_INTERVAL_AGGRESSIVE_MS = 15 * 1000;

/// Интервал очистки изображений в ImageManager
constexpr int IMAGE_CLEANUP_INTERVAL_MS = 5 * 60 * 1000;

/// Интервал сохранения метаданных истории
constexpr int HISTORY_SAVE_META_INTERVAL_MS = 1000;

/// Задержка для отложенного выполнения в ApiManager
constexpr int API_DEFERRED_EXECUTION_MS = 10;

// ========== Пороги для агрессивного режима ==========

/// Порог памяти для агрессивной очистки (70% от лимита)
constexpr double AGGRESSIVE_MEMORY_THRESHOLD = 0.7;

/// Порог памяти для отключения агрессивного режима (80% от лимита)
constexpr double AGGRESSIVE_MODE_DISABLE_THRESHOLD = 0.8;

// ========== CPU мониторинг ==========

/// Минимальный интервал для расчета CPU (в миллисекундах)
constexpr int CPU_MIN_INTERVAL_MS = 100;

/// Максимальный интервал для расчета CPU (в миллисекундах)
constexpr int CPU_MAX_INTERVAL_MS = 5000;

// ========== Ограничения и лимиты ==========

/// Минимальный лимит памяти (64 МБ)
constexpr double MIN_MEMORY_LIMIT_MB = 64.0;

/// Максимальное количество проверок за один вызов очистки
constexpr int MAX_CHECK_PER_CLEANUP = 300;

/// Максимальный возраст изображения для очистки (24 часа в миллисекундах)
constexpr qint64 MAX_IMAGE_AGE_MS = 24 * 60 * 60 * 1000;

/// Количество изображений по умолчанию для cleanupOldFiles
constexpr int DEFAULT_CLEANUP_KEEP_IMAGES = 200;

/// Минимальное количество потоков в пуле
constexpr int MIN_THREAD_COUNT = 2;

/// Максимальное количество потоков в пуле
constexpr int MAX_THREAD_COUNT = 8;

// ========== Сжатие и форматирование ==========

/// Уровень сжатия zlib (0-9, 9 = максимальный)
constexpr int ZLIB_COMPRESSION_LEVEL = 9;

/// Размер GIF заголовка для проверки
constexpr int GIF_HEADER_SIZE = 6;

// ========== Приоритеты ==========

/// Приоритет блокировки по умолчанию
constexpr int DEFAULT_LOCK_PRIORITY = 10;

/// Приоритет блокировки для изображений
constexpr int IMAGE_LOCK_PRIORITY = 2;

// ========== Значения по умолчанию для настроек ==========

/// Интервал обновления по умолчанию (в секундах)
constexpr int DEFAULT_REFRESH_INTERVAL_SEC = 60;

/// Интервал автосканирования тегов по умолчанию (в часах)
constexpr int DEFAULT_AUTO_SCAN_TAGS_INTERVAL_HOURS = 24;

/// Минимальный интервал автосканирования тегов (в часах)
constexpr int MIN_AUTO_SCAN_TAGS_INTERVAL_HOURS = 6;

/// Интервал слайдшоу по умолчанию (в секундах)
constexpr int DEFAULT_SLIDESHOW_INTERVAL_SEC = 5;

// ========== Конвертация единиц ==========

/// Коэффициент для конвертации процентов (100.0)
constexpr double PERCENT_MULTIPLIER = 100.0;

/// Коэффициент для конвертации FILETIME в миллисекунды (10000)
constexpr qint64 FILETIME_TO_MS_DIVISOR = 10000;

/// Коэффициент для оценки использования памяти (умножение на 2.0)
constexpr double MEMORY_USAGE_ESTIMATE_FACTOR = 2.0;

// ========== User Action Tracker ==========

/// Максимальное количество записанных действий (по умолчанию)
constexpr int MAX_ACTION_RECORDS = 1000;

/// Интервал сохранения действий на диск (в миллисекундах)
constexpr int ACTION_SAVE_INTERVAL_MS = 30 * 1000;  // 30 секунд

/// Интервал очистки старых записей (в миллисекундах)
constexpr int ACTION_CLEANUP_INTERVAL_MS = 5 * 60 * 1000;  // 5 минут

/// Количество последних действий для включения в отчет об ошибке
constexpr int ERROR_REPORT_ACTION_COUNT = 50;

/// Максимальная длительность зависания перед записью (в миллисекундах)
constexpr qint64 HANG_DETECTION_THRESHOLD_MS = 5000;  // 5 секунд

} // namespace Constants

#endif // CONSTANTS_H

