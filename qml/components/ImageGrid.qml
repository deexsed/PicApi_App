import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    
    required property QtObject themeRef
    property alias model: gridView.model
    property bool showNsfwImages: false  // Whether to show NSFW without blur
    property bool isLoading: false  // Whether more images are being loaded
    
    // Calculate cell size based on image size setting
    property int targetCellSize: {
        var size = settingsManager.imageSize
        if (size === "small") return themeRef.imageSizeSmall
        if (size === "large") return themeRef.imageSizeLarge
        return themeRef.imageSizeNormal
    }
    
    // Calculate columns based on available width and target cell size
    property int columns: Math.max(1, Math.floor(width / (targetCellSize + themeRef.spacingMd)))
    property int cellSize: Math.floor((width - themeRef.spacingMd) / columns) - themeRef.spacingMd
    
    signal imageClicked(string imageId, int index)
    signal loadMoreRequested()  // Emitted when user scrolls near the end
    
    Flickable {
        id: flickable
        anchors.fill: parent
        contentWidth: width
        contentHeight: contentColumn.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        flickDeceleration: 1500
        maximumFlickVelocity: 4000
        flickableDirection: Flickable.VerticalFlick
        
        // Infinite scroll: detect when user is near the end
        onContentYChanged: {
            if (!root.isLoading && contentHeight > height) {
                var distanceFromEnd = contentHeight - (contentY + height)
                // Load more when within 2 screen heights of the end
                if (distanceFromEnd < height * 2) {
                    root.loadMoreRequested()
                }
            }
        }
        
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
                    flickable.middleMouseScrolling = true
                    flickable.middleMouseStartPos = Qt.point(mouse.x, mouse.y)
                    flickable.middleMouseStartContentY = flickable.contentY
                }
            }
            
            onPositionChanged: function(mouse) {
                if (flickable.middleMouseScrolling) {
                    var deltaY = mouse.y - flickable.middleMouseStartPos.y
                    var newContentY = flickable.middleMouseStartContentY - deltaY
                    flickable.contentY = Math.max(0, Math.min(flickable.contentHeight - flickable.height, newContentY))
                }
            }
            
            onReleased: function(mouse) {
                if (mouse.button === Qt.MiddleButton) {
                    flickable.middleMouseScrolling = false
                }
            }
            
            // Visual indicator for middle mouse scrolling
            Rectangle {
                anchors.centerIn: parent
                width: 48
                height: 48
                radius: 24
                color: themeRef.glass
                border.width: 1
                border.color: themeRef.glassBorder
                visible: flickable.middleMouseScrolling
                z: 1000
                
                Icon {
                    anchors.centerIn: parent
                    size: 20
                    source: flickable.contentY < flickable.middleMouseStartContentY ? 
                            "resources/icons/chevron-up.svg" : "resources/icons/chevron-down.svg"
                    color: themeRef.accent
                }
            }
        }
        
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
                
                Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                Behavior on opacity { NumberAnimation { duration: themeRef.animFast } }
            }
        }
        
        Column {
            id: contentColumn
            width: parent.width
            spacing: themeRef.spacingMd
            
            Grid {
                id: gridView
                width: parent.width
                columns: root.columns
                spacing: themeRef.spacingMd
                
                property var model: null
                
                Repeater {
                    model: gridView.model
                    
                    delegate: Item {
                        width: root.cellSize
                        height: root.cellSize
                        
                        ImageCard {
                            anchors.fill: parent
                            
                            themeRef: root.themeRef
                            imageId: model.imageId
                            imageUrl: model.imageUrl
                            thumbnailUrl: model.thumbnailUrl
                            sourceApi: model.sourceApi
                            tag: model.tag
                            tags: model.tags || []
                            isGif: model.isGif
                            isCached: model.isCached
                            isFavorite: model.isFavorite || false
                            isNsfw: model.isNsfw || false
                            showNsfw: root.showNsfwImages
                            imageIndex: index
                            
                            onClicked: root.imageClicked(model.imageId, index)
                            onFavoriteClicked: imageManager.toggleFavorite(model.imageId)
                        }
                    }
                }
            }
            
            // Loading indicator at the bottom
            Item {
                width: parent.width
                height: 80
                visible: root.isLoading
                
                Row {
                    anchors.centerIn: parent
                    spacing: themeRef.spacingMd
                    
                    LoadingIndicator {
                        size: themeRef.iconMd
                        running: root.isLoading
                        themeRef: root.themeRef
                    }
                    
                    Text {
                        text: qsTr("Loading more...")
                        color: themeRef.textMuted
                        font.pixelSize: themeRef.fontSizeSm
                        font.family: themeRef.fontSecondary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
        }
    }
}
