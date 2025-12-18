import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects
import "../components"

Item {
    id: root
    
    required property QtObject themeRef
    property bool showApiEditor: false
    property string editingApiId: ""
    
    // Background with gradient
    Rectangle {
        anchors.fill: parent
        color: themeRef.background
        
        // Subtle gradient overlay
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(0.66, 0.33, 0.97, 0.03) }
                GradientStop { position: 0.5; color: "transparent" }
                GradientStop { position: 1.0; color: Qt.rgba(0, 0.9, 1, 0.02) }
            }
        }
    }
    
    RowLayout {
        anchors.fill: parent
        spacing: 0
        
        // Main settings
        Flickable {
            id: settingsFlickable
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: settingsContent.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.VerticalFlick
            flickDeceleration: 1500
            maximumFlickVelocity: 4000
            
            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
                
                background: Rectangle {
                    implicitWidth: themeRef.scrollbarWidth
                    color: "transparent"
                }
                
                contentItem: Rectangle {
                    implicitWidth: themeRef.scrollbarWidth
                    radius: themeRef.scrollbarWidth / 2
                    color: parent.hovered ? themeRef.scrollbarHandleHover : themeRef.scrollbarHandle
                    opacity: parent.active ? 1 : 0.6
                }
            }
            
            ColumnLayout {
                id: settingsContent
                width: parent.width
                spacing: themeRef.spacingXl
                
                // Header
                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: themeRef.pageHeaderHeight
                    Layout.leftMargin: themeRef.pageMargin
                    Layout.rightMargin: themeRef.pageMargin
                    
                    Row {
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: themeRef.spacingMd
                        
                        Icon {
                            size: themeRef.iconLg
                            source: "resources/icons/settings.svg"
                            color: themeRef.accent
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        
                        Column {
                            spacing: themeRef.spacingXxs
                            
                            Text {
                                text: qsTr("Settings")
                                color: themeRef.textPrimary
                                font.pixelSize: themeRef.fontSizeXxl
                                font.bold: true
                                font.family: themeRef.fontDisplay
                                font.letterSpacing: 1
                            }
                            
                            Text {
                                text: qsTr("Configure your preferences")
                                color: themeRef.textMuted
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontSecondary
                            }
                        }
                    }
                }
                
                // API Sources section
                SettingsSection {
                    Layout.fillWidth: true
                    Layout.leftMargin: themeRef.pageMargin
                    Layout.rightMargin: themeRef.pageMargin
                    themeRef: root.themeRef
                    title: qsTr("API Sources")
                    subtitle: qsTr("Enable or disable image sources")
                    iconType: "api"
                    
                    headerContent: Rectangle {
                        width: addContent.width + themeRef.spacingXl * 2
                        height: 36
                        radius: themeRef.radiusMd
                        
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0.0; color: addHover.hovered ? themeRef.accentHover : themeRef.accent }
                            GradientStop { position: 1.0; color: addHover.hovered ? themeRef.accentHover : themeRef.gradientPrimaryEnd }
                        }
                        
                        layer.enabled: addHover.hovered
                        layer.effect: MultiEffect {
                            shadowEnabled: true
                            shadowColor: themeRef.accent
                            shadowBlur: 0.3
                            shadowOpacity: 0.3
                        }
                        
                        HoverHandler { id: addHover }
                        TapHandler {
                            onTapped: {
                                root.editingApiId = ""
                                root.showApiEditor = true
                                apiEditorLoader.active = true
                            }
                        }
                        
                        Row {
                            id: addContent
                            anchors.centerIn: parent
                            spacing: themeRef.spacingSm
                            
                            Icon {
                                size: themeRef.iconSm
                                source: "resources/icons/add.svg"
                                color: themeRef.textOnAccent
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            
                            Text {
                                text: qsTr("Add")
                                color: themeRef.textOnAccent
                                font.pixelSize: themeRef.fontSizeMd
                                font.bold: true
                                font.family: themeRef.fontSecondary
                            }
                        }
                        
                        scale: addHover.hovered ? 1.02 : 1.0
                        Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                    }
                    
                    ColumnLayout {
                        width: parent.width
                        spacing: themeRef.spacingSm
                        
                        Repeater {
                            model: apiModel
                            
                            delegate: Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 68
                                color: apiItemHover.hovered ? themeRef.surfaceHover : themeRef.surface
                                radius: themeRef.radiusMd
                                border.width: 1
                                border.color: apiItemHover.hovered ? Qt.rgba(1, 0.88, 0, 0.3) : themeRef.border
                                
                                Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                                Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
                                
                                HoverHandler { id: apiItemHover }
                                
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: themeRef.spacingMd
                                    spacing: themeRef.spacingMd
                                    
                                    // Toggle switch with lock/unlock icon
                                    Rectangle {
                                        Layout.preferredWidth: 52
                                        Layout.preferredHeight: 28
                                        radius: 14
                                        color: model.enabled ? themeRef.accent : themeRef.backgroundTertiary
                                        border.width: model.enabled ? 0 : 1
                                        border.color: themeRef.border
                                        
                                        Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                                        
                                        Rectangle {
                                            x: model.enabled ? parent.width - width - 3 : 3
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: 22
                                            height: 22
                                            radius: 11
                                            color: model.enabled ? themeRef.textOnAccent : themeRef.textMuted
                                            
                                            Icon {
                                                anchors.centerIn: parent
                                                size: themeRef.iconXs
                                                source: model.enabled ? "resources/icons/unlock.svg" : "resources/icons/lock.svg"
                                                color: model.enabled ? themeRef.accent : themeRef.backgroundTertiary
                                            }
                                            
                                            Behavior on x {
                                                NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic }
                                            }
                                        }
                                        
                                        TapHandler {
                                            onTapped: apiModel.setEnabled(index, !model.enabled)
                                        }
                                    }
                                    
                                    // API info with connection status
                                    Column {
                                        Layout.fillWidth: true
                                        spacing: 4
                                        
                                        Row {
                                            spacing: themeRef.spacingXs
                                            
                                            Text {
                                                text: model.name
                                                color: themeRef.textPrimary
                                                font.pixelSize: themeRef.fontSizeMd
                                                font.bold: true
                                                font.family: themeRef.fontSecondary
                                            }
                                            
                                            // Connection status icon
                                            Icon {
                                                size: themeRef.iconXs
                                                source: model.enabled ? "resources/icons/link.svg" : "resources/icons/unlink.svg"
                                                color: model.enabled ? themeRef.success : themeRef.textMuted
                                                anchors.verticalCenter: parent.verticalCenter
                                            }
                                        }
                                        
                                        Text {
                                            text: model.url
                                            color: themeRef.textMuted
                                            font.pixelSize: themeRef.fontSizeSm
                                            font.family: themeRef.fontMono
                                            elide: Text.ElideMiddle
                                            width: parent.width
                                        }
                                    }
                                    
                                    // Type badge with security indicator
                                    Rectangle {
                                        Layout.preferredWidth: typeBadgeRow.width + themeRef.spacingMd
                                        Layout.preferredHeight: 26
                                        radius: themeRef.radiusSm
                                        color: model.isPredefined ? themeRef.secondaryMuted : themeRef.accentMuted
                                        border.width: 1
                                        border.color: model.isPredefined ? Qt.rgba(0, 0.9, 1, 0.3) : Qt.rgba(1, 0.88, 0, 0.3)
                                        
                                        Row {
                                            id: typeBadgeRow
                                            anchors.centerIn: parent
                                            spacing: themeRef.spacingXs
                                            
                                            Icon {
                                                size: themeRef.iconXs
                                                source: model.isPredefined ? "resources/icons/shield.svg" : "resources/icons/code.svg"
                                                color: model.isPredefined ? themeRef.secondary : themeRef.accent
                                                anchors.verticalCenter: parent.verticalCenter
                                            }
                                            
                                            Text {
                                                text: model.isPredefined ? qsTr("Built-in") : qsTr("Custom")
                                                color: model.isPredefined ? themeRef.secondary : themeRef.accent
                                                font.pixelSize: themeRef.fontSizeXs
                                                font.bold: true
                                                font.family: themeRef.fontMono
                                            }
                                        }
                                    }
                                    
                                    // Action buttons
                                    Row {
                                        spacing: themeRef.spacingXs
                                        visible: !model.isPredefined
                                        
                                        Rectangle {
                                            width: 34
                                            height: 34
                                            radius: themeRef.radiusSm
                                            color: editHover.hovered ? themeRef.surfaceActive : "transparent"
                                            border.width: editHover.hovered ? 1 : 0
                                            border.color: themeRef.border
                                            
                                            HoverHandler { id: editHover }
                                            TapHandler {
                                                onTapped: {
                                                    root.editingApiId = model.apiId
                                                    root.showApiEditor = true
                                                    apiEditorLoader.active = true
                                                }
                                            }
                                            
                                            Icon {
                                                anchors.centerIn: parent
                                                size: themeRef.iconSm
                                                source: "resources/icons/edit.svg"
                                                color: themeRef.textSecondary
                                            }
                                        }
                                        
                                        Rectangle {
                                            width: 34
                                            height: 34
                                            radius: themeRef.radiusSm
                                            color: deleteHover.hovered ? themeRef.error : "transparent"
                                            border.width: deleteHover.hovered ? 0 : 1
                                            border.color: themeRef.border
                                            
                                            HoverHandler { id: deleteHover }
                                            TapHandler { onTapped: apiModel.removeApi(index) }
                                            
                                            Icon {
                                                anchors.centerIn: parent
                                                size: themeRef.iconSm
                                                source: "resources/icons/delete.svg"
                                                color: deleteHover.hovered ? themeRef.textPrimary : themeRef.textSecondary
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                
                // Display section
                SettingsSection {
                    Layout.fillWidth: true
                    Layout.leftMargin: themeRef.pageMargin
                    Layout.rightMargin: themeRef.pageMargin
                    themeRef: root.themeRef
                    title: qsTr("Display")
                    subtitle: qsTr("Customize how images are displayed")
                    iconType: "display"
                    
                    ColumnLayout {
                        width: parent.width
                        spacing: themeRef.spacingLg
                        
                        // Image size
                        SettingsRow {
                            Layout.fillWidth: true
                            themeRef: root.themeRef
                            title: qsTr("Image size")
                            subtitle: qsTr("Size of image thumbnails in gallery")
                            
                            Row {
                                spacing: themeRef.spacingSm
                                
                                Repeater {
                                    model: [
                                        { id: "small", label: qsTr("Small") },
                                        { id: "normal", label: qsTr("Medium") },
                                        { id: "large", label: qsTr("Large") }
                                    ]
                                    
                                    Rectangle {
                                        width: 80
                                        height: 38
                                        radius: themeRef.radiusMd
                                        color: settingsManager.imageSize === modelData.id ? themeRef.accent : 
                                               (imgSizeHover.hovered ? themeRef.surfaceHover : themeRef.surface)
                                        border.width: settingsManager.imageSize === modelData.id ? 0 : 1
                                        border.color: themeRef.border
                                        
                                        HoverHandler { id: imgSizeHover }
                                        TapHandler { onTapped: settingsManager.imageSize = modelData.id }
                                        
                                        Text {
                                            anchors.centerIn: parent
                                            text: modelData.label
                                            color: settingsManager.imageSize === modelData.id ? themeRef.textOnAccent : themeRef.textSecondary
                                            font.pixelSize: themeRef.fontSizeSm
                                            font.bold: settingsManager.imageSize === modelData.id
                                            font.family: themeRef.fontSecondary
                                        }
                                        
                                        scale: imgSizeHover.hovered ? 1.02 : 1.0
                                        Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                                    }
                                }
                            }
                        }
                        
                        Rectangle { Layout.fillWidth: true; height: 1; color: themeRef.divider }
                        
                        // Autoplay GIF
                        SettingsRow {
                            Layout.fillWidth: true
                            themeRef: root.themeRef
                            title: qsTr("Autoplay GIF")
                            subtitle: qsTr("Automatically play GIF animations")
                            
                            Row {
                                spacing: themeRef.spacingSm
                                
                                Icon {
                                    size: themeRef.iconSm
                                    source: settingsManager.autoplayGif ? "resources/icons/eye.svg" : "resources/icons/eye-off.svg"
                                    color: settingsManager.autoplayGif ? themeRef.accent : themeRef.textMuted
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                
                                ToggleSwitch {
                                    themeRef: root.themeRef
                                    checked: settingsManager.autoplayGif
                                    onToggled: settingsManager.autoplayGif = checked
                                }
                            }
                        }
                        
                        Rectangle { Layout.fillWidth: true; height: 1; color: themeRef.divider }
                        
                        // Slideshow
                        SettingsRow {
                            Layout.fillWidth: true
                            themeRef: root.themeRef
                            title: qsTr("Slideshow")
                            subtitle: qsTr("Automatically switch images")
                            
                            Row {
                                spacing: themeRef.spacingSm
                                
                                Icon {
                                    size: themeRef.iconSm
                                    source: "resources/icons/slideshow.svg"
                                    color: settingsManager.slideshowEnabled ? themeRef.accent : themeRef.textMuted
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                
                                ToggleSwitch {
                                    themeRef: root.themeRef
                                    checked: settingsManager.slideshowEnabled
                                    onToggled: settingsManager.slideshowEnabled = checked
                                }
                            }
                        }
                        
                        // Slideshow interval
                        SettingsRow {
                            Layout.fillWidth: true
                            visible: settingsManager.slideshowEnabled
                            themeRef: root.themeRef
                            title: qsTr("Slideshow Interval")
                            subtitle: qsTr("Time between images (seconds)")
                            
                            Row {
                                spacing: themeRef.spacingSm
                                
                                Icon {
                                    size: themeRef.iconSm
                                    source: "resources/icons/clock.svg"
                                    color: themeRef.textMuted
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                
                                Repeater {
                                    model: [3, 5, 10, 15, 30]
                                    
                                    Rectangle {
                                        width: 50
                                        height: 34
                                        radius: themeRef.radiusSm
                                        color: settingsManager.slideshowInterval === modelData ? themeRef.accent : themeRef.surface
                                        border.width: settingsManager.slideshowInterval === modelData ? 0 : 1
                                        border.color: themeRef.border
                                        
                                        Text {
                                            anchors.centerIn: parent
                                            text: modelData + "s"
                                            color: settingsManager.slideshowInterval === modelData ? themeRef.textOnAccent : themeRef.textPrimary
                                            font.pixelSize: themeRef.fontSizeSm
                                            font.family: themeRef.fontMono
                                        }
                                        
                                        TapHandler {
                                            onTapped: settingsManager.slideshowInterval = modelData
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                
                // Language section
                SettingsSection {
                    Layout.fillWidth: true
                    Layout.leftMargin: themeRef.pageMargin
                    Layout.rightMargin: themeRef.pageMargin
                    themeRef: root.themeRef
                    title: qsTr("Language")
                    subtitle: qsTr("Select application language")
                    iconType: "language"
                    
                    Row {
                        spacing: themeRef.spacingMd
                        
                        Repeater {
                            model: settingsManager.getAvailableLanguages()
                            
                            Rectangle {
                                width: 110
                                height: 44
                                radius: themeRef.radiusMd
                                color: settingsManager.language === modelData ? themeRef.accent : 
                                       (langItemHover.hovered ? themeRef.surfaceHover : themeRef.surface)
                                border.width: settingsManager.language === modelData ? 0 : 1
                                border.color: langItemHover.hovered ? Qt.rgba(1, 0.88, 0, 0.3) : themeRef.border
                                
                                Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                                
                                HoverHandler { id: langItemHover }
                                TapHandler { onTapped: settingsManager.language = modelData }
                                
                                Text {
                                    anchors.centerIn: parent
                                    text: modelData === "auto" ? qsTr("Auto") : 
                                          (modelData === "ru" ? "Русский" : "English")
                                    color: settingsManager.language === modelData ? themeRef.textOnAccent : themeRef.textPrimary
                                    font.pixelSize: themeRef.fontSizeMd
                                    font.bold: settingsManager.language === modelData
                                    font.family: themeRef.fontSecondary
                                }
                                
                                scale: langItemHover.hovered ? 1.02 : 1.0
                                Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                            }
                        }
                    }
                }
                
                // Theme section
                SettingsSection {
                    Layout.fillWidth: true
                    Layout.leftMargin: themeRef.pageMargin
                    Layout.rightMargin: themeRef.pageMargin
                    themeRef: root.themeRef
                    title: qsTr("Theme")
                    subtitle: qsTr("Choose application theme")
                    iconType: "theme"
                    
                    Row {
                        spacing: themeRef.spacingMd
                        
                        Repeater {
                            model: themeRef.availableThemes
                            
                            Rectangle {
                                width: 140
                                height: 70
                                radius: themeRef.radiusMd
                                color: themeRef.currentThemeId === modelData.id ? themeRef.accent : 
                                       (themeItemHover.hovered ? themeRef.surfaceHover : themeRef.surface)
                                border.width: themeRef.currentThemeId === modelData.id ? 0 : 1
                                border.color: themeItemHover.hovered ? themeRef.accentGlow : themeRef.border
                                
                                Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                                
                                HoverHandler { id: themeItemHover }
                                TapHandler { onTapped: themeRef.setTheme(modelData.id) }
                                
                                Column {
                                    anchors.centerIn: parent
                                    spacing: themeRef.spacingXs
                                    
                                    Icon {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        size: themeRef.iconLg
                                        source: modelData.isDark ? "resources/icons/moon.svg" : "resources/icons/sun.svg"
                                        color: themeRef.currentThemeId === modelData.id ? themeRef.textOnAccent : themeRef.textSecondary
                                    }
                                    
                                    Text {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        text: modelData.name
                                        color: themeRef.currentThemeId === modelData.id ? themeRef.textOnAccent : themeRef.textPrimary
                                        font.pixelSize: themeRef.fontSizeSm
                                        font.bold: themeRef.currentThemeId === modelData.id
                                        font.family: themeRef.fontSecondary
                                    }
                                }
                                
                                // Selected indicator
                                Rectangle {
                                    anchors.bottom: parent.bottom
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    anchors.bottomMargin: themeRef.spacingXs
                                    width: themeRef.spacingXl
                                    height: 3
                                    radius: themeRef.radiusXs
                                    color: themeRef.currentThemeId === modelData.id ? themeRef.textOnAccent : "transparent"
                                    visible: themeRef.currentThemeId === modelData.id
                                }
                                
                                scale: themeItemHover.hovered ? 1.02 : 1.0
                                Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                            }
                        }
                    }
                }
                
                // Cache section
                SettingsSection {
                    Layout.fillWidth: true
                    Layout.leftMargin: themeRef.pageMargin
                    Layout.rightMargin: themeRef.pageMargin
                    themeRef: root.themeRef
                    title: qsTr("Cache")
                    subtitle: qsTr("Manage cached images")
                    iconType: "cache"
                    
                    RowLayout {
                        width: parent.width
                        
                        Column {
                            Layout.fillWidth: true
                            spacing: 4
                            
                            Row {
                                spacing: themeRef.spacingSm
                                
                                Text {
                                    text: qsTr("Cached:")
                                    color: themeRef.textSecondary
                                    font.pixelSize: themeRef.fontSizeMd
                                    font.family: themeRef.fontSecondary
                                }
                                
                                Text {
                                    text: imageManager.cachedCount + " " + qsTr("images")
                                    color: themeRef.accent
                                    font.pixelSize: themeRef.fontSizeMd
                                    font.bold: true
                                    font.family: themeRef.fontMono
                                }
                            }
                            
                            Row {
                                spacing: themeRef.spacingSm
                                
                                // Status circle indicator
                                Icon {
                                    size: 10
                                    source: "resources/icons/circle.svg"
                                    color: imageManager.totalCount > 0 ? themeRef.success : themeRef.textMuted
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                
                                Text {
                                    text: qsTr("Total loaded:")
                                    color: themeRef.textMuted
                                    font.pixelSize: themeRef.fontSizeSm
                                    font.family: themeRef.fontSecondary
                                }
                                
                                Text {
                                    text: imageManager.totalCount.toString()
                                    color: themeRef.textSecondary
                                    font.pixelSize: themeRef.fontSizeSm
                                    font.family: themeRef.fontMono
                                }
                            }
                        }
                        
                        Rectangle {
                            width: clearCacheContent.width + themeRef.spacingXl * 2
                            height: 40
                            radius: themeRef.radiusMd
                            color: clearCacheHover.hovered ? themeRef.error : themeRef.surface
                            border.width: 1
                            border.color: clearCacheHover.hovered ? themeRef.error : themeRef.border
                            
                            HoverHandler { id: clearCacheHover }
                            TapHandler { onTapped: imageManager.clearCache() }
                            
                            Row {
                                id: clearCacheContent
                                anchors.centerIn: parent
                                spacing: themeRef.spacingSm
                                
                                Icon {
                                    size: 16
                                    source: "resources/icons/delete.svg"
                                    color: clearCacheHover.hovered ? themeRef.textPrimary : themeRef.textSecondary
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                
                                Text {
                                    text: qsTr("Clear cache")
                                    color: clearCacheHover.hovered ? themeRef.textPrimary : themeRef.textSecondary
                                    font.pixelSize: themeRef.fontSizeMd
                                    font.family: themeRef.fontSecondary
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }
                            
                            scale: clearCacheHover.hovered ? 1.02 : 1.0
                            Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                        }
                    }
                }
                
                // Spacer
                Item { Layout.preferredHeight: themeRef.spacingXxl }
            }
        }
        
        // API Editor panel
        Rectangle {
            id: editorPanel
            Layout.preferredWidth: root.showApiEditor ? 420 : 0
            Layout.fillHeight: true
            color: themeRef.glass
            clip: true
            
            Behavior on Layout.preferredWidth {
                NumberAnimation { duration: themeRef.animNormal; easing.type: Easing.OutCubic }
            }
            
            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 1
                
                gradient: Gradient {
                    GradientStop { position: 0.0; color: themeRef.accent }
                    GradientStop { position: 0.2; color: themeRef.border }
                    GradientStop { position: 0.8; color: themeRef.border }
                    GradientStop { position: 1.0; color: "transparent" }
                }
                opacity: 0.6
            }
            
            Loader {
                id: apiEditorLoader
                anchors.fill: parent
                anchors.leftMargin: 1
                active: root.showApiEditor
                visible: active
                
                sourceComponent: ApiEditor {
                    themeRef: root.themeRef
                    
                    Component.onCompleted: {
                        if (root.editingApiId.length > 0) {
                            for (var i = 0; i < apiModel.count; i++) {
                                var api = apiModel.getApi(i)
                                if (api.id === root.editingApiId) {
                                    startEditing(api.id, api.name, api.url)
                                    break
                                }
                            }
                        } else {
                            startAdding()
                        }
                    }
                    
                    onSaveRequested: function(id, name, url) {
                        if (id.length > 0) {
                            for (var i = 0; i < apiModel.count; i++) {
                                var api = apiModel.getApi(i)
                                if (api.id === id) {
                                    apiModel.updateApi(i, name, url)
                                    break
                                }
                            }
                        } else {
                            apiModel.addApi(name, url)
                        }
                        root.showApiEditor = false
                        apiEditorLoader.active = false
                    }
                    
                    onCancelRequested: {
                        root.showApiEditor = false
                        apiEditorLoader.active = false
                    }
                }
            }
        }
    }
    
    // Toggle switch component
    component ToggleSwitch: Rectangle {
        id: toggle
        width: 52
        height: 28
        radius: 14
        color: checked ? themeRef.accent : themeRef.backgroundTertiary
        border.width: checked ? 0 : 1
        border.color: themeRef.border
        
        required property QtObject themeRef
        property bool checked: false
        
        signal toggled()
        
        Behavior on color { ColorAnimation { duration: themeRef.animFast } }
        
        Rectangle {
            x: toggle.checked ? parent.width - width - 3 : 3
            anchors.verticalCenter: parent.verticalCenter
            width: 22
            height: 22
            radius: 11
            color: toggle.checked ? themeRef.textOnAccent : themeRef.textMuted
            
            Behavior on x {
                NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic }
            }
        }
        
        TapHandler {
            onTapped: {
                toggle.checked = !toggle.checked
                toggle.toggled()
            }
        }
    }
    
    // Settings row component
    component SettingsRow: RowLayout {
        id: settingsRow
        
        required property QtObject themeRef
        property string title: ""
        property string subtitle: ""
        default property alias content: contentItem.children
        
        Column {
            Layout.fillWidth: true
            spacing: 4
            
            Text {
                text: settingsRow.title
                color: themeRef.textPrimary
                font.pixelSize: themeRef.fontSizeMd
                font.family: themeRef.fontSecondary
            }
            
            Text {
                text: settingsRow.subtitle
                color: themeRef.textMuted
                font.pixelSize: themeRef.fontSizeSm
                font.family: themeRef.fontSecondary
                visible: text.length > 0
            }
        }
        
        Item {
            id: contentItem
            Layout.preferredWidth: childrenRect.width
            Layout.preferredHeight: childrenRect.height
        }
    }
    
    // Settings section component
    component SettingsSection: Rectangle {
        id: section
        color: themeRef.surface
        radius: themeRef.radiusLg
        border.width: 1
        border.color: themeRef.border
        implicitHeight: sectionContent.implicitHeight + themeRef.spacingXl * 2
        
        required property QtObject themeRef
        property string title: ""
        property string subtitle: ""
        property string iconType: ""
        property alias headerContent: headerContentLoader.sourceComponent
        default property alias content: contentColumn.children
        
        ColumnLayout {
            id: sectionContent
            anchors.fill: parent
            anchors.margins: themeRef.spacingXl
            spacing: themeRef.spacingLg
            
            RowLayout {
                Layout.fillWidth: true
                spacing: themeRef.spacingMd
                
                // Section icon
                Icon {
                    size: 24
                    visible: section.iconType.length > 0
                    source: {
                        if (section.iconType === "api") return "resources/icons/link.svg"
                        if (section.iconType === "display") return "resources/icons/monitor.svg"
                        if (section.iconType === "language") return "resources/icons/language.svg"
                        if (section.iconType === "theme") return "resources/icons/palette.svg"
                        if (section.iconType === "cache") return "resources/icons/cache.svg"
                        return ""
                    }
                    color: themeRef.accent
                }
                
                Column {
                    Layout.fillWidth: true
                    spacing: 2
                    
                    Text {
                        text: section.title
                        color: themeRef.textPrimary
                        font.pixelSize: themeRef.fontSizeXl
                        font.bold: true
                        font.family: themeRef.fontSecondary
                    }
                    
                    Text {
                        text: section.subtitle
                        color: themeRef.textMuted
                        font.pixelSize: themeRef.fontSizeSm
                        font.family: themeRef.fontSecondary
                        visible: text.length > 0
                    }
                }
                
                Loader {
                    id: headerContentLoader
                    active: sourceComponent !== null
                }
            }
            
            ColumnLayout {
                id: contentColumn
                Layout.fillWidth: true
                spacing: themeRef.spacingMd
            }
        }
    }
}
