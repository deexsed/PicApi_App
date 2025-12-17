import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root
    
    required property QtObject themeRef
    property bool showApiEditor: false
    property string editingApiId: ""
    
    // Background
    Rectangle {
        anchors.fill: parent
        color: themeRef.background
        
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(0.06, 0.02, 0.1, 0.1) }
                GradientStop { position: 1.0; color: "transparent" }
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
            
            // Faster scrolling
            flickDeceleration: 1500
            maximumFlickVelocity: 4000
            
            // Middle mouse button scrolling
            property bool middleMouseScrolling: false
            property point middleMouseStartPos: Qt.point(0, 0)
            property real middleMouseStartContentY: 0
            
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.MiddleButton
                cursorShape: parent.middleMouseScrolling ? Qt.BlankCursor : Qt.ArrowCursor
                
                onPressed: function(mouse) {
                    if (mouse.button === Qt.MiddleButton) {
                        settingsFlickable.middleMouseScrolling = true
                        settingsFlickable.middleMouseStartPos = Qt.point(mouse.x, mouse.y)
                        settingsFlickable.middleMouseStartContentY = settingsFlickable.contentY
                    }
                }
                
                onPositionChanged: function(mouse) {
                    if (settingsFlickable.middleMouseScrolling) {
                        var deltaY = mouse.y - settingsFlickable.middleMouseStartPos.y
                        var newContentY = settingsFlickable.middleMouseStartContentY - deltaY
                        settingsFlickable.contentY = Math.max(0, Math.min(settingsFlickable.contentHeight - settingsFlickable.height, newContentY))
                    }
                }
                
                onReleased: function(mouse) {
                    if (mouse.button === Qt.MiddleButton) {
                        settingsFlickable.middleMouseScrolling = false
                    }
                }
                
                // Visual indicator
                Rectangle {
                    anchors.centerIn: parent
                    width: 40
                    height: 40
                    radius: 20
                    color: Qt.rgba(0, 0, 0, 0.7)
                    visible: settingsFlickable.middleMouseScrolling
                    z: 1000
                    
                    Text {
                        anchors.centerIn: parent
                        text: settingsFlickable.contentY < settingsFlickable.middleMouseStartContentY ? "↑" : "↓"
                        color: "#ffffff"
                        font.pixelSize: 20
                        font.bold: true
                    }
                }
            }
            
            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
                
                background: Rectangle {
                    implicitWidth: 6
                    color: "transparent"
                }
                
                contentItem: Rectangle {
                    implicitWidth: 6
                    radius: 3
                    color: parent.hovered ? themeRef.scrollbarHandleHover : themeRef.scrollbarHandle
                    opacity: parent.active ? 1 : 0.6
                    
                    Behavior on color {
                        ColorAnimation { duration: themeRef.animFast }
                    }
                    
                    Behavior on opacity {
                        NumberAnimation { duration: themeRef.animFast }
                    }
                }
            }
            
            ColumnLayout {
                id: settingsContent
                width: parent.width
                spacing: themeRef.spacingXl
                
                // Header
                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 72
                    Layout.leftMargin: themeRef.spacingXl
                    Layout.rightMargin: themeRef.spacingXl
                    
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Settings")
                        color: "#ffffff"
                        font.pixelSize: themeRef.fontSizeXxl
                        font.bold: true
                        font.family: themeRef.fontFamily
                    }
                }
                
                // API Sources section
                SettingsSection {
                    Layout.fillWidth: true
                    Layout.leftMargin: themeRef.spacingXl
                    Layout.rightMargin: themeRef.spacingXl
                    themeRef: root.themeRef
                    title: qsTr("API Sources")
                    subtitle: qsTr("Enable or disable image sources")
                    
                    headerContent: Rectangle {
                        width: addContent.width + themeRef.spacingXl * 2
                        height: 36
                        radius: themeRef.radiusMd
                        
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0.0; color: addHover.hovered ? themeRef.accentHover : themeRef.accent }
                            GradientStop { position: 1.0; color: addHover.hovered ? "#ffaa00" : "#ff9500" }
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
                            
                            Text {
                                text: "+"
                                color: themeRef.textOnAccent
                                font.pixelSize: 16
                                font.bold: true
                            }
                            
                            Text {
                                text: qsTr("Add")
                                color: themeRef.textOnAccent
                                font.pixelSize: themeRef.fontSizeMd
                                font.bold: true
                                font.family: themeRef.fontFamily
                            }
                        }
                    }
                    
                    ColumnLayout {
                        width: parent.width
                        spacing: themeRef.spacingSm
                        
                        Repeater {
                            model: apiModel
                            
                            delegate: Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 64
                                color: apiItemHover.hovered ? themeRef.backgroundHover : themeRef.backgroundTertiary
                                radius: themeRef.radiusMd
                                
                                Behavior on color {
                                    ColorAnimation { duration: themeRef.animFast }
                                }
                                
                                HoverHandler { id: apiItemHover }
                                
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: themeRef.spacingMd
                                    spacing: themeRef.spacingMd
                                    
                                    // Toggle switch
                                    Rectangle {
                                        Layout.preferredWidth: 48
                                        Layout.preferredHeight: 26
                                        radius: 13
                                        color: model.enabled ? themeRef.accent : themeRef.backgroundElevated
                                        border.width: model.enabled ? 0 : 1
                                        border.color: themeRef.border
                                        
                                        Behavior on color {
                                            ColorAnimation { duration: themeRef.animFast }
                                        }
                                        
                                        Rectangle {
                                            x: model.enabled ? parent.width - width - 3 : 3
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: 20
                                            height: 20
                                            radius: 10
                                            color: model.enabled ? themeRef.textOnAccent : themeRef.textSecondary
                                            
                                            Behavior on x {
                                                NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic }
                                            }
                                        }
                                        
                                        TapHandler {
                                            onTapped: apiModel.setEnabled(index, !model.enabled)
                                        }
                                    }
                                    
                                    // API info
                                    Column {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        
                                        Text {
                                            text: model.name
                                            color: "#ffffff"
                                            font.pixelSize: themeRef.fontSizeMd
                                            font.bold: true
                                            font.family: themeRef.fontFamily
                                        }
                                        
                                        Text {
                                            text: model.url
                                            color: "#cccccc"
                                            font.pixelSize: themeRef.fontSizeSm
                                            font.family: themeRef.fontFamily
                                            elide: Text.ElideMiddle
                                            width: parent.width
                                        }
                                    }
                                    
                                    // Type badge
                                    Rectangle {
                                        Layout.preferredWidth: 85
                                        Layout.preferredHeight: 24
                                        radius: themeRef.radiusSm
                                        color: model.isPredefined ? themeRef.secondaryMuted : themeRef.accentMuted
                                        
                                        Text {
                                            anchors.centerIn: parent
                                            text: model.isPredefined ? qsTr("Built-in") : qsTr("Custom")
                                            color: model.isPredefined ? themeRef.secondary : themeRef.accent
                                            font.pixelSize: themeRef.fontSizeXs
                                            font.bold: true
                                            font.family: themeRef.fontFamily
                                        }
                                    }
                                    
                                    // Action buttons
                                    Row {
                                        spacing: themeRef.spacingXs
                                        visible: !model.isPredefined
                                        
                                        Rectangle {
                                            width: 32
                                            height: 32
                                            radius: themeRef.radiusSm
                                            color: editHover.hovered ? themeRef.backgroundHover : "transparent"
                                            
                                            HoverHandler { id: editHover }
                                            TapHandler {
                                                onTapped: {
                                                    root.editingApiId = model.apiId
                                                    root.showApiEditor = true
                                                    apiEditorLoader.active = true
                                                }
                                            }
                                            
                                            Text {
                                                anchors.centerIn: parent
                                                text: "✎"
                                                color: "#cccccc"
                                                font.pixelSize: 14
                                            }
                                        }
                                        
                                        Rectangle {
                                            width: 32
                                            height: 32
                                            radius: themeRef.radiusSm
                                            color: deleteHover.hovered ? themeRef.error : "transparent"
                                            
                                            HoverHandler { id: deleteHover }
                                            TapHandler { onTapped: apiModel.removeApi(index) }
                                            
                                            Text {
                                                anchors.centerIn: parent
                                                text: "×"
                                                color: deleteHover.hovered ? themeRef.textPrimary : themeRef.textSecondary
                                                font.pixelSize: 18
                                                font.bold: true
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
                    Layout.leftMargin: themeRef.spacingXl
                    Layout.rightMargin: themeRef.spacingXl
                    themeRef: root.themeRef
                    title: qsTr("Display")
                    subtitle: qsTr("Customize how images are displayed")
                    
                    ColumnLayout {
                        width: parent.width
                        spacing: themeRef.spacingLg
                        
                        // Image size
                        RowLayout {
                            Layout.fillWidth: true
                            
                            Column {
                                Layout.fillWidth: true
                                spacing: 2
                                
                                Text {
                                    text: qsTr("Image size")
                                    color: "#ffffff"
                                    font.pixelSize: themeRef.fontSizeMd
                                    font.family: themeRef.fontFamily
                                }
                                
                                Text {
                                    text: qsTr("Size of image thumbnails in gallery")
                                    color: "#cccccc"
                                    font.pixelSize: themeRef.fontSizeSm
                                    font.family: themeRef.fontFamily
                                }
                            }
                            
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
                                        height: 36
                                        radius: themeRef.radiusMd
                                        color: settingsManager.imageSize === modelData.id ? themeRef.accent : 
                                               (imgSizeHover.hovered ? themeRef.backgroundHover : themeRef.backgroundElevated)
                                        
                                        HoverHandler { id: imgSizeHover }
                                        TapHandler { onTapped: settingsManager.imageSize = modelData.id }
                                        
                                        Text {
                                            anchors.centerIn: parent
                                            text: modelData.label
                                            color: settingsManager.imageSize === modelData.id ? themeRef.textOnAccent : themeRef.textSecondary
                                            font.pixelSize: themeRef.fontSizeSm
                                            font.bold: settingsManager.imageSize === modelData.id
                                            font.family: themeRef.fontFamily
                                        }
                                    }
                                }
                            }
                        }
                        
                        // Separator
                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: themeRef.border
                        }
                        
                        // Autoplay GIF
                        RowLayout {
                            Layout.fillWidth: true
                            
                            Column {
                                Layout.fillWidth: true
                                spacing: 2
                                
                                Text {
                                    text: qsTr("Autoplay GIF")
                                    color: "#ffffff"
                                    font.pixelSize: themeRef.fontSizeMd
                                    font.family: themeRef.fontFamily
                                }
                                
                                Text {
                                    text: qsTr("Automatically play GIF animations")
                                    color: "#cccccc"
                                    font.pixelSize: themeRef.fontSizeSm
                                    font.family: themeRef.fontFamily
                                }
                            }
                            
                            Rectangle {
                                Layout.preferredWidth: 48
                                Layout.preferredHeight: 26
                                radius: 13
                                color: settingsManager.autoplayGif ? themeRef.accent : themeRef.backgroundElevated
                                border.width: settingsManager.autoplayGif ? 0 : 1
                                border.color: themeRef.border
                                
                                Behavior on color {
                                    ColorAnimation { duration: themeRef.animFast }
                                }
                                
                                Rectangle {
                                    x: settingsManager.autoplayGif ? parent.width - width - 3 : 3
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 20
                                    height: 20
                                    radius: 10
                                    color: settingsManager.autoplayGif ? themeRef.textOnAccent : themeRef.textSecondary
                                    
                                    Behavior on x {
                                        NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic }
                                    }
                                }
                                
                                TapHandler {
                                    onTapped: settingsManager.autoplayGif = !settingsManager.autoplayGif
                                }
                            }
                        }
                        
                        // Slideshow
                        RowLayout {
                            Layout.fillWidth: true
                            
                            Column {
                                Layout.fillWidth: true
                                spacing: 2
                                
                                Text {
                                    text: qsTr("Slideshow")
                                    color: "#ffffff"
                                    font.pixelSize: themeRef.fontSizeMd
                                    font.family: themeRef.fontFamily
                                }
                                
                                Text {
                                    text: qsTr("Automatically switch images")
                                    color: "#cccccc"
                                    font.pixelSize: themeRef.fontSizeSm
                                    font.family: themeRef.fontFamily
                                }
                            }
                            
                            Rectangle {
                                Layout.preferredWidth: 48
                                Layout.preferredHeight: 26
                                radius: 13
                                color: settingsManager.slideshowEnabled ? themeRef.accent : themeRef.backgroundElevated
                                border.width: settingsManager.slideshowEnabled ? 0 : 1
                                border.color: themeRef.border
                                
                                Behavior on color {
                                    ColorAnimation { duration: themeRef.animFast }
                                }
                                
                                Rectangle {
                                    x: settingsManager.slideshowEnabled ? parent.width - width - 3 : 3
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 20
                                    height: 20
                                    radius: 10
                                    color: settingsManager.slideshowEnabled ? "#ffffff" : "#cccccc"
                                    
                                    Behavior on x {
                                        NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic }
                                    }
                                }
                                
                                TapHandler {
                                    onTapped: settingsManager.slideshowEnabled = !settingsManager.slideshowEnabled
                                }
                            }
                        }
                        
                        // Slideshow interval
                        RowLayout {
                            Layout.fillWidth: true
                            visible: settingsManager.slideshowEnabled
                            
                            Column {
                                Layout.fillWidth: true
                                spacing: 2
                                
                                Text {
                                    text: qsTr("Slideshow Interval")
                                    color: "#ffffff"
                                    font.pixelSize: themeRef.fontSizeMd
                                    font.family: themeRef.fontFamily
                                }
                                
                                Text {
                                    text: qsTr("Time between images (seconds)")
                                    color: "#cccccc"
                                    font.pixelSize: themeRef.fontSizeSm
                                    font.family: themeRef.fontFamily
                                }
                            }
                            
                            Row {
                                spacing: themeRef.spacingSm
                                
                                Repeater {
                                    model: [3, 5, 10, 15, 30]
                                    
                                    Rectangle {
                                        width: 50
                                        height: 32
                                        radius: themeRef.radiusSm
                                        color: settingsManager.slideshowInterval === modelData ? themeRef.accent : themeRef.backgroundTertiary
                                        border.width: settingsManager.slideshowInterval === modelData ? 0 : 1
                                        border.color: themeRef.border
                                        
                                        Text {
                                            anchors.centerIn: parent
                                            text: modelData + "s"
                                            color: "#ffffff"
                                            font.pixelSize: themeRef.fontSizeSm
                                            font.family: themeRef.fontFamily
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
                    Layout.leftMargin: themeRef.spacingXl
                    Layout.rightMargin: themeRef.spacingXl
                    themeRef: root.themeRef
                    title: qsTr("Language")
                    subtitle: qsTr("Select application language")
                    
                    Row {
                        spacing: themeRef.spacingMd
                        
                        Repeater {
                            model: settingsManager.getAvailableLanguages()
                            
                            Rectangle {
                                width: 100
                                height: 40
                                radius: themeRef.radiusMd
                                color: settingsManager.language === modelData ? themeRef.accent : 
                                       (langItemHover.hovered ? themeRef.backgroundHover : themeRef.backgroundTertiary)
                                border.width: settingsManager.language === modelData ? 0 : 1
                                border.color: themeRef.border
                                
                                Behavior on color {
                                    ColorAnimation { duration: themeRef.animFast }
                                }
                                
                                HoverHandler { id: langItemHover }
                                TapHandler { onTapped: settingsManager.language = modelData }
                                
                                Text {
                                    anchors.centerIn: parent
                                    text: modelData === "auto" ? qsTr("Auto") : 
                                          (modelData === "ru" ? "Русский" : "English")
                                    color: settingsManager.language === modelData ? themeRef.textOnAccent : themeRef.textPrimary
                                    font.pixelSize: themeRef.fontSizeMd
                                    font.bold: settingsManager.language === modelData
                                    font.family: themeRef.fontFamily
                                }
                            }
                        }
                    }
                }
                
                // Cache section
                SettingsSection {
                    Layout.fillWidth: true
                    Layout.leftMargin: themeRef.spacingXl
                    Layout.rightMargin: themeRef.spacingXl
                    themeRef: root.themeRef
                    title: qsTr("Cache")
                    subtitle: qsTr("Manage cached images")
                    
                    RowLayout {
                        width: parent.width
                        
                        Column {
                            Layout.fillWidth: true
                            spacing: 2
                            
                            Text {
                                text: qsTr("Cached: %1 images").arg(imageManager.cachedCount)
                                color: "#ffffff"
                                font.pixelSize: themeRef.fontSizeMd
                                font.family: themeRef.fontFamily
                            }
                            
                            Text {
                                text: qsTr("Total loaded: %1").arg(imageManager.totalCount)
                                color: "#cccccc"
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontFamily
                            }
                        }
                        
                        Rectangle {
                            width: clearCacheContent.width + themeRef.spacingXl * 2
                            height: 36
                            radius: themeRef.radiusMd
                            color: clearCacheHover.hovered ? themeRef.error : themeRef.backgroundTertiary
                            border.width: 1
                            border.color: themeRef.border
                            
                            HoverHandler { id: clearCacheHover }
                            TapHandler { onTapped: imageManager.clearCache() }
                            
                            Text {
                                id: clearCacheContent
                                anchors.centerIn: parent
                                text: qsTr("Clear cache")
                                color: clearCacheHover.hovered ? themeRef.textPrimary : themeRef.textSecondary
                                font.pixelSize: themeRef.fontSizeMd
                                font.family: themeRef.fontFamily
                            }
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
            Layout.preferredWidth: root.showApiEditor ? 400 : 0
            Layout.fillHeight: true
            color: themeRef.backgroundSecondary
            clip: true
            
            Behavior on Layout.preferredWidth {
                NumberAnimation { duration: themeRef.animNormal; easing.type: Easing.OutCubic }
            }
            
            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 1
                color: themeRef.border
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
    
    // Settings section component
    component SettingsSection: Rectangle {
        id: section
        color: themeRef.backgroundSecondary
        radius: themeRef.radiusLg
        implicitHeight: sectionContent.implicitHeight + themeRef.spacingXl * 2
        
        required property QtObject themeRef
        property string title: ""
        property string subtitle: ""
        property alias headerContent: headerContentLoader.sourceComponent
        default property alias content: contentColumn.children
        
        ColumnLayout {
            id: sectionContent
            anchors.fill: parent
            anchors.margins: themeRef.spacingXl
            spacing: themeRef.spacingLg
            
            RowLayout {
                Layout.fillWidth: true
                
                Column {
                    Layout.fillWidth: true
                    spacing: 2
                    
                    Text {
                        text: section.title
                        color: "#ffffff"
                        font.pixelSize: themeRef.fontSizeXl
                        font.bold: true
                        font.family: themeRef.fontFamily
                    }
                    
                    Text {
                        text: section.subtitle
                        color: "#cccccc"
                        font.pixelSize: themeRef.fontSizeSm
                        font.family: themeRef.fontFamily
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
