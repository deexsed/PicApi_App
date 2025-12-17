import QtQuick
import QtQuick.Controls
import QtQuick.Effects

Rectangle {
    id: root
    color: themeRef.backgroundCard
    radius: themeRef.cardRadius
    clip: true
    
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
    property int imageIndex: 0
    
    signal clicked()
    signal favoriteClicked()
    
    // Hover scale effect
    scale: cardHover.hovered ? 1.02 : 1.0
    
    Behavior on scale {
        NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic }
    }
    
    // Shadow on hover
    layer.enabled: cardHover.hovered
    layer.effect: MultiEffect {
        shadowEnabled: true
        shadowColor: themeRef.accent
        shadowBlur: 0.4
        shadowOpacity: 0.15
        shadowVerticalOffset: 4
    }
    
    HoverHandler {
        id: cardHover
    }
    
    TapHandler {
        onTapped: root.clicked()
    }
    
    // Static Image (for non-GIF or when autoplay is disabled)
    Image {
        id: staticImage
        anchors.fill: parent
        source: (!root.isGif || !settingsManager.autoplayGif) ? (thumbnailUrl || imageUrl) : ""
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: true
        visible: !root.isGif || !settingsManager.autoplayGif
        
        opacity: status === Image.Ready ? 1 : 0
        
        Behavior on opacity {
            NumberAnimation { duration: themeRef.animNormal }
        }
    }
    
    // Animated GIF
    AnimatedImage {
        id: animatedImage
        anchors.fill: parent
        source: (root.isGif && settingsManager.autoplayGif) ? imageUrl : ""
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: true
        playing: root.isGif && settingsManager.autoplayGif
        visible: root.isGif && settingsManager.autoplayGif
        
        opacity: status === AnimatedImage.Ready ? 1 : 0
        
        Behavior on opacity {
            NumberAnimation { duration: themeRef.animNormal }
        }
    }
    
    property bool imageReady: root.isGif && settingsManager.autoplayGif ? 
                              animatedImage.status === AnimatedImage.Ready : 
                              staticImage.status === Image.Ready
    property bool imageLoading: root.isGif && settingsManager.autoplayGif ? 
                                animatedImage.status === AnimatedImage.Loading : 
                                staticImage.status === Image.Loading
    property bool imageError: root.isGif && settingsManager.autoplayGif ? 
                              animatedImage.status === AnimatedImage.Error : 
                              staticImage.status === Image.Error
    
    // Loading placeholder with shimmer
    Rectangle {
        anchors.fill: parent
        color: themeRef.backgroundTertiary
        visible: !root.imageReady
        
        Rectangle {
            id: shimmer
            width: parent.width * 0.5
            height: parent.height
            x: -width
            
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "transparent" }
                GradientStop { position: 0.5; color: Qt.rgba(1, 1, 1, 0.05) }
                GradientStop { position: 1.0; color: "transparent" }
            }
            
            visible: root.imageLoading
            
            SequentialAnimation on x {
                running: root.imageLoading
                loops: Animation.Infinite
                NumberAnimation { to: parent.width * 1.5; duration: 1200; easing.type: Easing.InOutQuad }
                PauseAnimation { duration: 300 }
                PropertyAction { value: -shimmer.width }
            }
        }
        
        LoadingIndicator {
            anchors.centerIn: parent
            size: 32
            running: root.imageLoading
            themeRef: root.themeRef
            visible: root.imageLoading
        }
        
        Text {
            anchors.centerIn: parent
            text: "!"
            color: themeRef.error
            font.pixelSize: themeRef.fontSizeXl
            font.family: themeRef.fontFamily
            visible: root.imageError
        }
    }
    
    // Gradient overlay at bottom
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: parent.height * 0.5
        visible: root.imageReady
        
        gradient: Gradient {
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop { position: 0.6; color: Qt.rgba(0, 0, 0, 0.3) }
            GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.8) }
        }
        
        opacity: cardHover.hovered ? 1 : 0.7
        
        Behavior on opacity {
            NumberAnimation { duration: themeRef.animFast }
        }
    }
    
    // Info overlay
    Item {
        anchors.fill: parent
        anchors.margins: themeRef.spacingSm
        
        // Top row: GIF badge + Favorite button
        Row {
            anchors.top: parent.top
            anchors.right: parent.right
            spacing: themeRef.spacingXs
            
            // Favorite button
            Rectangle {
                width: 28
                height: 28
                radius: 14
                color: favHover.hovered ? Qt.rgba(0, 0, 0, 0.7) : Qt.rgba(0, 0, 0, 0.4)
                visible: root.imageReady
                
                HoverHandler { id: favHover }
                TapHandler {
                    onTapped: {
                        root.favoriteClicked()
                    }
                }
                
                Text {
                    anchors.centerIn: parent
                    text: root.isFavorite ? "♥" : "♡"
                    color: root.isFavorite ? "#ef4444" : themeRef.textPrimary
                    font.pixelSize: 14
                }
                
                scale: favHover.hovered ? 1.1 : 1.0
                Behavior on scale { NumberAnimation { duration: 100 } }
            }
            
            // GIF badge
            Rectangle {
                width: 36
                height: 20
                radius: 4
                visible: root.isGif
                
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: themeRef.secondary }
                    GradientStop { position: 1.0; color: themeRef.secondaryHover }
                }
                
                Text {
                    anchors.centerIn: parent
                    text: "GIF"
                    color: themeRef.textPrimary
                    font.pixelSize: 10
                    font.bold: true
                    font.family: themeRef.fontFamily
                }
            }
        }
        
        // Source badge - visible on hover
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            height: 20
            width: sourceText.implicitWidth + themeRef.spacingSm
            radius: 4
            color: Qt.rgba(0, 0, 0, 0.6)
            visible: cardHover.hovered && root.imageReady
            
            Text {
                id: sourceText
                anchors.centerIn: parent
                text: root.sourceApi
                color: themeRef.textSecondary
                font.pixelSize: 10
                font.family: themeRef.fontFamily
            }
        }
        
        // Bottom info - multiple tags
        Flow {
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            spacing: themeRef.spacingXs
            visible: root.imageReady
            
            // Show up to 3 tags
            Repeater {
                model: {
                    var displayTags = []
                    if (root.tags && root.tags.length > 0) {
                        displayTags = root.tags.slice(0, 3)
                    } else if (root.tag && root.tag.length > 0) {
                        displayTags = [root.tag]
                    }
                    return displayTags
                }
                
                Rectangle {
                    height: 22
                    width: Math.min(tagTextItem.implicitWidth + themeRef.spacingSm * 2, 100)
                    radius: 4
                    color: themeRef.accentMuted
                    
                    Text {
                        id: tagTextItem
                        anchors.centerIn: parent
                        text: modelData
                        color: themeRef.accent
                        font.pixelSize: 10
                        font.bold: true
                        font.family: themeRef.fontFamily
                        elide: Text.ElideRight
                        width: parent.width - themeRef.spacingSm
                        horizontalAlignment: Text.AlignHCenter
                    }
                }
            }
        }
    }
    
    // Border
    Rectangle {
        anchors.fill: parent
        color: "transparent"
        radius: themeRef.cardRadius
        border.width: cardHover.hovered ? 2 : (root.isFavorite ? 1 : 0)
        border.color: cardHover.hovered ? themeRef.accent : (root.isFavorite ? "#ef4444" : "transparent")
        
        Behavior on border.color {
            ColorAnimation { duration: themeRef.animFast }
        }
    }
}
