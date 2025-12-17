cmake_minimum_required(VERSION 3.16)

project(picapiApp VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Quick QuickControls2 Network Concurrent LinguistTools)

qt_standard_project_setup(REQUIRES 6.8)

# Source files
set(SOURCES
    src/main.cpp
    src/managers/ApiManager.cpp
    src/managers/ImageManager.cpp
    src/managers/SettingsManager.cpp
    src/models/ApiModel.cpp
    src/models/ImageModel.cpp
    src/models/TagModel.cpp
    src/providers/ImageProvider.cpp
)

set(HEADERS
    src/managers/ApiManager.h
    src/managers/ImageManager.h
    src/managers/SettingsManager.h
    src/models/ApiModel.h
    src/models/ImageModel.h
    src/models/TagModel.h
    src/providers/ImageProvider.h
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
        qml/components/ImageCard.qml
        qml/components/ImageGrid.qml
        qml/components/ApiEditor.qml
        qml/components/TagSelector.qml
        qml/components/NavigationBar.qml
        qml/components/LoadingIndicator.qml
        qml/components/SearchBar.qml
        qml/styles/Theme.qml
    RESOURCES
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
)

set_target_properties(picapiApp PROPERTIES
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_include_directories(picapiApp PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/managers
    ${CMAKE_CURRENT_SOURCE_DIR}/src/models
    ${CMAKE_CURRENT_SOURCE_DIR}/src/providers
)

target_link_libraries(picapiApp PRIVATE
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Network
    Qt6::Concurrent
)

# Translations
set(TRANSLATION_FILES
    translations/picapiApp_ru.ts
    translations/picapiApp_en.ts
)

qt_add_translations(picapiApp
    TS_FILES ${TRANSLATION_FILES}
    SOURCES
        ${SOURCES}
        ${HEADERS}
        qml/Main.qml
        qml/pages/WelcomePage.qml
        qml/pages/GalleryPage.qml
        qml/pages/SettingsPage.qml
        qml/pages/ViewerPage.qml
        qml/components/ImageCard.qml
        qml/components/ImageGrid.qml
        qml/components/ApiEditor.qml
        qml/components/TagSelector.qml
        qml/components/NavigationBar.qml
        qml/components/LoadingIndicator.qml
        qml/components/SearchBar.qml
)

include(GNUInstallDirs)
install(TARGETS picapiApp
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
