cmake_minimum_required(VERSION 3.16)

project(picapiApp VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Quick QuickControls2 Network Concurrent Sql)

qt_standard_project_setup(REQUIRES 6.8)

# Source files
set(SOURCES
    src/main.cpp
    src/core/CredentialStore.cpp
    src/core/JsonTranslator.cpp
    src/core/ServiceLocator.cpp
    src/core/Logger.cpp
    src/core/Profiler.cpp
    src/core/UserActionTracker.cpp
    src/core/CrashHandler.cpp
    src/core/ProgressManager.cpp
    src/core/NotificationManager.cpp
    src/managers/ApiManager.cpp
    src/managers/ImageManager.cpp
    src/managers/ImageDownloader.cpp
    src/managers/ImageCollection.cpp
    src/managers/ImageCleanupStrategy.cpp
    src/managers/ImageMetadataPersistence.cpp
    src/managers/ImageQueueManager.cpp
    src/managers/SettingsManager.cpp
    src/managers/ResourceManager.cpp
    src/managers/CacheManager.cpp
    src/managers/LockManager.cpp
    src/managers/FavoriteManager.cpp
    src/managers/HistoryManager.cpp
    src/models/ApiModel.cpp
    src/models/ImageModel.cpp
    src/models/TagModel.cpp
    src/providers/ApiProvider.cpp
    src/providers/ImageProvider.cpp
    src/providers/IconProvider.cpp
    src/utils/WindowHelper.cpp
)

set(HEADERS
    src/core/CredentialStore.h
    src/core/JsonTranslator.h
    src/core/ServiceLocator.h
    src/core/Constants.h
    src/core/Logger.h
    src/core/Profiler.h
    src/core/interfaces/ICacheManager.h
    src/core/interfaces/IImageManager.h
    src/core/interfaces/IImageDownloader.h
    src/core/interfaces/ISettingsManager.h
    src/core/interfaces/ILockManager.h
    src/core/interfaces/IResourceManager.h
    src/core/interfaces/IFavoriteManager.h
    src/core/interfaces/IHistoryManager.h
    src/core/interfaces/IUserActionTracker.h
    src/core/UserActionTracker.h
    src/core/CrashHandler.h
    src/core/ProgressManager.h
    src/managers/ApiManager.h
    src/managers/ImageManager.h
    src/managers/ImageDownloader.h
    src/managers/ImageCollection.h
    src/managers/ImageCleanupStrategy.h
    src/managers/ImageMetadataPersistence.h
    src/managers/ImageQueueManager.h
    src/managers/SettingsManager.h
    src/managers/ResourceManager.h
    src/managers/CacheManager.h
    src/managers/LockManager.h
    src/managers/FavoriteManager.h
    src/managers/HistoryManager.h
    src/models/ApiModel.h
    src/models/ImageModel.h
    src/models/TagModel.h
    src/providers/ApiProvider.h
    src/providers/ImageProvider.h
    src/providers/IconProvider.h
    src/utils/ImagePreview.h
    src/utils/WindowHelper.h
    src/utils/NetworkAccessManagerFactory.h
)

qt_add_executable(picapiApp
    ${SOURCES}
    ${HEADERS}
)

qt_add_qml_module(picapiApp
    URI picapiApp
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/pages/WelcomePage.qml
        qml/pages/GalleryPage.qml
        qml/pages/SettingsPage.qml
        qml/pages/ViewerPage.qml
        qml/pages/CollectionPage.qml
        qml/components/ImageCard.qml
        qml/components/MediaSource.qml
        qml/components/ImageGrid.qml
        qml/components/ViewportGrid.qml
        qml/components/ApiEditor.qml
        qml/components/NavigationBar.qml
        qml/components/AppButton.qml
        qml/components/SectionHeading.qml
        qml/components/ViewerInspector.qml
        qml/components/UsageBar.qml
        qml/components/ConfirmDialog.qml
        qml/components/ToggleSwitch.qml
        qml/components/MediaCorners.qml
        qml/components/LoadingIndicator.qml
        qml/components/Icon.qml
        qml/components/ProgressIndicator.qml
        qml/components/NotificationToast.qml
        qml/styles/Theme.qml
    RESOURCES
        resources/picapi-icon.png
        resources/welcome-coast.jpg
        resources/icons/home.svg
        resources/icons/settings.svg
        resources/icons/search.svg
        resources/icons/add.svg
        resources/icons/edit.svg
        resources/icons/delete.svg
        resources/icons/refresh.svg
        resources/icons/back.svg
        resources/icons/close.svg
        resources/icons/download.svg
        resources/icons/fullscreen.svg
        resources/icons/heart.svg
        resources/icons/filter.svg
        resources/icons/image.svg
        resources/icons/warning.svg
        resources/icons/grid.svg
        resources/icons/play.svg
        resources/icons/pause.svg
        resources/icons/chevron-left.svg
        resources/icons/chevron-right.svg
        resources/icons/chevron-up.svg
        resources/icons/chevron-down.svg
        resources/icons/info.svg
        resources/icons/cache.svg
        resources/icons/language.svg
        resources/icons/check.svg
        resources/icons/minus.svg
        resources/icons/slideshow.svg
        resources/icons/zoom-in.svg
        resources/icons/zoom-out.svg
        resources/icons/save.svg
        resources/icons/copy.svg
        resources/icons/external-link.svg
        resources/icons/folder.svg
        resources/icons/eye.svg
        resources/icons/eye-off.svg
        resources/icons/loader.svg
        resources/icons/menu.svg
        resources/icons/more.svg
        resources/icons/star.svg
        resources/icons/tag.svg
        resources/icons/clock.svg
        resources/icons/calendar.svg
        resources/icons/link.svg
        resources/icons/unlink.svg
        resources/icons/layers.svg
        resources/icons/layout-grid.svg
        resources/icons/monitor.svg
        resources/icons/moon.svg
        resources/icons/sun.svg
        resources/icons/palette.svg
        resources/icons/sliders.svg
        resources/icons/square.svg
        resources/icons/window-restore.svg
        resources/icons/circle.svg
        resources/icons/move.svg
        resources/icons/rotate.svg
        resources/icons/skip-back.svg
        resources/icons/skip-forward.svg
        resources/icons/volume.svg
        resources/icons/volume-mute.svg
        resources/icons/list.svg
        resources/icons/hash.svg
        resources/icons/at.svg
        resources/icons/code.svg
        resources/icons/terminal.svg
        resources/icons/file-image.svg
        resources/icons/image-plus.svg
        resources/icons/sparkles.svg
        resources/icons/zap.svg
        resources/icons/shield.svg
        resources/icons/lock.svg
        resources/icons/unlock.svg
)

