import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects
import "../components"

Item {
    id: root
    
    required property QtObject themeRef
    required property QtObject apiManagerRef  // Для динамического списка провайдеров
    property bool filtersVisible: false
    property bool searchNsfw: false      // Search for NSFW content
    property bool showNsfwImages: false  // Show/hide NSFW images in gallery
    
    signal imageClicked(string imageId, int index)
    signal loadMoreRequested(bool nsfw)
    
            // Background with subtle gradient
    Rectangle {
        anchors.fill: parent
        color: themeRef.background
        
        // Subtle mesh gradient
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: themeRef.sidebarWidth
            
            gradient: Gradient {
                GradientStop { position: 0.0; color: themeRef.meshColor1 }
                GradientStop { position: 1.0; color: themeRef.transparent }
            }
        }
    }
    
    RowLayout {
        anchors.fill: parent
        spacing: themeRef.spacingNone
        
        // Main content area
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: themeRef.spacingNone
            
            // Header - улучшенный дизайн
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: themeRef.pageHeaderHeight
                color: themeRef.transparent
                
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: themeRef.pageMargin
                    anchors.rightMargin: themeRef.pageMargin
                    spacing: themeRef.spacingLg
                    
                    // Title section
                    Row {
                        spacing: themeRef.spacingMd
                        
                        // Grid icon
                        Icon {
                            size: themeRef.iconLg
                            source: "resources/icons/layout-grid.svg"
                            color: themeRef.accent
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        
                    Column {
                            spacing: themeRef.spacingXxs
                            
                            Row {
                                spacing: themeRef.spacingSm
                        
                        Text {
                            text: qsTr("Gallery")
                                    color: themeRef.textPrimary
                                    font.pixelSize: themeRef.fontSizeXxl
                            font.bold: true
                                    font.family: themeRef.fontDisplay
                                    font.letterSpacing: themeRef.letterSpacingNormal
                                }
                                
                                // Status indicator
                                Rectangle {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: themeRef.spacingSm
                                    height: themeRef.spacingSm
                                    radius: themeRef.spacingSm / 2
                                    color: apiManager.isLoading ? themeRef.warning : themeRef.success
                                    
                                    SequentialAnimation on opacity {
                                        running: apiManager.isLoading
                                        loops: Animation.Infinite
                                        NumberAnimation { to: 0.3; duration: themeRef.animPage }
                                        NumberAnimation { to: 1.0; duration: themeRef.animPage }
                                    }
                                }
                        }
                        
                        Text {
                            text: qsTr("%1 images").arg(imageModel.count)
                                color: themeRef.textMuted
                            font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontMono
                            }
                        }
                    }
                    
                    Item { Layout.fillWidth: true }
                    
                    // Image size selector - улучшенный дизайн
                    Row {
                        spacing: themeRef.spacingXs
                        
                        Rectangle {
                            width: row.width + themeRef.spacingSm
                            height: themeRef.buttonHeightMd
                            radius: themeRef.radiusLg
                            color: themeRef.surface
                            border.width: themeRef.borderWidthThin
                            border.color: themeRef.border
                            
                            Row {
                                id: row
                                anchors.centerIn: parent
                                spacing: themeRef.spacingXxs
                        
                                Repeater {
                                    model: [
                                        { id: "small", label: qsTr("Small") },
                                        { id: "normal", label: qsTr("Medium") },
                                        { id: "large", label: qsTr("Large") }
                                    ]
                                    
                                    Rectangle {
                                        width: sizeText.implicitWidth + themeRef.spacingMd * 2
                                        height: themeRef.buttonHeightSm
                                        radius: themeRef.radiusSm
                                        color: settingsManager.imageSize === modelData.id ? themeRef.accent : 
                                               (sizeHover.hovered ? themeRef.surfaceHover : themeRef.transparent)
                                        
                                        HoverHandler { id: sizeHover }
                                        TapHandler { 
                                            onTapped: {
                                                if (userActionTracker) {
                                                    userActionTracker.recordUserAction("Image size changed in gallery", {
                                                        "imageSize": modelData.id,
                                                        "type": "SettingsChange"
                                                    })
                                                }
                                                settingsManager.imageSize = modelData.id
                                            }
                                        }
                                        
                                        Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                                        
                                        Text {
                                            id: sizeText
                                            anchors.centerIn: parent
                                            text: modelData.label
                                            color: settingsManager.imageSize === modelData.id ? 
                                                   themeRef.textOnAccent : themeRef.textSecondary
                                            font.pixelSize: themeRef.fontSizeSm
                                            font.family: themeRef.fontSecondary
                                            font.weight: settingsManager.imageSize === modelData.id ? Font.DemiBold : Font.Normal
                                        }
                                    }
                                }
                            }
                        }
                    }
                    
                    // Separator
                    Rectangle { 
                        width: themeRef.separatorWidth
                        height: themeRef.buttonHeightSm
                        color: themeRef.border
                    }
                    
                    // NSFW controls - улучшенный дизайн
                    Row {
                        spacing: themeRef.spacingSm
                        
                        // Search NSFW toggle
                        Rectangle {
                            width: nsfwSearchRow.width + themeRef.spacingMd * 2
                            height: themeRef.buttonHeightMd
                            radius: themeRef.radiusLg
                            color: root.searchNsfw ? themeRef.error : themeRef.surface
                            border.width: themeRef.borderWidthThin
                            border.color: root.searchNsfw ? themeRef.error : themeRef.border
                            
                            HoverHandler { id: nsfwSearchHover }
                            TapHandler { 
                                onTapped: {
                                    var newValue = !root.searchNsfw
                                    if (userActionTracker) {
                                        userActionTracker.recordUserAction("NSFW search toggled", {
                                            "enabled": newValue,
                                            "type": "FilterChange"
                                        })
                                    }
                                    root.searchNsfw = newValue
                                }
                            }
                            
                            Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                            Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
                            
                            Row {
                                id: nsfwSearchRow
                                anchors.centerIn: parent
                                spacing: themeRef.spacingXs
                                
                                Icon {
                                    size: themeRef.iconXs
                                    source: root.searchNsfw ? "resources/icons/eye.svg" : "resources/icons/eye-off.svg"
                                    color: root.searchNsfw ? themeRef.textPrimary : themeRef.textSecondary
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                
                                Text {
                                    text: "NSFW"
                                    color: root.searchNsfw ? themeRef.textPrimary : themeRef.textSecondary
                                    font.pixelSize: themeRef.fontSizeXs
                                    font.family: themeRef.fontMono
                                    font.bold: root.searchNsfw
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }
                            
                            scale: nsfwSearchHover.hovered ? themeRef.scaleHover : 1.0
                            Behavior on scale { NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic } }
                        }
                        
                        // Show/Hide NSFW button - всегда видим
                        Rectangle {
                            width: nsfwShowRow.width + themeRef.spacingMd * 2
                            height: themeRef.buttonHeightMd
                            radius: themeRef.radiusLg
                            color: root.showNsfwImages ? themeRef.warning : themeRef.surface
                            border.width: themeRef.borderWidthThin
                            border.color: root.showNsfwImages ? themeRef.warning : themeRef.border
                            visible: true  // Всегда видим, не только когда есть NSFW изображения
                            
                            HoverHandler { id: nsfwShowHover }
                            TapHandler { 
                                onTapped: {
                                    var newValue = !root.showNsfwImages
                                    if (userActionTracker) {
                                        userActionTracker.recordUserAction("NSFW images show/hide toggled", {
                                            "show": newValue,
                                            "type": "FilterChange"
                                        })
                                    }
                                    root.showNsfwImages = newValue
                                }
                            }
                            
                            Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                            Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
                            
                            Row {
                                id: nsfwShowRow
                                anchors.centerIn: parent
                                spacing: themeRef.spacingXs
                                
                                Icon {
                                    size: themeRef.iconXs
                                    source: root.showNsfwImages ? "resources/icons/unlock.svg" : "resources/icons/lock.svg"
                                    color: root.showNsfwImages ? themeRef.textPrimary : themeRef.textSecondary
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                
                                Text {
                                    text: root.showNsfwImages ? qsTr("Shown") : qsTr("Hidden")
                                    color: root.showNsfwImages ? themeRef.textPrimary : themeRef.textSecondary
                                    font.pixelSize: themeRef.fontSizeXs
                                    font.family: themeRef.fontMono
                                    font.weight: Font.Medium
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }
                            
                            scale: nsfwShowHover.hovered ? themeRef.scaleHover : 1.0
                            Behavior on scale { NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic } }
                        }
                    }
                    
                    // Separator
                    Rectangle { 
                        width: themeRef.separatorWidth
                        height: themeRef.buttonHeightSm
                        color: themeRef.border
                    }

                        // Clear button - улучшенный дизайн
                        Rectangle {
                            width: themeRef.buttonHeightMd
                            height: themeRef.buttonHeightMd
                            radius: themeRef.radiusLg
                            color: clearHover.hovered ? themeRef.error : themeRef.surface
                            border.width: themeRef.borderWidthThin
                            border.color: clearHover.hovered ? themeRef.error : themeRef.border
                            visible: imageModel.count > 0
                            
                            HoverHandler { id: clearHover }
                            TapHandler { 
                                onTapped: {
                                    // Логировать очистку изображений
                                    if (userActionTracker) {
                                        userActionTracker.recordUserAction("All images cleared", {
                                            "previousCount": imageModel.count,
                                            "type": "ImageClear"
                                        })
                                    }
                                    imageManager.clearAllImages()
                                }
                            }
                            
                            Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                            Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
                            
                            Icon {
                                anchors.centerIn: parent
                                size: themeRef.iconSm
                                source: "resources/icons/delete.svg"
                                color: clearHover.hovered ? themeRef.textPrimary : themeRef.textSecondary
                            }
                            
                            scale: clearHover.hovered ? themeRef.scaleHoverExtreme : 1.0
                            Behavior on scale { NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic } }
                        }
                    
                        // Filter toggle - улучшенный дизайн
                        Rectangle {
                            width: themeRef.buttonHeightMd
                            height: themeRef.buttonHeightMd
                            radius: themeRef.radiusLg
                            color: root.filtersVisible ? themeRef.accentMuted : 
                                   (filterHover.hovered ? themeRef.surfaceHover : themeRef.surface)
                            border.width: root.filtersVisible ? themeRef.borderWidthNormal : themeRef.borderWidthThin
                            border.color: root.filtersVisible ? themeRef.accent : themeRef.border
                            
                            HoverHandler { id: filterHover }
                            TapHandler { 
                                onTapped: {
                                    var newValue = !root.filtersVisible
                                    if (userActionTracker) {
                                        userActionTracker.recordUserAction("Filters visibility toggled", {
                                            "visible": newValue,
                                            "type": "FilterChange"
                                        })
                                    }
                                    root.filtersVisible = newValue
                                }
                            }
                            
                            Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                            Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
                            
                            Icon {
                                anchors.centerIn: parent
                                size: themeRef.iconSm
                                source: root.filtersVisible ? "resources/icons/layers.svg" : "resources/icons/filter.svg"
                                color: root.filtersVisible ? themeRef.accent : themeRef.textSecondary
                            }
                            
                            scale: filterHover.hovered ? themeRef.scaleHoverExtreme : 1.0
                            Behavior on scale { NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic } }
                        }
                }
            }
            
            // Header separator with gradient
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: themeRef.separatorWidth
                
                Rectangle {
                    anchors.left: parent.left
                    anchors.leftMargin: themeRef.pageMargin
                    anchors.right: parent.right
                    anchors.rightMargin: themeRef.pageMargin
                    height: themeRef.separatorWidth
                    
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: themeRef.accent }
                        GradientStop { position: 0.3; color: themeRef.border }
                        GradientStop { position: 1.0; color: themeRef.border }
                    }
                    opacity: themeRef.opacityDisabled
                }
            }
            
            // Image grid
            ImageGrid {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.leftMargin: themeRef.pageMargin
                Layout.rightMargin: themeRef.pageMargin
                Layout.topMargin: themeRef.spacingLg
                Layout.bottomMargin: themeRef.spacingLg
                model: imageModel
                themeRef: root.themeRef
                showNsfwImages: root.showNsfwImages
                isLoading: apiManager.isLoading
                
                onImageClicked: function(imageId, index) {
                    root.imageClicked(imageId, index)
                }
                
                onLoadMoreRequested: {
                    root.loadMoreRequested(root.searchNsfw)
                }
            }
        }
        
        // Filter sidebar
        Rectangle {
            id: filterSidebar
            Layout.preferredWidth: root.filtersVisible ? themeRef.filterPanelWidth : 0
            Layout.fillHeight: true
            color: themeRef.glass
            clip: true
            
            Behavior on Layout.preferredWidth {
                NumberAnimation { duration: themeRef.animNormal; easing.type: Easing.OutCubic }
            }
            
            // Left border with gradient
            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: themeRef.separatorWidth
                
                gradient: Gradient {
                    GradientStop { position: 0.0; color: themeRef.accent }
                    GradientStop { position: 0.2; color: themeRef.border }
                    GradientStop { position: 0.8; color: themeRef.border }
                    GradientStop { position: 1.0; color: themeRef.transparent }
                }
                opacity: themeRef.opacityMuted
            }
            
            TagSelector {
                anchors.fill: parent
                anchors.leftMargin: 1
                visible: root.filtersVisible
                themeRef: root.themeRef
                apiManagerRef: root.apiManagerRef
                
                onTagSelected: function(tag) {
                    if (userActionTracker) {
                        userActionTracker.recordUserAction("Tag filter selected", {
                            "tag": tag,
                            "type": "FilterChange"
                        })
                    }
                    imageModel.filterTag = tag
                }
                
                onApiSelected: function(api) {
                    if (userActionTracker) {
                        userActionTracker.recordUserAction("API filter selected", {
                            "api": api,
                            "type": "FilterChange"
                        })
                    }
                    imageModel.filterApi = api
                }
            }
        }
    }
    
    // Download progress bar
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: imageManager.isDownloading ? themeRef.spacingXs : 0
        color: themeRef.surface
        
        Behavior on height {
            NumberAnimation { duration: themeRef.animFast }
        }
        
        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: parent.width * imageManager.downloadProgress
            
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: themeRef.accent }
                GradientStop { position: 1.0; color: themeRef.secondary }
            }
            
            Behavior on width {
                NumberAnimation { duration: themeRef.animFast }
    }
}

        // Glow effect
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.top
            height: themeRef.spacingXl
            visible: imageManager.isDownloading
            
            gradient: Gradient {
                GradientStop { position: 0.0; color: themeRef.transparent }
                GradientStop { position: 1.0; color: themeRef.accentMuted }
            }
        }
    }
    
    // Empty state
    Column {
        anchors.centerIn: parent
        spacing: themeRef.spacingXl
        visible: imageModel.count === 0 && !apiManager.isLoading
        
        Icon {
            size: themeRef.iconXxl + themeRef.iconXl
            source: "resources/icons/image.svg"
            color: themeRef.textMuted
            anchors.horizontalCenter: parent.horizontalCenter
        }
        
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("No images yet")
            color: themeRef.textSecondary
            font.pixelSize: themeRef.fontSizeXl
            font.family: themeRef.fontSecondary
        }
        
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: qsTr("Images will load automatically as you scroll")
            color: themeRef.textMuted
            font.pixelSize: themeRef.fontSizeMd
            font.family: themeRef.fontSecondary
        }
    }
}
