# PicAPI

Десктопное приложение на **Qt 6** для просмотра и сохранения изображений из нескольких публичных anime/waifu API. Единая галерея, фильтры по тегам и источникам, избранное, история, кэш на диске и в памяти.

**Версия:** 1.0.0  
**Организация:** DeeTech (`deetech.app`)

## Возможности

- Загрузка изображений с нескольких API одновременно
- Галерея с бесконечной прокруткой, настраиваемым размером карточек и фильтрами
- Просмотрщик с полноэкранным режимом и сохранением на диск
- Поддержка **GIF** (воспроизведение в сетке и просмотрщике)
- **Избранное** и **история** просмотра
- Фильтрация по тегам, API и NSFW (где API это поддерживает)
- Кастомные API через редактор в настройках (URL, парсинг JSON, аутентификация)
- Тёмная и светлая тема, интерфейс на **русском** и **английском**
- Кэш: SQLite на диске, память для миниатюр, временный кэш для галереи
- Мониторинг RAM/CPU и фоновая очистка при нехватке ресурсов
- Логи и отчёты о сбоях (`UserActionTracker`, `CrashHandler`)

## Встроенные API

| ID | Название | NSFW |
|----|----------|------|
| `waifu.pics` | Waifu.pics | да |
| `nekos.best` | Nekos.best | нет |
| `nekos.api` | Nekos API | да |
| `nekosia` | Nekosia | нет |

Дополнительные источники можно добавить в настройках или расширить реестр в `src/providers/ApiProvider.h`.

## Требования

| Компонент | Версия |
|-----------|--------|
| CMake | ≥ 3.16 |
| C++ | 17 |
| Qt | **6.8+** (модули Quick, QuickControls2, Network, Concurrent, Sql) |
| Компилятор | MSVC 2019+, MinGW с поддержкой C++17, или Clang |

На **Windows** для Aero Snap и мониторинга ресурсов линкуются `dwmapi` и `psapi` (настраивается в `CMakeLists.txt`).

## Сборка

### Windows (рекомендуется Ninja + MSVC)

```powershell
git clone https://github.com/deexsed/PicApi_App.git
cd PicApi_App

# Укажите путь к Qt 6.8+, если cmake его не находит
$env:CMAKE_PREFIX_PATH = "C:\Qt\6.8.0\msvc2022_64"

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Исполняемый файл: `build\picapiApp.exe` (или в подкаталоге, в зависимости от генератора).

### Linux

```bash
git clone https://github.com/deexsed/PicApi_App.git
cd PicApi_App

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/picapiApp
```

Установите пакеты Qt 6 Quick/Sql для вашего дистрибутива, если `find_package(Qt6)` не находит зависимости.

### Qt Creator

1. Откройте `CMakeLists.txt` как проект.
2. Выберите kit с Qt 6.8+.
3. Соберите и запустите цель `picapiApp`.

## Запуск

После сборки запустите `picapiApp`. При первом старте откроется приветственная страница; в настройках включите нужные API и категории, затем загрузите изображения с главного экрана или галереи.

### Данные приложения

| Назначение | Путь (типично) |
|------------|----------------|
| Настройки, избранное, история | `%APPDATA%\DeeTech\PicAPI\` (Windows) |
| Кэш изображений (SQLite) | каталог `Cache` в `QStandardPaths::CacheLocation` |
| Лог | `%APPDATA%\DeeTech\PicAPI\picapi.log` |
| Временные GIF | системная `Temp` (`picapi_*.gif`) |

Точные пути зависят от ОС и значений `organizationName` / `applicationName` в `main.cpp`.

## Структура репозитория

```
PicApi_App/
├── src/                 # C++: core, managers, models, providers, utils
├── qml/                 # UI: страницы, компоненты, темы
├── resources/icons/     # SVG-иконки (Lucide)
├── translations/        # en/ и ru/ с JSON по разделам
├── docs/
│   └── ARCHITECTURE.md  # подробная архитектура и диаграммы
└── CMakeLists.txt
```

Архитектура: **Clean Architecture**, **Service Locator**, разделение `ImageManager` на специализированные компоненты (загрузка, видимость, очередь, метаданные). Подробности - в [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Разработка

### Переводы

Переводы лежат в `translations/<язык>/`. В `meta.json` указаны код и название языка, строки разнесены по разделам: `app.json`, `gallery.json`, `history.json`, `viewer.json`, `settings.json`, `operations.json`.

Строки находятся в объекте `contexts` по контексту Qt и исходному тексту. Для `qsTr()` контекст — имя файла QML без расширения, для `tr()` — имя C++-класса. Добавляйте строки в один и тот же раздел для `en` и `ru`, сохраняя подстановки `%1`, `%2` и т. д. CMake включает JSON в ресурсы приложения. После правки достаточно пересобрать проект. Язык можно переключать в настройках без перезапуска. Для пункта «Авто» приложение выбирает доступный системный язык и использует английский при отсутствии совпадения.

### Стиль QML

Стили только через `themeRef` из `qml/styles/Theme.qml` - без inline-цветов и размеров. См. `.cursor/rules/designrule.mdc`.

### Добавление API

1. Описать провайдер в `ApiProviderRegistry::initializeBuiltInProviders()` (`ApiProvider.h`) или через UI «Кастомный API».
2. При необходимости доработать парсинг в `ApiManager::parseResponse`.
3. Зарегистрировать настройки в `SettingsManager`, если нужны новые ключи.

## Зависимости сторонних ресурсов

- Иконки в `resources/icons/` - [Lucide](https://lucide.dev/) (ISC), см. заголовок в SVG-файлах.

## Лицензия

Лицензия исходного кода репозитория в корне не указана. Уточняйте у правообладателя перед распространением. Контент изображений принадлежит соответствующим API и их авторам; соблюдайте условия использования каждого сервиса.

## Связанные документы

- [Архитектура приложения](docs/ARCHITECTURE.md)
