import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    
    required property QtObject themeRef
    property alias model: gridView.model
    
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
    
    Flickable {
        id: flickable
        anchors.fill: parent
        contentWidth: width
        contentHeight: gridView.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        
        // Faster scrolling
        flickDeceleration: 1500
        maximumFlickVelocity: 4000
        
        // Disable horizontal scroll completely
        flickableDirection: Flickable.VerticalFlick
        
        // Middle mouse button scrolling (like browser)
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
                width: 40
                height: 40
                radius: 20
                color: Qt.rgba(0, 0, 0, 0.7)
                visible: flickable.middleMouseScrolling
                z: 1000
                
                Text {
                    anchors.centerIn: parent
                    text: flickable.contentY < flickable.middleMouseStartContentY ? "↑" : "↓"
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
                        imageIndex: index
                        
                        onClicked: root.imageClicked(model.imageId, index)
                        onFavoriteClicked: imageManager.toggleFavorite(model.imageId)
                    }
                }
            }
        }
        
        // Empty state
        Item {
            anchors.centerIn: parent
            width: 400
            height: 300
            visible: (!gridView.model || gridView.model.count === 0) && !apiManager.isLoading
            
            Column {
                anchors.centerIn: parent
                spacing: themeRef.spacingXl
                
                // Animated emoji
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "✨"
                    color: "#999999"
                    font.pixelSize: 64
                    
                    SequentialAnimation on scale {
                        loops: Animation.Infinite
                        NumberAnimation { to: 1.1; duration: 1000; easing.type: Easing.InOutQuad }
                        NumberAnimation { to: 1.0; duration: 1000; easing.type: Easing.InOutQuad }
                    }
                }
                
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("No images yet")
                    color: "#ffffff"
                    font.pixelSize: themeRef.fontSizeXl
                    font.bold: true
                    font.family: themeRef.fontFamily
                }
                
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Click the refresh button to load images")
                    color: "#cccccc"
                    font.pixelSize: themeRef.fontSizeMd
                    font.family: themeRef.fontFamily
                }
            }
        }
    }
}
