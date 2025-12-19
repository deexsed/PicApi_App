import QtQuick
import QtQuick.Controls
import QtQuick.Effects

Item {
    id: root
    
    required property QtObject themeRef
    property string imageId: ""
    property string imageUrl: ""
    property string thumbnailUrl: ""
    property string sourceApi: ""
    property string tag: ""
    property var tags: []
    property bool isGif: false
    property bool isCached: false
    property bool isFavorite: false
    property bool isNsfw: false
    property bool showNsfw: false  // If true, don't blur NSFW
    property int imageIndex: 0
    
    // Should we blur this image?
    property bool shouldBlur: isNsfw && !showNsfw
    
    signal clicked()
    signal favoriteClicked()
    
    // Image states
    property bool imageReady: root.isGif && settingsManager.autoplayGif ? 
                              animatedImage.status === AnimatedImage.Ready : 
                              staticImage.status === Image.Ready
    property bool imageLoading: root.isGif && settingsManager.autoplayGif ? 
                                animatedImage.status === AnimatedImage.Loading : 
                                staticImage.status === Image.Loading
    property bool imageError: root.isGif && settingsManager.autoplayGif ? 
                              animatedImage.status === AnimatedImage.Error : 
                              staticImage.status === Image.Error
    
    // Track hover state for entire card
    property bool isHovered: cardHoverHandler.hovered
    
    // Outer card frame with border
    Rectangle {
        id: cardFrame
        anchors.fill: parent
        anchors.margins: themeRef.spacingXs
        radius: themeRef.radiusMd
        color: themeRef.backgroundCard
        
        // Border - always visible, thicker on hover
        border.width: root.isHovered ? 3 : 2
        border.color: {
            if (root.isHovered) return themeRef.accent
            if (root.isFavorite) return themeRef.ruby
            return themeRef.border
        }
        
        Behavior on border.width { NumberAnimation { duration: themeRef.animFast } }
        Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
        
        // Scale on hover
        scale: root.isHovered ? 1.02 : 1.0
    Behavior on scale {
        NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic }
    }
    
    // Shadow on hover
        layer.enabled: root.isHovered
    layer.effect: MultiEffect {
        shadowEnabled: true
            shadowColor: root.isFavorite ? themeRef.ruby : themeRef.accent
        shadowBlur: 0.4
            shadowOpacity: 0.3
        shadowVerticalOffset: 4
    }
    
        // Hover handler for entire card (doesn't block clicks)
    HoverHandler {
            id: cardHoverHandler
        }
        
        // Click area for opening image (covers entire card, behind UI elements)
        MouseArea {
            id: cardClickArea
            anchors.fill: parent
            z: 0  // Below UI elements
            onClicked: root.clicked()
    }
    
        // Inner content area (clipped to rounded corners, inside border)
        Item {
            id: contentArea
            anchors.fill: parent
            anchors.margins: 3  // Inset by max border width
            
            // Clip mask for rounded corners
            layer.enabled: true
            layer.effect: MultiEffect {
                maskEnabled: true
                maskThresholdMin: 0.5
                maskSpreadAtMin: 1.0
                maskSource: ShaderEffectSource {
                    sourceItem: Rectangle {
                        width: contentArea.width
                        height: contentArea.height
                        radius: themeRef.radiusMd - 2
                    }
                }
            }
            
            // Static Image
    Image {
        id: staticImage
        anchors.fill: parent
                // Используем кэшированный провайдер для оптимизации
                // ImageProvider сам определит приоритет: временный кэш -> постоянный кэш -> сеть
                // Если кэшированный провайдер не может загрузить, используем оригинальный URL как fallback
                source: (!root.isGif || !settingsManager.autoplayGif) ? 
                        (root.thumbnailUrl || root.imageUrl) : ""
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: true
        visible: !root.isGif || !settingsManager.autoplayGif
                
                // High quality interpolation
                smooth: true
                mipmap: true
        
        opacity: status === Image.Ready ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: themeRef.animNormal } }
        
        // NSFW blur effect
        layer.enabled: root.shouldBlur
        layer.effect: MultiEffect {
            blurEnabled: true
            blur: 1.0
            blurMax: 64
            blurMultiplier: 1.0
        }
    }
    
    // Animated GIF
    AnimatedImage {
        id: animatedImage
        anchors.fill: parent
        // Для GIF используем локальный путь из временного кэша, если есть, иначе оригинальный URL
        // AnimatedImage не поддерживает image:// провайдеры, но поддерживает локальные файлы
        source: {
            if (!root.isGif || !settingsManager.autoplayGif) {
                return ""
            }
            // Сначала пробуем локальный путь из временного кэша
            var localPath = imageManager ? imageManager.getTemporaryLocalPath(root.imageId) : ""
            if (localPath && localPath.length > 0) {
                // Преобразуем путь в file:// URL для QML
                return "file:///" + localPath.replace(/\\/g, "/")
            }
            // Fallback на оригинальный URL
            return root.imageUrl
        }
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: true
        // Пауза когда карточка не видна
        playing: root.isGif && settingsManager.autoplayGif && root.visible
        visible: root.isGif && settingsManager.autoplayGif
                
        // High quality interpolation
        smooth: true
        
        opacity: status === AnimatedImage.Ready ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: themeRef.animNormal } }
        
        // NSFW blur effect
        layer.enabled: root.shouldBlur
        layer.effect: MultiEffect {
            blurEnabled: true
            blur: 1.0
            blurMax: 64
            blurMultiplier: 1.0
        }
    }
    
            // Loading state
    Rectangle {
        anchors.fill: parent
                color: themeRef.surface
        visible: !root.imageReady
        
                // Shimmer
        Rectangle {
            id: shimmer
            width: parent.width * 0.5
            height: parent.height
            x: -width
                    visible: root.imageLoading
            
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "transparent" }
                GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0.05) }
                GradientStop { position: 1.0; color: "transparent" }
            }
            
            SequentialAnimation on x {
                running: root.imageLoading
                loops: Animation.Infinite
                        NumberAnimation { to: contentArea.width; duration: themeRef.animVerySlow * 2; easing.type: Easing.InOutQuad }
                PropertyAction { value: -shimmer.width }
            }
        }
        
                // Loading indicator
        LoadingIndicator {
            anchors.centerIn: parent
                    size: themeRef.iconXl
            running: root.imageLoading
            themeRef: root.themeRef
            visible: root.imageLoading
                }
                
                // Error state
                Column {
                    anchors.centerIn: parent
                    spacing: themeRef.spacingSm
                    visible: root.imageError
                    
                    Icon {
                        size: themeRef.iconXl
                        source: "resources/icons/warning.svg"
                        color: themeRef.error
                        anchors.horizontalCenter: parent.horizontalCenter
        }
        
        Text {
                        text: qsTr("Failed")
            color: themeRef.error
                        font.pixelSize: themeRef.fontSizeXs
                        font.family: themeRef.fontMono
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
        }
    }
    
            // Bottom gradient overlay
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: parent.height * 0.5
        visible: root.imageReady
        
        gradient: Gradient {
            GradientStop { position: 0.0; color: "transparent" }
                    GradientStop { position: 0.5; color: Qt.rgba(0, 0, 0, 0.3) }
            GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.8) }
        }
            }
            
            // Top gradient (on hover)
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 60
                visible: root.imageReady
                
                gradient: Gradient {
                    GradientStop { position: 0.0; color: Qt.rgba(0, 0, 0, 0.5) }
                    GradientStop { position: 1.0; color: "transparent" }
                }
                
                opacity: root.isHovered ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: themeRef.animFast } }
            }
        }
        
        // === UI OVERLAY ELEMENTS (on top of content) ===
        
        // Source badge (top-left, on hover)
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.margins: themeRef.spacingSm
            height: 22
            width: sourceText.implicitWidth + themeRef.spacingMd
            radius: themeRef.radiusSm
            color: themeRef.glass
            border.width: 1
            border.color: themeRef.glassBorder
            visible: root.isHovered && root.imageReady && root.sourceApi.length > 0
            
            Text {
                id: sourceText
                anchors.centerIn: parent
                text: root.sourceApi
                color: themeRef.textSecondary
                font.pixelSize: themeRef.fontSizeXs
                font.family: themeRef.fontMono
            }
        }
        
        // NSFW badge (top-right area) - always visible for NSFW
        Rectangle {
            id: nsfwBadge
            anchors.top: parent.top
            anchors.right: gifBadge.visible ? gifBadge.left : favButton.left
            anchors.margins: themeRef.spacingSm
            anchors.rightMargin: themeRef.spacingXs
            width: 42
            height: 22
            radius: themeRef.radiusSm
            visible: root.isNsfw
            
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: themeRef.error }
                GradientStop { position: 1.0; color: "#ff4444" }
            }
            
            Text {
                anchors.centerIn: parent
                text: "18+"
                color: themeRef.textPrimary
                font.pixelSize: themeRef.fontSizeXxs
                font.bold: true
                font.family: themeRef.fontMono
            }
        }
        
        // GIF badge (top-right area) - always visible for GIFs
        Rectangle {
            id: gifBadge
            anchors.top: parent.top
            anchors.right: favButton.left
            anchors.margins: themeRef.spacingSm
            anchors.rightMargin: themeRef.spacingXs
            width: 36
            height: 22
            radius: themeRef.radiusSm
            visible: root.isGif
            
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: themeRef.tertiary }
                GradientStop { position: 1.0; color: themeRef.tertiaryHover }
            }
            
            Text {
                anchors.centerIn: parent
                text: "GIF"
                color: themeRef.textPrimary
                font.pixelSize: themeRef.fontSizeXxs
                font.bold: true
                font.family: themeRef.fontMono
            }
        }
        
        // Favorite button (top-right) - visible on hover or if favorited
        Rectangle {
            id: favButton
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: themeRef.spacingSm
            width: 32
            height: 32
            radius: themeRef.radiusSm
            color: favMouseArea.containsMouse ? Qt.rgba(1, 1, 1, 0.3) : themeRef.glass
            border.width: root.isFavorite ? 2 : 1
            border.color: root.isFavorite ? themeRef.ruby : themeRef.glassBorder
            visible: root.imageReady && (root.isHovered || root.isFavorite)
            z: 10  // Above card click area
            
            scale: favMouseArea.containsMouse ? 1.1 : 1.0
            Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
            
            MouseArea {
                id: favMouseArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: function(mouse) {
                    root.favoriteClicked()
                    mouse.accepted = true
                }
            }
            
            Icon {
                anchors.centerIn: parent
                size: themeRef.iconSm
                source: "resources/icons/heart.svg"
                color: root.isFavorite ? themeRef.rubyHover : themeRef.textPrimary
            }
        }
        
        // Tags (bottom)
        Flow {
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: themeRef.spacingSm
            spacing: themeRef.spacingXs
            visible: root.imageReady
            
            Repeater {
                model: {
                    var displayTags = []
                    if (root.tags && root.tags.length > 0) {
                        displayTags = root.tags.slice(0, 2)
                    } else if (root.tag && root.tag.length > 0) {
                        displayTags = [root.tag]
                    }
                    return displayTags
                }
                
                Rectangle {
                    height: 22
                    width: Math.min(tagText.implicitWidth + themeRef.spacingMd * 2, 100)
                    radius: themeRef.radiusSm
                    color: themeRef.accentMuted
                    border.width: 1
                    border.color: themeRef.accentGlow
                    
                    Text {
                        id: tagText
                        anchors.centerIn: parent
                        text: modelData
                        color: themeRef.accentSoft
                        font.pixelSize: themeRef.fontSizeXxs
                        font.bold: true
                        font.family: themeRef.fontMono
                        elide: Text.ElideRight
                        width: parent.width - themeRef.spacingSm
                        horizontalAlignment: Text.AlignHCenter
                    }
                }
            }
        }
    }
}
