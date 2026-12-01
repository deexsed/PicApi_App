import QtQuick
import QtQuick.Controls
import QtQuick.Effects

Item {
    id: root
    
    required property QtObject themeRef
    property string imageId: ""
    property string sourceApi: ""
    property string tag: ""
    property var tags: []
    property bool isFavorite: false
    property bool isNsfw: false
    property bool showNsfw: false  // If true, don't blur NSFW
    property int imageIndex: 0
    required property bool loadMedia
    required property bool inViewport

    readonly property bool shouldBlur: isNsfw && !showNsfw
    readonly property int previewSize: Math.max(128, Math.ceil(width * Screen.devicePixelRatio / 64) * 64)

    signal clicked()
    signal favoriteClicked()

    MediaSource {
        id: media
        imageId: root.imageId
        active: root.loadMedia
        highPriority: root.inViewport
    }

    readonly property bool imageReady: media.animated ? animation.status === AnimatedImage.Ready
                                                     : photo.status === Image.Ready
    readonly property bool imageError: media.failed || (media.animated ? animation.status === AnimatedImage.Error
                                                                       : photo.status === Image.Error)

    property bool isHovered: cardHoverHandler.hovered
    
    Rectangle {
        id: cardFrame
        anchors.fill: parent
        anchors.margins: themeRef.spacingXs
        radius: themeRef.radiusLg
        color: themeRef.backgroundCard
        
        border.width: root.isHovered ? themeRef.borderWidthNormal : themeRef.borderWidthThin
        border.color: {
            if (root.isHovered) return themeRef.accent
            if (root.isFavorite) return themeRef.ruby
            return themeRef.border
        }
        
        Behavior on border.width { NumberAnimation { duration: themeRef.animFast } }
        Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
        
        scale: root.isHovered ? themeRef.scaleHoverStrong : 1.0
        Behavior on scale {
            NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic }
        }
    
        layer.enabled: root.isHovered
        layer.effect: MultiEffect {
            shadowEnabled: true
            shadowColor: root.isFavorite ? themeRef.ruby : themeRef.accent
            shadowBlur: themeRef.shadowBlurMedium
            shadowOpacity: root.isFavorite ? themeRef.shadowOpacityStrong : themeRef.shadowOpacitySoft
            shadowVerticalOffset: themeRef.shadowOffsetY
            shadowHorizontalOffset: themeRef.shadowOffsetX
        }
    
    HoverHandler {
            id: cardHoverHandler
        }
        
        MouseArea {
            id: cardClickArea
            anchors.fill: parent
            z: 0  // Below UI elements
            onClicked: root.clicked()
    }
    
        Item {
            id: contentArea
            anchors.fill: parent
            
            property real borderInset: Math.max(cardFrame.border.width, themeRef.borderWidthNormal)
            anchors.margins: borderInset
            
            layer.enabled: root.imageReady || root.imageError
            layer.effect: MultiEffect {
                maskEnabled: true
                maskThresholdMin: 0.5
                maskSpreadAtMin: 1.0
                maskSource: ShaderEffectSource {
                    sourceItem: Rectangle {
                        width: contentArea.width
                        height: contentArea.height
                        radius: Math.max(themeRef.radiusLg - contentArea.borderInset, themeRef.radiusMd)  // Более сильное скругление
                    }
                }
            }
            
            Item {
                anchors.fill: parent
                layer.enabled: root.shouldBlur && root.imageReady
                layer.effect: MultiEffect {
                    blurEnabled: true
                    blur: 1.0
                    blurMax: 64
                }

                Image {
                    id: photo
                    anchors.fill: parent
                    source: media.ready && !media.animated ? media.source : ""
                    sourceSize: Qt.size(root.previewSize, root.previewSize)
                    asynchronous: true
                    fillMode: Image.PreserveAspectCrop
                    visible: status === Image.Ready
                }

                AnimatedImage {
                    id: animation
                    anchors.fill: parent
                    source: media.ready && media.animated ? media.source : ""
                    sourceSize: Qt.size(root.previewSize, root.previewSize)
                    asynchronous: true
                    cache: false
                    playing: root.inViewport && settingsManager.autoplayGif
                    fillMode: Image.PreserveAspectCrop
                    visible: status === AnimatedImage.Ready
                }
            }

            Icon {
                anchors.centerIn: parent
                size: themeRef.iconMd
                source: "resources/icons/image.svg"
                color: themeRef.textMuted
                visible: root.loadMedia && !root.imageReady && !root.imageError
            }

    Rectangle {
        anchors.fill: parent
                color: themeRef.surface
                visible: root.imageError
                
                Column {
                    anchors.centerIn: parent
                    spacing: themeRef.spacingSm
                    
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
    
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: parent.height * themeRef.overlayBottomRatio
                visible: root.imageReady
                
                gradient: Gradient {
                    GradientStop { position: 0.0; color: themeRef.transparent }
                    GradientStop { position: 0.4; color: themeRef.overlayBlackLight }
                    GradientStop { position: 0.7; color: themeRef.overlayBlackStrong }
                    GradientStop { position: 1.0; color: themeRef.overlayBlackVeryHeavy }
                }
            }
            
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: themeRef.overlayTopHeight
                visible: root.imageReady
                
                gradient: Gradient {
                    GradientStop { position: 0.0; color: themeRef.overlayBlackMedium }
                    GradientStop { position: 0.5; color: themeRef.overlayBlackLight }
                    GradientStop { position: 1.0; color: themeRef.transparent }
                }
                
                opacity: root.isHovered ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: themeRef.animFast } }
            }
        }
        
        
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.margins: themeRef.spacingSm
            height: themeRef.badgeHeight
            width: sourceText.implicitWidth + themeRef.spacingMd
            radius: themeRef.radiusSm
            color: themeRef.glass
            border.width: themeRef.borderWidthThin
            border.color: themeRef.glassBorder
            visible: root.isHovered && root.imageReady && root.sourceApi.length > 0
            opacity: root.isHovered ? 1 : 0
            
            Behavior on opacity { NumberAnimation { duration: themeRef.animFast } }
            
            Text {
                id: sourceText
                anchors.centerIn: parent
                text: root.sourceApi
                color: themeRef.textSecondary
                font.pixelSize: themeRef.fontSizeXs
                font.family: themeRef.fontMono
                font.weight: Font.Medium
            }
        }
        
        Rectangle {
            id: gifBadge
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.topMargin: themeRef.spacingSm
            width: themeRef.badgeWidthMd
            height: themeRef.badgeHeight
            radius: themeRef.radiusSm
            visible: media.ready && media.animated
            z: 5  // Выше контента, но ниже favButton
            
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: themeRef.badgeBackgroundDark }
                GradientStop { position: 1.0; color: themeRef.badgeBackgroundDarker }
            }
            
            anchors.rightMargin: {
                if (root.isHovered && favButton.visible) {
                    return favButton.width + themeRef.spacingSm + themeRef.spacingXs
                }
                return themeRef.spacingSm
            }
            Behavior on anchors.rightMargin { NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic } }
            
            Text {
                anchors.centerIn: parent
                text: "GIF"
                color: themeRef.white
                font.pixelSize: themeRef.fontSizeXxs
                font.bold: true
                font.family: themeRef.fontMono
            }
        }
        
        Rectangle {
            id: nsfwBadge
            anchors.top: parent.top
            anchors.right: gifBadge.visible ? gifBadge.left : (favButton.visible ? favButton.left : parent.right)
            anchors.topMargin: themeRef.spacingSm
            anchors.rightMargin: themeRef.spacingXs
            width: themeRef.badgeWidthLg
            height: themeRef.badgeHeight
            radius: themeRef.radiusSm
            visible: root.isNsfw
            
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: themeRef.error }
                GradientStop { position: 1.0; color: Qt.darker(themeRef.error, 1.2) }
            }
            
            Text {
                anchors.centerIn: parent
                text: "18+"
                color: themeRef.white
                font.pixelSize: themeRef.fontSizeXxs
                font.bold: true
                font.family: themeRef.fontMono
            }
        }
        
        Rectangle {
            id: favButton
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: themeRef.spacingSm
            width: themeRef.buttonIconSize
            height: themeRef.buttonIconSize
            radius: themeRef.radiusSm
            color: {
                if (favMouseArea.containsMouse) {
                    return root.isFavorite ? Qt.rgba(themeRef.ruby.r, themeRef.ruby.g, themeRef.ruby.b, themeRef.opacityMuted) : 
                           themeRef.overlayWhiteMedium
                }
                return root.isFavorite ? Qt.rgba(themeRef.ruby.r, themeRef.ruby.g, themeRef.ruby.b, 0.2) : 
                       themeRef.glass
            }
            border.width: root.isFavorite ? themeRef.borderWidthNormal : themeRef.borderWidthThin
            border.color: root.isFavorite ? themeRef.ruby : themeRef.glassBorder
            visible: root.imageReady && (root.isHovered || root.isFavorite)
            z: 10  // Above card click area
            
            opacity: root.isHovered || root.isFavorite ? themeRef.opacityFull : themeRef.opacityNormal
            Behavior on opacity { NumberAnimation { duration: themeRef.animFast } }
            
            scale: favMouseArea.containsMouse ? themeRef.scaleHoverButton : 1.0
            Behavior on scale { NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic } }
            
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
                    height: themeRef.tagHeight
                    width: Math.min(tagText.implicitWidth + themeRef.spacingMd * 2, themeRef.tagMaxWidth)
                    radius: themeRef.radiusSm
                    color: Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.25)
                    border.width: themeRef.borderWidthThin
                    border.color: Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.4)
                    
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
