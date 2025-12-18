import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtQuick.Effects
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
            navigateImage(0)
        }
    }
    
    // Slideshow timer
    Timer {
        id: slideshowTimer
        interval: settingsManager.slideshowInterval * 1000
        running: settingsManager.slideshowEnabled && root.imageIndex >= 0
        repeat: true
        onTriggered: root.navigateNext()
    }
    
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
        
        // Header bar with glass effect
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: themeRef.headerHeight
            color: themeRef.glass
            
            // Bottom border with gradient
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: themeRef.accent }
                    GradientStop { position: 0.2; color: themeRef.border }
                    GradientStop { position: 1.0; color: themeRef.border }
                }
                opacity: 0.5
            }
            
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: themeRef.pageMargin
                anchors.rightMargin: themeRef.pageMargin
                spacing: themeRef.spacingMd
                
                // Close button
                Rectangle {
                    Layout.preferredWidth: themeRef.buttonHeightMd
                    Layout.preferredHeight: themeRef.buttonHeightMd
                    radius: themeRef.radiusMd
                    color: closeHover.hovered ? themeRef.surfaceHover : "transparent"
                    border.width: closeHover.hovered ? 1 : 0
                    border.color: themeRef.border
                    
                    HoverHandler { id: closeHover }
                    TapHandler { onTapped: root.closeRequested() }
                    
                    Icon {
                        anchors.centerIn: parent
                        size: themeRef.iconMd
                        source: "resources/icons/back.svg"
                        color: closeHover.hovered ? themeRef.accent : themeRef.textPrimary
                    }
                }
                
                // Separator
                Rectangle { width: 1; height: themeRef.buttonHeightSm; color: themeRef.border }
                
                // Image info
                Column {
                    Layout.fillWidth: true
                    spacing: 4
                    
                    Text {
                        text: root.imageInfo && root.imageInfo.sourceApi ? root.imageInfo.sourceApi : ""
                        color: themeRef.textPrimary
                        font.pixelSize: themeRef.fontSizeMd
                        font.bold: true
                        font.family: themeRef.fontSecondary
                    }
                    
                    Row {
                        spacing: themeRef.spacingSm
                        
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
                                height: 20
                                width: tagViewText.implicitWidth + themeRef.spacingSm
                                radius: themeRef.radiusXs
                                color: themeRef.accentMuted
                                border.width: 1
                                border.color: Qt.rgba(1, 0.88, 0, 0.3)
                                
                                Text {
                                    id: tagViewText
                                    anchors.centerIn: parent
                                    text: modelData
                                    color: themeRef.accent
                                    font.pixelSize: themeRef.fontSizeXs
                                    font.family: themeRef.fontMono
                                }
                            }
                        }
                    }
                }
                
                // Counter with modern styling
                Rectangle {
                    Layout.preferredWidth: counterText.implicitWidth + themeRef.spacingXl
                    Layout.preferredHeight: themeRef.buttonHeightSm
                    radius: themeRef.radiusMd
                    color: themeRef.surface
                    border.width: 1
                    border.color: themeRef.border
                    
                    Row {
                        anchors.centerIn: parent
                        spacing: themeRef.spacingXs
                        
                        Text {
                            id: counterText
                            text: (root.imageIndex + 1).toString()
                            color: themeRef.accent
                            font.pixelSize: themeRef.fontSizeMd
                            font.bold: true
                            font.family: themeRef.fontMono
                        }
                        
                        Text {
                            text: "/" + imageModel.count
                            color: themeRef.textMuted
                            font.pixelSize: themeRef.fontSizeMd
                            font.family: themeRef.fontMono
                        }
                    }
                }
                
                Rectangle { width: 1; height: themeRef.buttonHeightSm; color: themeRef.border }
                
                // Action buttons
                Row {
                    spacing: themeRef.spacingSm
                    
                    // Favorite button
                    Rectangle {
                        width: themeRef.buttonHeightMd
                        height: themeRef.buttonHeightMd
                        radius: themeRef.radiusMd
                        color: favViewHover.hovered ? themeRef.rubyMuted : themeRef.surface
                        border.width: root.imageInfo && root.imageInfo.isFavorite ? 2 : 1
                        border.color: root.imageInfo && root.imageInfo.isFavorite ? themeRef.ruby : themeRef.border
                        
                        HoverHandler { id: favViewHover }
                        TapHandler { onTapped: imageManager.toggleFavorite(root.imageId) }
                        
                        Icon {
                            anchors.centerIn: parent
                            size: themeRef.iconSm
                            source: "resources/icons/heart.svg"
                            color: root.imageInfo && root.imageInfo.isFavorite ? themeRef.rubyHover : themeRef.textSecondary
                        }
                        
                        scale: favViewHover.hovered ? 1.05 : 1.0
                        Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                    }
                    
                    // Download/Save button
                    Rectangle {
                        width: themeRef.buttonHeightMd
                        height: themeRef.buttonHeightMd
                        radius: themeRef.radiusMd
                        color: downloadViewHover.hovered ? themeRef.accentMuted : themeRef.surface
                        border.width: 1
                        border.color: downloadViewHover.hovered ? themeRef.accent : themeRef.border
                        
                        HoverHandler { id: downloadViewHover }
                        TapHandler { onTapped: saveDialog.open() }
                        
                        Icon {
                            anchors.centerIn: parent
                            size: themeRef.iconSm
                            source: "resources/icons/save.svg"
                            color: downloadViewHover.hovered ? themeRef.accent : themeRef.textSecondary
                        }
                        
                        ToolTip {
                            visible: downloadViewHover.hovered
                            text: qsTr("Save image")
                            delay: 500
                        }
                        
                        scale: downloadViewHover.hovered ? 1.05 : 1.0
                        Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                    }
                    
                    // Open folder (to see saved location)
                    Rectangle {
                        width: themeRef.buttonHeightMd
                        height: themeRef.buttonHeightMd
                        radius: themeRef.radiusMd
                        color: folderHover.hovered ? themeRef.surfaceHover : themeRef.surface
                        border.width: 1
                        border.color: themeRef.border
                        
                        HoverHandler { id: folderHover }
                        TapHandler { onTapped: saveDialog.open() }
                        
                        Icon {
                            anchors.centerIn: parent
                            size: themeRef.iconSm
                            source: "resources/icons/folder.svg"
                            color: themeRef.textSecondary
                        }
                        
                        ToolTip {
                            visible: folderHover.hovered
                            text: qsTr("Select folder")
                            delay: 500
                        }
                    }
                    
                    // Open in browser
                    Rectangle {
                        width: themeRef.buttonHeightMd
                        height: themeRef.buttonHeightMd
                        radius: themeRef.radiusMd
                        color: openHover.hovered ? themeRef.surfaceHover : themeRef.surface
                        border.width: 1
                        border.color: themeRef.border
                        
                        HoverHandler { id: openHover }
                        TapHandler { 
                            onTapped: {
                                if (root.imageInfo) {
                                    Qt.openUrlExternally(root.imageInfo.url)
                                }
                            }
                        }
                        
                        Icon {
                            anchors.centerIn: parent
                            size: themeRef.iconSm
                            source: "resources/icons/external-link.svg"
                            color: themeRef.textSecondary
                        }
                    }
                    
                    // Slideshow button
                    Rectangle {
                        width: themeRef.buttonHeightMd
                        height: themeRef.buttonHeightMd
                        radius: themeRef.radiusMd
                        color: settingsManager.slideshowEnabled ? themeRef.accent : 
                               (slideshowHover.hovered ? themeRef.surfaceHover : themeRef.surface)
                        border.width: settingsManager.slideshowEnabled ? 0 : 1
                        border.color: themeRef.border
                        
                        HoverHandler { id: slideshowHover }
                        TapHandler { 
                            onTapped: settingsManager.slideshowEnabled = !settingsManager.slideshowEnabled
                        }
                        
                        Icon {
                            anchors.centerIn: parent
                            size: themeRef.iconSm
                            source: settingsManager.slideshowEnabled ? "resources/icons/pause.svg" : "resources/icons/slideshow.svg"
                            color: settingsManager.slideshowEnabled ? themeRef.textOnAccent : themeRef.textSecondary
                        }
                        
                        scale: slideshowHover.hovered ? 1.05 : 1.0
                        Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                    }
                    
                    Rectangle { width: 1; height: themeRef.buttonHeightSm; color: themeRef.border }
                    
                    // Zoom controls
                    Row {
                        spacing: themeRef.spacingXs
                        
                        // Zoom out
                        Rectangle {
                            width: themeRef.buttonHeightSm
                            height: themeRef.buttonHeightSm
                            radius: themeRef.radiusMd
                            color: zoomOutHover.hovered ? themeRef.surfaceHover : themeRef.surface
                            border.width: 1
                            border.color: themeRef.border
                            
                            HoverHandler { id: zoomOutHover }
                            TapHandler { 
                                onTapped: {
                                    var img = imageContainer.currentImage
                                    img.scale = Math.max(img.minScale, img.scale - 0.25)
                                }
                            }
                            
                            Icon {
                                anchors.centerIn: parent
                                size: themeRef.iconSm
                                source: "resources/icons/zoom-out.svg"
                                color: themeRef.textSecondary
                            }
                        }
                        
                        // Zoom indicator
                        Rectangle {
                            width: 50
                            height: themeRef.buttonHeightSm
                            radius: themeRef.radiusSm
                            color: themeRef.surface
                            border.width: 1
                            border.color: themeRef.border
                            
                            Text {
                                anchors.centerIn: parent
                                text: Math.round(imageContainer.currentImage.scale * 100) + "%"
                                color: themeRef.textSecondary
                                font.pixelSize: themeRef.fontSizeXs
                                font.family: themeRef.fontMono
                            }
                        }
                        
                        // Zoom in
                        Rectangle {
                            width: themeRef.buttonHeightSm
                            height: themeRef.buttonHeightSm
                            radius: themeRef.radiusMd
                            color: zoomInHover.hovered ? themeRef.surfaceHover : themeRef.surface
                            border.width: 1
                            border.color: themeRef.border
                            
                            HoverHandler { id: zoomInHover }
                            TapHandler { 
                                onTapped: {
                                    var img = imageContainer.currentImage
                                    img.scale = Math.min(img.maxScale, img.scale + 0.25)
                                }
                            }
                            
                            Icon {
                                anchors.centerIn: parent
                                size: themeRef.iconSm
                                source: "resources/icons/zoom-in.svg"
                                color: themeRef.textSecondary
                            }
                        }
                        
                        // Separator
                        Rectangle { width: 1; height: themeRef.buttonHeightSm - themeRef.spacingSm; color: themeRef.border }
                        
                        // Rotate button
                        Rectangle {
                            width: themeRef.buttonHeightSm
                            height: themeRef.buttonHeightSm
                            radius: themeRef.radiusMd
                            color: rotateHover.hovered ? themeRef.surfaceHover : themeRef.surface
                            border.width: 1
                            border.color: themeRef.border
                            
                            HoverHandler { id: rotateHover }
                            TapHandler { 
                                onTapped: {
                                    var img = imageContainer.currentImage
                                    img.rotation = (img.rotation + 90) % 360
                                }
                            }
                            
                            Icon {
                                anchors.centerIn: parent
                                size: themeRef.iconSm
                                source: "resources/icons/rotate.svg"
                                color: themeRef.textSecondary
                            }
                            
                            ToolTip {
                                visible: rotateHover.hovered
                                text: qsTr("Rotate 90")
                                delay: 500
                            }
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
                    width: 100
                    color: prevHover.hovered ? Qt.rgba(0, 0, 0, 0.4) : "transparent"
                    visible: root.imageIndex > 0
                    z: 10
                    
                    Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                    
                    HoverHandler { id: prevHover }
                    TapHandler { onTapped: root.navigatePrev() }
                    
                    Rectangle {
                        anchors.centerIn: parent
                        width: themeRef.buttonHeightLg
                        height: themeRef.buttonHeightLg
                        radius: themeRef.buttonHeightLg / 2
                        color: prevHover.hovered ? themeRef.surface : "transparent"
                        border.width: prevHover.hovered ? 1 : 0
                        border.color: themeRef.border
                        
                        Icon {
                            anchors.centerIn: parent
                            size: themeRef.iconLg
                            source: prevHover.hovered ? "resources/icons/skip-back.svg" : "resources/icons/chevron-left.svg"
                            color: themeRef.textPrimary
                        }
                        
                        opacity: prevHover.hovered ? 1 : 0.5
                        Behavior on opacity { NumberAnimation { duration: themeRef.animFast } }
                    }
                }
                
                Rectangle {
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 100
                    color: nextHover.hovered ? Qt.rgba(0, 0, 0, 0.4) : "transparent"
                    visible: root.imageIndex < imageModel.count - 1
                    z: 10
                    
                    Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                    
                    HoverHandler { id: nextHover }
                    TapHandler { onTapped: root.navigateNext() }
                    
                    Rectangle {
                        anchors.centerIn: parent
                        width: themeRef.buttonHeightLg
                        height: themeRef.buttonHeightLg
                        radius: themeRef.buttonHeightLg / 2
                        color: nextHover.hovered ? themeRef.surface : "transparent"
                        border.width: nextHover.hovered ? 1 : 0
                        border.color: themeRef.border
                        
                        Icon {
                            anchors.centerIn: parent
                            size: themeRef.iconLg
                            source: nextHover.hovered ? "resources/icons/skip-forward.svg" : "resources/icons/chevron-right.svg"
                            color: themeRef.textPrimary
                        }
                        
                        opacity: nextHover.hovered ? 1 : 0.5
                        Behavior on opacity { NumberAnimation { duration: themeRef.animFast } }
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
                                NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic }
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
                                NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic }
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
                
                // Status indicators at bottom
                Row {
                    anchors.bottom: parent.bottom
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottomMargin: themeRef.spacingXl
                    spacing: themeRef.spacingMd
                    z: 5
                    
                    // GIF Play/Pause indicator
                    Rectangle {
                        width: playPauseRow.width + themeRef.spacingLg
                        height: 36
                        radius: themeRef.radiusMd
                        color: themeRef.glass
                        border.width: 1
                        border.color: themeRef.glassBorder
                        visible: imageContainer.isGif
                        
                        Row {
                            id: playPauseRow
                            anchors.centerIn: parent
                            spacing: themeRef.spacingSm
                            
                            Rectangle {
                                width: 8
                                height: 8
                                radius: 4
                                color: animatedMainImage.playing ? themeRef.success : themeRef.warning
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            
                            Text {
                                text: animatedMainImage.playing ? qsTr("Playing") : qsTr("Paused")
                                color: themeRef.textPrimary
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontMono
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                    }
                    
                    // Slideshow indicator
                    Rectangle {
                        width: slideshowRow.width + themeRef.spacingLg
                        height: 36
                        radius: themeRef.radiusMd
                        color: themeRef.accentMuted
                        border.width: 1
                        border.color: Qt.rgba(1, 0.88, 0, 0.3)
                        visible: settingsManager.slideshowEnabled
                        
                        Row {
                            id: slideshowRow
                            anchors.centerIn: parent
                            spacing: themeRef.spacingSm
                            
                            Icon {
                                size: 14
                                source: "resources/icons/play.svg"
                                color: themeRef.accent
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            
                            Text {
                                text: qsTr("Slideshow") + ": " + settingsManager.slideshowInterval + "s"
                                color: themeRef.accent
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontMono
                                anchors.verticalCenter: parent.verticalCenter
                            }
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
                    
                    Icon {
                        size: 64
                        source: "resources/icons/warning.svg"
                        color: themeRef.error
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                    
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: qsTr("Failed to load image")
                        color: themeRef.textSecondary
                        font.pixelSize: themeRef.fontSizeLg
                        font.family: themeRef.fontSecondary
                    }
                }
            }
            
            // Info panel separator
            Rectangle {
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                gradient: Gradient {
                    GradientStop { position: 0.0; color: themeRef.accent }
                    GradientStop { position: 0.1; color: themeRef.border }
                    GradientStop { position: 0.9; color: themeRef.border }
                    GradientStop { position: 1.0; color: "transparent" }
                }
                opacity: 0.6
            }
            
            // Info panel
            Rectangle {
                Layout.preferredWidth: 320
                Layout.fillHeight: true
                color: themeRef.glass
                clip: true
                
                ScrollView {
                    anchors.fill: parent
                    anchors.margins: themeRef.spacingLg
                    contentWidth: availableWidth
                    clip: true
                    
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
                        }
                    }
                    
                    ColumnLayout {
                        width: parent.width
                        spacing: themeRef.spacingLg
                        
                        // Title
                        Row {
                            spacing: themeRef.spacingSm
                            
                            Icon {
                                size: 20
                                source: "resources/icons/info.svg"
                                color: themeRef.accent
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            
                            Text {
                                text: qsTr("Image Info")
                                color: themeRef.textPrimary
                                font.pixelSize: themeRef.fontSizeXl
                                font.bold: true
                                font.family: themeRef.fontDisplay
                            }
                        }
                        
                        // Separator
                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0.0; color: themeRef.accent }
                                GradientStop { position: 0.5; color: themeRef.border }
                                GradientStop { position: 1.0; color: "transparent" }
                            }
                            opacity: 0.5
                        }
                        
                        // Info items
                        InfoItem {
                            Layout.fillWidth: true
                            themeRef: root.themeRef
                            label: qsTr("Resolution")
                            value: root.imageInfo && root.imageInfo.imageWidth && root.imageInfo.imageHeight ? 
                                   root.imageInfo.imageWidth + " x " + root.imageInfo.imageHeight : qsTr("Unknown")
                        }
                        
                        InfoItem {
                            Layout.fillWidth: true
                            themeRef: root.themeRef
                            label: qsTr("Format")
                            value: root.imageInfo && root.imageInfo.isGif ? "GIF" : 
                                   (root.imageInfo && root.imageInfo.url ? 
                                    root.imageInfo.url.split('.').pop().split('?')[0].toUpperCase() : qsTr("Unknown"))
                            valueColor: root.imageInfo && root.imageInfo.isGif ? themeRef.tertiary : themeRef.textPrimary
                        }
                        
                        InfoItem {
                            Layout.fillWidth: true
                            themeRef: root.themeRef
                            label: qsTr("Source")
                            value: root.imageInfo && root.imageInfo.sourceApi ? root.imageInfo.sourceApi : qsTr("Unknown")
                        }
                        
                        // Loaded time with calendar icon
                        Row {
                            spacing: themeRef.spacingSm
                            
                            Icon {
                                size: 14
                                source: "resources/icons/calendar.svg"
                                color: themeRef.textMuted
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            
                            Text {
                                text: Qt.formatDateTime(new Date(), "dd.MM.yyyy hh:mm")
                                color: themeRef.textSecondary
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontMono
                            }
                        }
                        
                        // Tags section
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingXs
                            visible: root.imageInfo && root.imageInfo.tags !== undefined && root.imageInfo.tags !== null && root.imageInfo.tags.length > 0
                            
                            Text {
                                text: qsTr("Tags")
                                color: themeRef.textMuted
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontMono
                            }
                            
                            Flow {
                                Layout.fillWidth: true
                                spacing: themeRef.spacingSm
                                
                                Repeater {
                                    model: root.imageInfo && root.imageInfo.tags ? root.imageInfo.tags : []
                                    
                                    Rectangle {
                                        width: tagItemText.implicitWidth + themeRef.spacingMd
                                        height: 26
                                        radius: themeRef.radiusSm
                                        color: themeRef.surface
                                        border.width: 1
                                        border.color: themeRef.border
                                        
                                        Text {
                                            id: tagItemText
                                            anchors.centerIn: parent
                                            text: modelData
                                            color: themeRef.textPrimary
                                            font.pixelSize: themeRef.fontSizeXs
                                            font.family: themeRef.fontMono
                                        }
                                    }
                                }
                            }
                        }
                        
                        // Status
                        Row {
                            spacing: themeRef.spacingSm
                            
                            Rectangle {
                                width: statusText.implicitWidth + themeRef.spacingMd
                                height: 26
                                radius: themeRef.radiusSm
                                color: root.imageInfo && root.imageInfo.isCached ? themeRef.successMuted : themeRef.warningMuted
                                border.width: 1
                                border.color: root.imageInfo && root.imageInfo.isCached ? 
                                              Qt.rgba(0.06, 0.73, 0.51, 0.3) : Qt.rgba(0.96, 0.62, 0.04, 0.3)
                                
                                Text {
                                    id: statusText
                                    anchors.centerIn: parent
                                    text: root.imageInfo && root.imageInfo.isCached ? qsTr("Cached") : qsTr("Not cached")
                                    color: root.imageInfo && root.imageInfo.isCached ? themeRef.success : themeRef.warning
                                    font.pixelSize: themeRef.fontSizeXs
                                    font.family: themeRef.fontMono
                                }
                            }
                        }
                        
                        // URL section
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingXs
                            visible: root.imageInfo && root.imageInfo.url !== undefined && root.imageInfo.url !== null && root.imageInfo.url !== ""
                            
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: themeRef.spacingSm
                                
                                Text {
                                    text: qsTr("URL")
                                    color: themeRef.textMuted
                                    font.pixelSize: themeRef.fontSizeSm
                                    font.family: themeRef.fontMono
                                }
                                
                                Item { Layout.fillWidth: true }
                                
                                // Copy URL button
                                Rectangle {
                                    Layout.preferredWidth: 28
                                    Layout.preferredHeight: 28
                                    radius: themeRef.radiusSm
                                    color: copyUrlHover.hovered ? themeRef.surfaceHover : "transparent"
                                    border.width: copyUrlHover.hovered ? 1 : 0
                                    border.color: themeRef.border
                                    
                                    HoverHandler { id: copyUrlHover }
                                    TapHandler {
                                        onTapped: {
                                            urlText.selectAll()
                                            urlText.copy()
                                            urlText.deselect()
                                        }
                                    }
                                    
                                    Icon {
                                        anchors.centerIn: parent
                                        size: 14
                                        source: "resources/icons/copy.svg"
                                        color: copyUrlHover.hovered ? themeRef.accent : themeRef.textMuted
                                    }
                                    
                                    ToolTip {
                                        visible: copyUrlHover.hovered
                                        text: qsTr("Copy URL")
                                        delay: 500
                                    }
                                }
                            }
                            
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: Math.max(60, urlText.implicitHeight + themeRef.spacingMd)
                                radius: themeRef.radiusSm
                                color: themeRef.surface
                                border.width: 1
                                border.color: themeRef.border
                                
                                TextEdit {
                                    id: urlText
                                    anchors.fill: parent
                                    anchors.margins: themeRef.spacingSm
                                    text: root.imageInfo && root.imageInfo.url ? root.imageInfo.url : ""
                                    color: themeRef.textMuted
                                    font.pixelSize: themeRef.fontSizeXs
                                    font.family: themeRef.fontMono
                                    wrapMode: TextEdit.Wrap
                                    readOnly: true
                                    selectByMouse: true
                                }
                            }
                        }
                        
                        Item { Layout.fillHeight: true }
                    }
                }
            }
        }
    }
    
    // Info item component
    component InfoItem: ColumnLayout {
        id: infoItem
        spacing: themeRef.spacingXs
        
        required property QtObject themeRef
        property string label: ""
        property string value: ""
        property color valueColor: themeRef.textPrimary
        
        Text {
            text: infoItem.label
            color: themeRef.textMuted
            font.pixelSize: themeRef.fontSizeSm
            font.family: themeRef.fontMono
        }
        
        Text {
            text: infoItem.value
            color: infoItem.valueColor
            font.pixelSize: themeRef.fontSizeMd
            font.family: themeRef.fontSecondary
        }
    }
}