set_target_properties(picapiApp PROPERTIES
    OUTPUT_NAME PicApi
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_include_directories(picapiApp PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    ${CMAKE_CURRENT_SOURCE_DIR}/src/managers
    ${CMAKE_CURRENT_SOURCE_DIR}/src/models
    ${CMAKE_CURRENT_SOURCE_DIR}/src/providers
    ${CMAKE_CURRENT_SOURCE_DIR}/src/utils
)

target_link_libraries(picapiApp PRIVATE
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Network
    Qt6::Concurrent
    Qt6::Sql
)

option(PICAPI_BUILD_TESTS "Build PicAPI integration tests" OFF)
if(PICAPI_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(picapiApiTests
        tests/ApiManagerTest.cpp
        src/core/CredentialStore.cpp
        src/core/interfaces/ISettingsManager.h
        src/core/JsonTranslator.cpp
        src/core/Logger.cpp
        src/managers/ApiManager.cpp
        src/managers/SettingsManager.cpp
        src/providers/ApiProvider.cpp
    )
    target_include_directories(picapiApiTests PRIVATE src)
    target_link_libraries(picapiApiTests PRIVATE Qt6::Network Qt6::Test)
    add_test(NAME picapi.api COMMAND picapiApiTests)

    add_executable(picapiLoggerTests
        tests/LoggerTest.cpp
        src/core/Logger.cpp
        src/core/Profiler.cpp
    )
    target_include_directories(picapiLoggerTests PRIVATE src)
    target_link_libraries(picapiLoggerTests PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME picapi.logger COMMAND picapiLoggerTests)
endif()

if(WIN32)
    enable_language(RC)
    get_target_property(PICAPI_EXECUTABLE_NAME picapiApp OUTPUT_NAME)
    set(PICAPI_WINDOWS_RESOURCE "${CMAKE_CURRENT_BINARY_DIR}/picapi.rc")
    configure_file(resources/picapi.rc.in "${PICAPI_WINDOWS_RESOURCE}" @ONLY)
    target_sources(picapiApp PRIVATE "${PICAPI_WINDOWS_RESOURCE}")
    target_include_directories(picapiApp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/resources")
    set_property(SOURCE "${PICAPI_WINDOWS_RESOURCE}" APPEND PROPERTY
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/picapi-icon.ico")
    target_link_libraries(picapiApp PRIVATE dwmapi psapi)
    set(PICAPI_CREDENTIAL_LIBRARIES advapi32)
elseif(APPLE)
    find_library(SECURITY_FRAMEWORK Security)
    find_library(COREFOUNDATION_FRAMEWORK CoreFoundation)
    set(PICAPI_CREDENTIAL_LIBRARIES ${SECURITY_FRAMEWORK} ${COREFOUNDATION_FRAMEWORK})
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(LIBSECRET QUIET IMPORTED_TARGET libsecret-1)
    endif()
    if(TARGET PkgConfig::LIBSECRET)
        set(PICAPI_CREDENTIAL_LIBRARIES PkgConfig::LIBSECRET)
    else()
        message(STATUS "libsecret-1 unavailable. API credential storage will be disabled.")
    endif()
endif()

foreach(target picapiApp picapiApiTests)
    if(TARGET ${target} AND PICAPI_CREDENTIAL_LIBRARIES)
        target_link_libraries(${target} PRIVATE ${PICAPI_CREDENTIAL_LIBRARIES})
        if(TARGET PkgConfig::LIBSECRET)
            target_compile_definitions(${target} PRIVATE PICAPI_HAVE_LIBSECRET)
        endif()
    endif()
endforeach()

# Bundled JSON language packs. Adding a section or language reconfigures the target.
file(GLOB TRANSLATION_FILES CONFIGURE_DEPENDS
    RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/translations/*/*.json")
qt_add_resources(picapiApp "translation_packs" PREFIX "/" FILES ${TRANSLATION_FILES})

include(GNUInstallDirs)
install(TARGETS picapiApp
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
