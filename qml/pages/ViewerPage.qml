import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "../components"

Item {
    id: root
    
    required property QtObject themeRef
    property string imageId: ""
    property int imageIndex: -1
    property var imageInfo: imageId.length > 0 ? imageModel.getImage(imageIndex) : null
    
    signal closeRequested()
    signal navigateImage(int newIndex)
    
    // Background
    Rectangle {
        anchors.fill: parent
        color: themeRef.background
    }
    
    // Keyboard navigation
    focus: true
    Keys.onLeftPressed: navigatePrev()
    Keys.onRightPressed: navigateNext()
    Keys.onEscapePressed: closeRequested()
    Keys.onSpacePressed: {
        if (imageInfo && imageInfo.isGif) {
            animatedMainImage.playing = !animatedMainImage.playing
        }
    }
    
    function navigatePrev() {
        if (imageIndex > 0) {
            navigateImage(imageIndex - 1)
        }
    }
    
    function navigateNext() {
        if (imageIndex < imageModel.count - 1) {
            navigateImage(imageIndex + 1)
        } else if (settingsManager.slideshowEnabled) {
            // Loop to first image
            navigateImage(0)
        }
    }
    
    // Slideshow timer
    Timer {
        id: slideshowTimer
        interval: settingsManager.slideshowInterval * 1000
        running: settingsManager.slideshowEnabled && root.imageIndex >= 0
        repeat: true
        onTriggered: {
            root.navigateNext()
        }
    }
    
    // Reset timer when image changes
    onImageIndexChanged: {
        if (slideshowTimer.running) {
            slideshowTimer.restart()
        }
    }
    
    // File dialog for saving
    FolderDialog {
        id: saveDialog
        title: qsTr("Select folder to save image")
        onAccepted: {
            var folder = selectedFolder.toString().replace("file:///", "")
            var ext = root.imageInfo.isGif ? ".gif" : ".png"
            var filename = root.imageId + ext
            var fullPath = folder + "/" + filename
            imageManager.saveImageToFile(root.imageId, fullPath)
        }
    }
    
    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        
        // Header bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            color: themeRef.backgroundSecondary
            
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: themeRef.spacingMd
                anchors.rightMargin: themeRef.spacingMd
                spacing: themeRef.spacingMd
                
                // Close button
                Rectangle {
                    Layout.preferredWidth: 36
                    Layout.preferredHeight: 36
                    radius: 18
                    color: closeHover.hovered ? themeRef.backgroundHover : "transparent"
                    
                    HoverHandler { id: closeHover }
                    TapHandler { onTapped: root.closeRequested() }
                    
                    Text {
                        anchors.centerIn: parent
                        text: "←"
                        color: "#ffffff"
                        font.pixelSize: 18
                    }
                }
                
                // Image info
                Column {
                    Layout.fillWidth: true
                    spacing: 2
                    
                    Text {
                        text: root.imageInfo && root.imageInfo.sourceApi ? root.imageInfo.sourceApi : ""
                        color: "#ffffff"
                        font.pixelSize: themeRef.fontSizeMd
                        font.bold: true
                        font.family: themeRef.fontFamily
                    }
                    
                    Row {
                        spacing: themeRef.spacingSm
                        
                        // Show tags
                        Repeater {
                            model: {
                                if (root.imageInfo && root.imageInfo.tags && root.imageInfo.tags.length > 0) {
                                    return root.imageInfo.tags.slice(0, 3)
                                } else if (root.imageInfo && root.imageInfo.tag) {
                                    return [root.imageInfo.tag]
                                }
                                return []
                            }
                            
                            Rectangle {
                                height: 18
                                width: tagViewText.implicitWidth + themeRef.spacingSm
                                radius: 4
                                color: themeRef.accentMuted
                                
                                Text {
                                    id: tagViewText
                                    anchors.centerIn: parent
                                    text: modelData
                                    color: themeRef.accent
                                    font.pixelSize: 10
                                    font.family: themeRef.fontFamily
                                }
                            }
                        }
                    }
                }
                
                // Counter
                Rectangle {
                    Layout.preferredWidth: counterText.implicitWidth + themeRef.spacingLg
                    Layout.preferredHeight: 28
                    radius: 14
                    color: themeRef.backgroundTertiary
                    
                    Text {
                        id: counterText
                        anchors.centerIn: parent
                        text: (root.imageIndex + 1) + " / " + imageModel.count
                        color: "#cccccc"
                        font.pixelSize: themeRef.fontSizeSm
                        font.family: themeRef.fontFamily
                    }
                }
                
                // Action buttons
                Row {
                    spacing: themeRef.spacingSm
                    
                    // Favorite button
                    Rectangle {
                        width: 36
                        height: 36
                        radius: 18
                        color: favViewHover.hovered ? Qt.rgba(239/255, 68/255, 68/255, 0.2) : themeRef.backgroundTertiary
                        
                        HoverHandler { id: favViewHover }
                        TapHandler { onTapped: imageManager.toggleFavorite(root.imageId) }
                        
                        Text {
                            anchors.centerIn: parent
                            text: root.imageInfo && root.imageInfo.isFavorite ? "♥" : "♡"
                            color: root.imageInfo && root.imageInfo.isFavorite ? "#ef4444" : themeRef.textPrimary
                            font.pixelSize: 16
                        }
                    }
                    
                    // Download button
                    Rectangle {
                        width: 36
                        height: 36
                        radius: 18
                        color: downloadViewHover.hovered ? themeRef.accentMuted : themeRef.backgroundTertiary
                        
                        HoverHandler { id: downloadViewHover }
                        TapHandler { onTapped: saveDialog.open() }
                        
                        Text {
                            anchors.centerIn: parent
                            text: "↓"
                            color: downloadViewHover.hovered ? themeRef.accent : themeRef.textPrimary
                            font.pixelSize: 16
                            font.bold: true
                        }
                    }
                    
                    // Open in browser
                    Rectangle {
                        width: 36
                        height: 36
                        radius: 18
                        color: openHover.hovered ? themeRef.backgroundHover : themeRef.backgroundTertiary
                        
                        HoverHandler { id: openHover }
                        TapHandler { 
                            onTapped: {
                                if (root.imageInfo) {
                                    Qt.openUrlExternally(root.imageInfo.url)
                                }
                            }
                        }
                        
                        Text {
                            anchors.centerIn: parent
                            text: "↗"
                            color: "#ffffff"
                            font.pixelSize: 16
                        }
                    }
                    
                    // Slideshow button
                    Rectangle {
                        width: 36
                        height: 36
                        radius: 18
                        color: slideshowHover.hovered ? themeRef.accentMuted : (settingsManager.slideshowEnabled ? themeRef.accent : themeRef.backgroundTertiary)
                        
                        HoverHandler { id: slideshowHover }
                        TapHandler { 
                            onTapped: {
                                settingsManager.slideshowEnabled = !settingsManager.slideshowEnabled
                            }
                        }
                        
                        Text {
                            anchors.centerIn: parent
                            text: settingsManager.slideshowEnabled ? "⏸" : "▶"
                            color: "#ffffff"
                            font.pixelSize: 14
                        }
                    }
                }
            }
        }
        
        // Image viewer area with info panel
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0
            
            // Main image area
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                
                // Navigation areas
                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 80
                    color: prevHover.hovered ? Qt.rgba(0, 0, 0, 0.3) : "transparent"
                    visible: root.imageIndex > 0
                    z: 10
                    
                    HoverHandler { id: prevHover }
                    TapHandler { onTapped: root.navigatePrev() }
                    
                    Text {
                        anchors.centerIn: parent
                        text: "‹"
                        color: "#ffffff"
                        font.pixelSize: 48
                        opacity: prevHover.hovered ? 1 : 0.3
                    }
                }
                
                Rectangle {
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 80
                    color: nextHover.hovered ? Qt.rgba(0, 0, 0, 0.3) : "transparent"
                    visible: root.imageIndex < imageModel.count - 1
                    z: 10
                    
                    HoverHandler { id: nextHover }
                    TapHandler { onTapped: root.navigateNext() }
                    
                    Text {
                        anchors.centerIn: parent
                        text: "›"
                        color: "#ffffff"
                        font.pixelSize: 48
                        opacity: nextHover.hovered ? 1 : 0.3
                    }
                }
            
            // Main image
            Flickable {
                id: flickable
                anchors.fill: parent
                anchors.margins: themeRef.spacingLg
                contentWidth: Math.max(imageContainer.width, width)
                contentHeight: Math.max(imageContainer.height, height)
                clip: true
                
                Item {
                    id: imageContainer
                    width: Math.max(currentImage.paintedWidth * currentImage.scale, flickable.width)
                    height: Math.max(currentImage.paintedHeight * currentImage.scale, flickable.height)
                    
                    property bool isGif: root.imageInfo && root.imageInfo.isGif ? true : false
                    property Item currentImage: isGif ? animatedMainImage : mainImage
                    
                    // Static Image
                    Image {
                        id: mainImage
                        anchors.centerIn: parent
                        source: !imageContainer.isGif && root.imageInfo && root.imageInfo.url ? root.imageInfo.url : ""
                        fillMode: Image.PreserveAspectFit
                        width: flickable.width
                        height: flickable.height
                        asynchronous: true
                        visible: !imageContainer.isGif
                        
                        property real minScale: 1.0
                        property real maxScale: 4.0
                        
                        Behavior on scale {
                            NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
                        }
                        
                        TapHandler {
                            onDoubleTapped: mainImage.scale = mainImage.scale > 1 ? 1 : 2
                        }
                        
                        PinchHandler {
                            target: mainImage
                            minimumScale: mainImage.minScale
                            maximumScale: mainImage.maxScale
                        }
                        
                        WheelHandler {
                            onWheel: function(event) {
                                var delta = event.angleDelta.y / 120
                                var newScale = mainImage.scale + delta * 0.2
                                mainImage.scale = Math.max(mainImage.minScale, Math.min(mainImage.maxScale, newScale))
                            }
                        }
                    }
                    
                    // Animated GIF
                    AnimatedImage {
                        id: animatedMainImage
                        anchors.centerIn: parent
                        source: imageContainer.isGif && root.imageInfo && root.imageInfo.url ? root.imageInfo.url : ""
                        fillMode: Image.PreserveAspectFit
                        width: flickable.width
                        height: flickable.height
                        asynchronous: true
                        visible: imageContainer.isGif
                        playing: imageContainer.isGif && settingsManager.autoplayGif
                        
                        property real minScale: 1.0
                        property real maxScale: 4.0
                        
                        Behavior on scale {
                            NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
                        }
                        
                        TapHandler {
                            onDoubleTapped: animatedMainImage.scale = animatedMainImage.scale > 1 ? 1 : 2
                            onTapped: animatedMainImage.playing = !animatedMainImage.playing
                        }
                        
                        PinchHandler {
                            target: animatedMainImage
                            minimumScale: animatedMainImage.minScale
                            maximumScale: animatedMainImage.maxScale
                        }
                        
                        WheelHandler {
                            onWheel: function(event) {
                                var delta = event.angleDelta.y / 120
                                var newScale = animatedMainImage.scale + delta * 0.2
                                animatedMainImage.scale = Math.max(animatedMainImage.minScale, Math.min(animatedMainImage.maxScale, newScale))
                            }
                        }
                    }
                }
            }
            
            // Play/Pause indicator for GIF
            Rectangle {
                anchors.bottom: parent.bottom
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottomMargin: themeRef.spacingXl
                width: playPauseText.implicitWidth + themeRef.spacingLg
                height: 32
                radius: 16
                color: Qt.rgba(0, 0, 0, 0.6)
                visible: imageContainer.isGif
                z: 5
                
                Row {
                    anchors.centerIn: parent
                    spacing: themeRef.spacingSm
                    
                    Text {
                        text: animatedMainImage.playing ? "▶" : "⏸"
                        color: "#ffffff"
                        font.pixelSize: 12
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        id: playPauseText
                        text: animatedMainImage.playing ? qsTr("Playing") : qsTr("Paused")
                        color: "#cccccc"
                        font.pixelSize: themeRef.fontSizeSm
                        font.family: themeRef.fontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            // Slideshow indicator
            Rectangle {
                anchors.bottom: parent.bottom
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottomMargin: imageContainer.isGif ? 80 : themeRef.spacingXl
                width: slideshowIndicatorText.implicitWidth + themeRef.spacingLg
                height: 32
                radius: 16
                color: Qt.rgba(0, 0, 0, 0.7)
                visible: settingsManager.slideshowEnabled
                z: 5
                
                Row {
                    anchors.centerIn: parent
                    spacing: themeRef.spacingSm
                    
                    Text {
                        text: "▶"
                        color: themeRef.accent
                        font.pixelSize: 12
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        id: slideshowIndicatorText
                        text: qsTr("Slideshow: %1s").arg(settingsManager.slideshowInterval)
                        color: "#ffffff"
                        font.pixelSize: themeRef.fontSizeSm
                        font.family: themeRef.fontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
            
            // Loading indicator
            LoadingIndicator {
                anchors.centerIn: parent
                size: 64
                running: imageContainer.isGif ? 
                         animatedMainImage.status === AnimatedImage.Loading : 
                         mainImage.status === Image.Loading
                visible: running
                themeRef: root.themeRef
            }
            
            // Error state
            Column {
                anchors.centerIn: parent
                spacing: themeRef.spacingMd
                visible: imageContainer.isGif ? 
                         animatedMainImage.status === AnimatedImage.Error : 
                         mainImage.status === Image.Error
                
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: ":("
                    color: themeRef.error
                    font.pixelSize: 48
                }
                
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Failed to load image")
                    color: "#cccccc"
                    font.pixelSize: themeRef.fontSizeLg
                    font.family: themeRef.fontFamily
                }
            }
            }
            
            // Info panel separator
            Rectangle {
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                color: themeRef.border
            }
            
            // Info panel
            Rectangle {
                Layout.preferredWidth: 300
                Layout.fillHeight: true
                color: themeRef.backgroundSecondary
                clip: true
                
                ScrollView {
                    anchors.fill: parent
                    anchors.margins: themeRef.spacingLg
                    contentWidth: availableWidth
                    clip: true
                    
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
                        width: parent.width
                        spacing: themeRef.spacingLg
                        
                        // Title
                        Text {
                            text: qsTr("Image Information")
                            color: "#ffffff"
                            font.pixelSize: themeRef.fontSizeXl
                            font.bold: true
                            font.family: themeRef.fontFamily
                        }
                        
                        // Separator
                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: themeRef.border
                        }
                        
                        // Resolution
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingXs
                            
                            Text {
                                text: qsTr("Resolution")
                                color: "#cccccc"
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontFamily
                            }
                            
                            Text {
                                text: root.imageInfo && root.imageInfo.imageWidth && root.imageInfo.imageHeight ? 
                                      root.imageInfo.imageWidth + " × " + root.imageInfo.imageHeight : 
                                      qsTr("Unknown")
                                color: "#ffffff"
                                font.pixelSize: themeRef.fontSizeMd
                                font.family: themeRef.fontFamily
                            }
                        }
                        
                        // Format
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingXs
                            
                            Text {
                                text: qsTr("Format")
                                color: "#cccccc"
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontFamily
                            }
                            
                            Text {
                                text: root.imageInfo && root.imageInfo.isGif ? "GIF" : 
                                      (root.imageInfo && root.imageInfo.url ? 
                                       root.imageInfo.url.split('.').pop().split('?')[0].toUpperCase() : 
                                       "Unknown")
                                color: "#ffffff"
                                font.pixelSize: themeRef.fontSizeMd
                                font.family: themeRef.fontFamily
                            }
                        }
                        
                        // Source API
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingXs
                            
                            Text {
                                text: qsTr("Source")
                                color: "#cccccc"
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontFamily
                            }
                            
                            Text {
                                text: root.imageInfo && root.imageInfo.sourceApi ? root.imageInfo.sourceApi : qsTr("Unknown")
                                color: "#ffffff"
                                font.pixelSize: themeRef.fontSizeMd
                                font.family: themeRef.fontFamily
                            }
                        }
                        
                        // Primary tag
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingXs
                            visible: root.imageInfo && root.imageInfo.tag
                            
                            Text {
                                text: qsTr("Primary Tag")
                                color: "#cccccc"
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontFamily
                            }
                            
                            Rectangle {
                                Layout.preferredWidth: tagText.implicitWidth + themeRef.spacingMd
                                Layout.preferredHeight: 28
                                radius: themeRef.radiusSm
                                color: themeRef.accentMuted
                                
                                Text {
                                    id: tagText
                                    anchors.centerIn: parent
                                    text: root.imageInfo ? root.imageInfo.tag : ""
                                    color: themeRef.accent
                                    font.pixelSize: themeRef.fontSizeSm
                                    font.family: themeRef.fontFamily
                                }
                            }
                        }
                        
                        // Additional tags
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingXs
                            visible: root.imageInfo && root.imageInfo.tags && root.imageInfo.tags.length > 0
                            
                            Text {
                                text: qsTr("Tags")
                                color: "#cccccc"
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontFamily
                            }
                            
                            Flow {
                                Layout.fillWidth: true
                                spacing: themeRef.spacingSm
                                
                                Repeater {
                                    model: root.imageInfo && root.imageInfo.tags ? root.imageInfo.tags : []
                                    
                                    Rectangle {
                                        width: tagItemText.implicitWidth + themeRef.spacingMd
                                        height: 24
                                        radius: themeRef.radiusSm
                                        color: themeRef.backgroundTertiary
                                        
                                        Text {
                                            id: tagItemText
                                            anchors.centerIn: parent
                                            text: modelData
                                            color: "#ffffff"
                                            font.pixelSize: themeRef.fontSizeXs
                                            font.family: themeRef.fontFamily
                                        }
                                    }
                                }
                            }
                        }
                        
                        // Cache status
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingXs
                            
                            Text {
                                text: qsTr("Status")
                                color: "#cccccc"
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontFamily
                            }
                            
                            Rectangle {
                                Layout.preferredWidth: statusText.implicitWidth + themeRef.spacingMd
                                Layout.preferredHeight: 24
                                radius: themeRef.radiusSm
                                color: root.imageInfo && root.imageInfo.isCached ? themeRef.success : themeRef.warning
                                opacity: 0.8
                                
                                Text {
                                    id: statusText
                                    anchors.centerIn: parent
                                    text: root.imageInfo && root.imageInfo.isCached ? qsTr("Cached") : qsTr("Not cached")
                                    color: "#ffffff"
                                    font.pixelSize: themeRef.fontSizeXs
                                    font.family: themeRef.fontFamily
                                }
                            }
                        }
                        
                        // URL section
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingXs
                            visible: root.imageInfo && root.imageInfo.url
                            
                            Text {
                                text: qsTr("URL")
                                color: "#cccccc"
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontFamily
                            }
                            
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: Math.max(60, urlText.implicitHeight + themeRef.spacingMd)
                                radius: themeRef.radiusSm
                                color: themeRef.backgroundTertiary
                                
                                TextEdit {
                                    id: urlText
                                    anchors.fill: parent
                                    anchors.margins: themeRef.spacingSm
                                    text: root.imageInfo ? root.imageInfo.url : ""
                                    color: "#cccccc"
                                    font.pixelSize: themeRef.fontSizeXs
                                    font.family: themeRef.fontFamily
                                    wrapMode: TextEdit.Wrap
                                    readOnly: true
                                    selectByMouse: true
                                }
                            }
                        }
                        
                        // Spacer
                        Item { Layout.fillHeight: true }
                    }
                }
            }
        }
        
        // Bottom info bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            color: themeRef.backgroundSecondary
            
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: themeRef.spacingMd
                anchors.rightMargin: themeRef.spacingMd
                spacing: themeRef.spacingMd
                
                Text {
                    Layout.fillWidth: true
                    text: root.imageInfo && root.imageInfo.url ? root.imageInfo.url : ""
                    color: "#999999"
                    font.pixelSize: themeRef.fontSizeXs
                    font.family: themeRef.fontFamily
                    elide: Text.ElideMiddle
                }
                
                Rectangle {
                    Layout.preferredWidth: 40
                    Layout.preferredHeight: 20
                    radius: 4
                    color: themeRef.secondary
                    visible: root.imageInfo && root.imageInfo.isGif ? true : false
                    
                    Text {
                        anchors.centerIn: parent
                        text: "GIF"
                        color: "#ffffff"
                        font.pixelSize: 10
                        font.bold: true
                    }
                }
                
                Rectangle {
                    Layout.preferredWidth: cachedText.implicitWidth + themeRef.spacingSm
                    Layout.preferredHeight: 20
                    radius: 4
                    color: root.imageInfo && root.imageInfo.isCached ? themeRef.success : themeRef.warning
                    opacity: 0.8
                    
                    Text {
                        id: cachedText
                        anchors.centerIn: parent
                        text: root.imageInfo && root.imageInfo.isCached ? qsTr("Cached") : qsTr("Loading")
                        color: "#ffffff"
                        font.pixelSize: 10
                    }
                }
            }
        }
    }
}
