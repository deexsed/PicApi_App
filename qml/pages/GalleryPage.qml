import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root
    
    required property QtObject themeRef
    property bool filtersVisible: false
    
    signal imageClicked(string imageId, int index)
    signal refreshRequested()
    
    // Background
    Rectangle {
        anchors.fill: parent
        color: themeRef.background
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
                Layout.preferredHeight: 64
                color: "transparent"
                
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: themeRef.spacingXl
                    anchors.rightMargin: themeRef.spacingXl
                    spacing: themeRef.spacingMd
                    
                    // Title section
                    Column {
                        spacing: 2
                        
                        Text {
                            text: qsTr("Gallery")
                            color: "#ffffff"
                            font.pixelSize: themeRef.fontSizeXl
                            font.bold: true
                            font.family: themeRef.fontFamily
                        }
                        
                        Text {
                            text: qsTr("%1 images").arg(imageModel.count)
                            color: "#cccccc"
                            font.pixelSize: themeRef.fontSizeSm
                            font.family: themeRef.fontFamily
                        }
                    }
                    
                    Item { Layout.fillWidth: true }
                    
                    // Image size selector
                    Row {
                        spacing: themeRef.spacingXs
                        
                        Repeater {
                            model: [
                                { id: "small", label: "S" },
                                { id: "normal", label: "M" },
                                { id: "large", label: "L" }
                            ]
                            
                            Rectangle {
                                width: 32
                                height: 32
                                radius: themeRef.radiusSm
                                color: settingsManager.imageSize === modelData.id ? themeRef.accent : 
                                       (sizeHover.hovered ? themeRef.backgroundHover : themeRef.backgroundTertiary)
                                
                                HoverHandler { id: sizeHover }
                                TapHandler { onTapped: settingsManager.imageSize = modelData.id }
                                
                                Text {
                                    anchors.centerIn: parent
                                    text: modelData.label
                                    color: "#ffffff"
                                    font.pixelSize: themeRef.fontSizeSm
                                    font.bold: true
                                    font.family: themeRef.fontFamily
                                }
                            }
                        }
                    }
                    
                    Rectangle { width: 1; height: 24; color: themeRef.border }
                    
                    // Refresh button
                    Rectangle {
                        Layout.preferredWidth: refreshRow.width + themeRef.spacingLg * 2
                        Layout.preferredHeight: 36
                        radius: themeRef.radiusMd
                        opacity: apiManager.isLoading ? 0.7 : 1
                        
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0.0; color: refreshHover.hovered ? themeRef.accentHover : themeRef.accent }
                            GradientStop { position: 1.0; color: refreshHover.hovered ? "#ffaa00" : "#ff9500" }
                        }
                        
                        HoverHandler { id: refreshHover; enabled: !apiManager.isLoading }
                        TapHandler { enabled: !apiManager.isLoading; onTapped: root.refreshRequested() }
                        
                        Row {
                            id: refreshRow
                            anchors.centerIn: parent
                            spacing: themeRef.spacingSm
                            
                            Item {
                                width: 16; height: 16
                                anchors.verticalCenter: parent.verticalCenter
                                
                                LoadingIndicator {
                                    anchors.fill: parent
                                    size: 16
                                    running: apiManager.isLoading
                                    themeRef: root.themeRef
                                    indicatorColor: themeRef.textOnAccent
                                    visible: apiManager.isLoading
                                }
                                
                                // Refresh icon drawn
                                Canvas {
                                    anchors.fill: parent
                                    visible: !apiManager.isLoading
                                    onPaint: {
                                        var ctx = getContext("2d")
                                        ctx.reset()
                                        ctx.strokeStyle = "#ffffff"
                                        ctx.lineWidth = 2
                                        ctx.lineCap = "round"
                                        
                                        ctx.beginPath()
                                        ctx.arc(8, 8, 5, -0.5, 4)
                                        ctx.stroke()
                                        
                                        // Arrow
                                        ctx.beginPath()
                                        ctx.moveTo(11, 2)
                                        ctx.lineTo(14, 5)
                                        ctx.lineTo(11, 8)
                                        ctx.stroke()
                                    }
                                    Component.onCompleted: requestPaint()
                                }
                            }
                            
                            Text {
                                text: apiManager.isLoading ? qsTr("Loading...") : qsTr("Refresh")
                                color: "#ffffff"
                                font.pixelSize: themeRef.fontSizeSm
                                font.bold: true
                                font.family: themeRef.fontFamily
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                    }
                    
                    // Clear button
                    Rectangle {
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36
                        radius: themeRef.radiusMd
                        color: clearHover.hovered ? themeRef.error : themeRef.backgroundTertiary
                        visible: imageModel.count > 0
                        
                        HoverHandler { id: clearHover }
                        TapHandler { onTapped: imageManager.clearAllImages() }
                        
                        Text {
                            anchors.centerIn: parent
                            text: "×"
                            color: "#ffffff"
                            font.pixelSize: 18
                            font.bold: true
                        }
                    }
                    
                    // Filter toggle
                    Rectangle {
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36
                        radius: themeRef.radiusMd
                        color: root.filtersVisible ? themeRef.accentMuted : 
                               (filterHover.hovered ? themeRef.backgroundHover : themeRef.backgroundTertiary)
                        border.width: root.filtersVisible ? 2 : 0
                        border.color: themeRef.accent
                        
                        HoverHandler { id: filterHover }
                        TapHandler { onTapped: root.filtersVisible = !root.filtersVisible }
                        
                        // Filter icon
                        Column {
                            anchors.centerIn: parent
                            spacing: 2
                            
                            Repeater {
                                model: 3
                                Rectangle {
                                    width: 12
                                    height: 2
                                    radius: 1
                                    color: root.filtersVisible ? themeRef.accent : themeRef.textPrimary
                                }
                            }
                        }
                    }
                }
            }
            
            // Separator
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                Layout.leftMargin: themeRef.spacingXl
                Layout.rightMargin: themeRef.spacingXl
                color: themeRef.border
            }
            
            // Image grid
            ImageGrid {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: themeRef.spacingMd
                model: imageModel
                themeRef: root.themeRef
                
                onImageClicked: function(imageId, index) {
                    root.imageClicked(imageId, index)
                }
            }
        }
        
        // Filter sidebar
        Rectangle {
            id: filterSidebar
            Layout.preferredWidth: root.filtersVisible ? themeRef.filterPanelWidth : 0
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
            
            TagSelector {
                anchors.fill: parent
                anchors.leftMargin: 1
                visible: root.filtersVisible
                themeRef: root.themeRef
                
                // Filtering only applies to already loaded images, no API requests
                onTagSelected: function(tag) {
                    imageModel.filterTag = tag  // Only filters existing images
                }
                
                onApiSelected: function(api) {
                    imageModel.filterApi = api  // Only filters existing images
                }
            }
        }
    }
    
    // Download progress bar
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 3
        color: themeRef.backgroundTertiary
        visible: imageManager.isDownloading
        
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
        }
    }
}

