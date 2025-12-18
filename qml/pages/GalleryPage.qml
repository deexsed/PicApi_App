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
    signal refreshRequested(bool nsfw)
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
                GradientStop { position: 1.0; color: "transparent" }
            }
        }
    }
    
    RowLayout {
        anchors.fill: parent
        spacing: 0
        
        // Main content area
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0
            
            // Header
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: themeRef.pageHeaderHeight
                color: "transparent"
                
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
                                    font.letterSpacing: 1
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
                    
                    // Image size selector
                    Row {
                        spacing: themeRef.spacingXs
                        
                        Rectangle {
                            width: row.width + themeRef.spacingSm
                            height: themeRef.buttonHeightMd
                            radius: themeRef.radiusMd
                            color: themeRef.surface
                            border.width: 1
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
                                               (sizeHover.hovered ? themeRef.surfaceHover : "transparent")
                                
                                HoverHandler { id: sizeHover }
                                TapHandler { onTapped: settingsManager.imageSize = modelData.id }
                                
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
                        width: 1
                        height: themeRef.buttonHeightSm
                        color: themeRef.border
                    }
                    
                    // NSFW controls
                    Row {
                        spacing: themeRef.spacingSm
                        
                        // Search NSFW toggle
                        Rectangle {
                            width: nsfwSearchRow.width + themeRef.spacingMd * 2
                            height: themeRef.buttonHeightMd
                            radius: themeRef.radiusMd
                            color: root.searchNsfw ? themeRef.error : themeRef.surface
                            border.width: 1
                            border.color: root.searchNsfw ? themeRef.error : themeRef.border
                            
                            HoverHandler { id: nsfwSearchHover }
                            TapHandler { onTapped: root.searchNsfw = !root.searchNsfw }
                            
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
                            
                            scale: nsfwSearchHover.hovered ? 1.02 : 1.0
                            Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                        }
                        
                        // Show/Hide NSFW button
                        Rectangle {
                            width: nsfwShowRow.width + themeRef.spacingMd * 2
                            height: themeRef.buttonHeightMd
                            radius: themeRef.radiusMd
                            color: root.showNsfwImages ? themeRef.warning : themeRef.surface
                            border.width: 1
                            border.color: root.showNsfwImages ? themeRef.warning : themeRef.border
                            visible: imageModel.hasNsfwImages
                            
                            HoverHandler { id: nsfwShowHover }
                            TapHandler { onTapped: root.showNsfwImages = !root.showNsfwImages }
                            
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
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }
                            
                            scale: nsfwShowHover.hovered ? 1.02 : 1.0
                            Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                        }
                    }
                    
                    // Separator
                    Rectangle { 
                        width: 1
                        height: themeRef.buttonHeightSm
                        color: themeRef.border
                    }
                    
                    // Action buttons row
                    Row {
                        spacing: themeRef.spacingSm
                    
                    // Refresh button
                    Rectangle {
                            width: refreshRow.width + themeRef.spacingLg * 2
                            height: themeRef.buttonHeightMd
                        radius: themeRef.radiusMd
                            opacity: apiManager.isLoading ? 0.8 : 1
                        
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0.0; color: refreshHover.hovered ? themeRef.accentHover : themeRef.accent }
                                GradientStop { position: 1.0; color: refreshHover.hovered ? themeRef.accentHover : themeRef.gradientPrimaryEnd }
                            }
                            
                            layer.enabled: refreshHover.hovered
                            layer.effect: MultiEffect {
                                shadowEnabled: true
                                shadowColor: themeRef.accent
                                shadowBlur: 0.4
                                shadowOpacity: 0.3
                                shadowVerticalOffset: 2
                        }
                        
                        HoverHandler { id: refreshHover; enabled: !apiManager.isLoading }
                        TapHandler { enabled: !apiManager.isLoading; onTapped: root.refreshRequested(root.searchNsfw) }
                        
                        Row {
                            id: refreshRow
                            anchors.centerIn: parent
                            spacing: themeRef.spacingSm
                            
                            Item {
                                    width: themeRef.iconSm
                                    height: themeRef.iconSm
                                anchors.verticalCenter: parent.verticalCenter
                                
                                LoadingIndicator {
                                    anchors.fill: parent
                                        size: themeRef.iconSm
                                    running: apiManager.isLoading
                                    themeRef: root.themeRef
                                    indicatorColor: themeRef.textOnAccent
                                    visible: apiManager.isLoading
                                }
                                
                                    Icon {
                                        anchors.centerIn: parent
                                        size: themeRef.iconSm
                                        source: "resources/icons/refresh.svg"
                                        color: themeRef.textOnAccent
                                    visible: !apiManager.isLoading
                                }
                            }
                            
                            Text {
                                text: apiManager.isLoading ? qsTr("Loading...") : qsTr("Refresh")
                                    color: themeRef.textOnAccent
                                font.pixelSize: themeRef.fontSizeSm
                                    font.weight: Font.DemiBold
                                    font.family: themeRef.fontSecondary
                                anchors.verticalCenter: parent.verticalCenter
                                }
                            }
                            
                            scale: refreshHover.hovered ? 1.02 : 1.0
                            Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                    }
                    
                    // Filter toggle
                    Rectangle {
                            width: themeRef.buttonHeightMd
                            height: themeRef.buttonHeightMd
                        radius: themeRef.radiusMd
                        color: root.filtersVisible ? themeRef.accentMuted : 
                                   (filterHover.hovered ? themeRef.surfaceHover : themeRef.surface)
                            border.width: root.filtersVisible ? 2 : 1
                            border.color: root.filtersVisible ? themeRef.accent : themeRef.border
                        
                        HoverHandler { id: filterHover }
                        TapHandler { onTapped: root.filtersVisible = !root.filtersVisible }
                        
                            Icon {
                            anchors.centerIn: parent
                                size: themeRef.iconSm
                                source: root.filtersVisible ? "resources/icons/layers.svg" : "resources/icons/filter.svg"
                                color: root.filtersVisible ? themeRef.accent : themeRef.textSecondary
                                }
                            
                            scale: filterHover.hovered ? 1.05 : 1.0
                            Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                        }
                    }
                }
            }
            
            // Header separator with gradient
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                
                Rectangle {
                    anchors.left: parent.left
                    anchors.leftMargin: themeRef.pageMargin
                    anchors.right: parent.right
                    anchors.rightMargin: themeRef.pageMargin
                    height: 1
                    
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: themeRef.accent }
                        GradientStop { position: 0.3; color: themeRef.border }
                        GradientStop { position: 1.0; color: themeRef.border }
                    }
                    opacity: 0.5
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
                width: 1
                
                gradient: Gradient {
                    GradientStop { position: 0.0; color: themeRef.accent }
                    GradientStop { position: 0.2; color: themeRef.border }
                    GradientStop { position: 0.8; color: themeRef.border }
                    GradientStop { position: 1.0; color: "transparent" }
                }
                opacity: 0.6
            }
            
            TagSelector {
                anchors.fill: parent
                anchors.leftMargin: 1
                visible: root.filtersVisible
                themeRef: root.themeRef
                apiManagerRef: root.apiManagerRef
                
                onTagSelected: function(tag) {
                    imageModel.filterTag = tag
                }
                
                onApiSelected: function(api) {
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
                GradientStop { position: 0.0; color: "transparent" }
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
            text: qsTr("Click Refresh to load images from APIs")
            color: themeRef.textMuted
            font.pixelSize: themeRef.fontSizeMd
            font.family: themeRef.fontSecondary
        }
        
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: loadEmptyRow.width + themeRef.spacingXxl * 2
            height: themeRef.buttonHeightLg
            radius: themeRef.radiusMd
            
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: emptyLoadHover.hovered ? themeRef.accentHover : themeRef.accent }
                GradientStop { position: 1.0; color: emptyLoadHover.hovered ? themeRef.accentHover : themeRef.gradientPrimaryEnd }
            }
            
            HoverHandler { id: emptyLoadHover }
            TapHandler { onTapped: root.refreshRequested(root.searchNsfw) }
            
            Row {
                id: loadEmptyRow
                anchors.centerIn: parent
                spacing: themeRef.spacingMd
                
                Icon {
                    size: themeRef.iconMd
                    source: "resources/icons/refresh.svg"
                    color: themeRef.textOnAccent
                    anchors.verticalCenter: parent.verticalCenter
                }
                
                Text {
                    text: qsTr("Load Images")
                    color: themeRef.textOnAccent
                    font.pixelSize: themeRef.fontSizeMd
                    font.bold: true
                    font.family: themeRef.fontSecondary
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
            
            scale: emptyLoadHover.hovered ? 1.03 : 1.0
            Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
        }
    }
}
