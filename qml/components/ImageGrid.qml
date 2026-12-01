import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    
    required property QtObject themeRef
    property alias model: gridView.model
    property bool showNsfwImages: false  // Whether to show NSFW without blur
    property bool isLoading: false  // Whether more images are being loaded
    
    readonly property int targetCellSize: {
        var size = settingsManager.imageSize
        if (size === "small") return themeRef.imageSizeSmall
        if (size === "large") return themeRef.imageSizeLarge
        return themeRef.imageSizeNormal
    }
    
    readonly property int columns: {
        if (width <= 0) return 1
        var spacing = themeRef.spacingMd
        var targetSize = targetCellSize
        return Math.max(1, Math.floor(width / (targetSize + spacing)))
    }
    
    readonly property int cellSize: {
        if (columns <= 0) return targetCellSize
        var spacing = themeRef.spacingMd
        return Math.floor((width - spacing * (columns + 1)) / columns)
    }
    
    signal imageClicked(string imageId, int index)
    signal loadMoreRequested()

    property int lastRequestedCount: -1

    function checkLoadMore() {
        if (!visible || isLoading || !gridView.model || gridView.height <= 0
                || gridView.count === lastRequestedCount)
            return

        const viewportBottom = gridView.contentY + gridView.height
        const reserve = Math.max(gridView.height, 2 * gridView.cellHeight)
        if (gridView.contentHeight - viewportBottom <= reserve) {
            lastRequestedCount = gridView.count
            loadMoreRequested()
        }
    }

    onVisibleChanged: {
        if (visible) {
            lastRequestedCount = -1
            Qt.callLater(checkLoadMore)
        }
    }
    onIsLoadingChanged: {
        if (!isLoading)
            Qt.callLater(checkLoadMore)
    }

    GridView {
        id: gridView
        anchors.fill: parent
        cellWidth: root.cellSize + themeRef.spacingMd
        cellHeight: root.cellSize + themeRef.spacingMd
        clip: true
        cacheBuffer: cellHeight
        boundsBehavior: Flickable.StopAtBounds
        flickDeceleration: 2000  // Более плавное замедление
        maximumFlickVelocity: themeRef.flickVelocityMax
        preferredHighlightBegin: 0
        preferredHighlightEnd: 0
        displayMarginBeginning: 0
        displayMarginEnd: 0
        reuseItems: true
        
        onContentYChanged: Qt.callLater(root.checkLoadMore)
        onContentHeightChanged: Qt.callLater(root.checkLoadMore)
        onHeightChanged: Qt.callLater(root.checkLoadMore)
        
        property bool middleMouseScrolling: false
        property point middleMouseStartPos: Qt.point(0, 0)
        property real middleMouseStartContentY: 0
        
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.MiddleButton
            cursorShape: parent.middleMouseScrolling ? Qt.BlankCursor : Qt.ArrowCursor
            z: -1  // Behind GridView
            
            onPressed: function(mouse) {
                if (mouse.button === Qt.MiddleButton) {
                    gridView.middleMouseScrolling = true
                    gridView.middleMouseStartPos = Qt.point(mouse.x, mouse.y)
                    gridView.middleMouseStartContentY = gridView.contentY
                }
            }
            
            onPositionChanged: function(mouse) {
                if (gridView.middleMouseScrolling) {
                    var deltaY = mouse.y - gridView.middleMouseStartPos.y
                    var newContentY = gridView.middleMouseStartContentY - deltaY
                    gridView.contentY = Math.max(0, Math.min(gridView.contentHeight - gridView.height, newContentY))
                }
            }
            
            onReleased: function(mouse) {
                if (mouse.button === Qt.MiddleButton) {
                    gridView.middleMouseScrolling = false
                }
            }
            
            Rectangle {
                anchors.centerIn: parent
                width: themeRef.iconXxl
                height: themeRef.iconXxl
                radius: themeRef.radius3xl
                color: themeRef.glass
                border.width: themeRef.borderWidthThin
                border.color: themeRef.glassBorder
                visible: gridView.middleMouseScrolling
                z: 1000
                
                Icon {
                    anchors.centerIn: parent
                    size: themeRef.iconMd
                    source: gridView.contentY < gridView.middleMouseStartContentY ? 
                            "resources/icons/chevron-up.svg" : "resources/icons/chevron-down.svg"
                    color: themeRef.accent
                }
            }
        }
        
        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
            
            background: Rectangle {
                implicitWidth: themeRef.scrollbarWidth
                color: themeRef.transparent
            }
            
            contentItem: Rectangle {
                implicitWidth: themeRef.scrollbarWidth
                radius: themeRef.scrollbarWidth / 2
                color: parent.hovered ? themeRef.scrollbarHandleHover : themeRef.scrollbarHandle
                opacity: parent.active ? themeRef.opacityFull : themeRef.opacityDisabled
                
                Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                Behavior on opacity { NumberAnimation { duration: themeRef.animNormal } }
            }
        }
        
        delegate: Item {
            id: delegateItem
            width: root.cellSize
            height: root.cellSize
            
            property bool pooled: false
            readonly property real viewportTop: gridView.contentY
            readonly property real viewportBottom: viewportTop + gridView.height
            readonly property bool inViewport: !pooled && gridView.visible
                && y + height > viewportTop && y < viewportBottom
            readonly property bool nearViewport: !pooled && gridView.visible && gridView.height > 0
                && y + height > viewportTop - gridView.cellHeight
                && y < viewportBottom + gridView.cellHeight

            GridView.onPooled: pooled = true
            GridView.onReused: pooled = false

            ImageCard {
                id: imageCard
                anchors.fill: parent
                
                themeRef: root.themeRef
                imageId: model.imageId || ""
                sourceApi: model.sourceApi || ""
                tag: model.tag || ""
                tags: model.tags || []
                isFavorite: model.isFavorite || false
                isNsfw: model.isNsfw || false
                showNsfw: root.showNsfwImages
                imageIndex: index
                loadMedia: delegateItem.nearViewport
                inViewport: delegateItem.inViewport
                
                onClicked: root.imageClicked(model.imageId, index)
                onFavoriteClicked: {
                    if (userActionTracker) {
                        var isFavorite = favoriteManager.isFavorite(model.imageId)
                        userActionTracker.recordUserAction("Favorite toggled in grid", {
                            "imageId": model.imageId,
                            "imageIndex": index,
                            "wasFavorite": isFavorite,
                            "isFavorite": !isFavorite,
                            "type": "FavoriteToggle"
                        })
                    }
                    favoriteManager.toggleFavorite(model.imageId)
                }
            }
        }
        
        onModelChanged: {
            root.lastRequestedCount = -1
            Qt.callLater(root.checkLoadMore)
        }

        Connections {
            target: gridView.model
            function onModelReset() {
                root.lastRequestedCount = -1
                Qt.callLater(root.checkLoadMore)
            }
            function onCountChanged() { Qt.callLater(root.checkLoadMore) }
        }

        footer: Item {
            width: gridView.width
            height: root.isLoading ? 100 : 0
            visible: root.isLoading
            
            Behavior on height {
                NumberAnimation { 
                    duration: themeRef.animFast
                    easing.type: Easing.OutCubic
                }
            }
            
            Rectangle {
                anchors.fill: parent
                color: themeRef.transparent
            
            Row {
                anchors.centerIn: parent
                    spacing: themeRef.spacingLg
                visible: root.isLoading
                
                    Item {
                        width: themeRef.iconLg
                        height: width
                        anchors.verticalCenter: parent.verticalCenter
                        
                        Canvas {
                            id: footerProgressCanvas
                            anchors.fill: parent
                            
                            property real rotationAngle: 0
                            property real arcLength: 0.6
                            
                            onPaint: {
                                var ctx = getContext("2d")
                                ctx.reset()
                                
                                var centerX = width / 2
                                var centerY = height / 2
                                var radius = (Math.min(width, height) - 4) / 2
                                var lineWidth = 3
                                
                                var startAngle = (rotationAngle * Math.PI / 180) - Math.PI / 2
                                var endAngle = startAngle + (arcLength * 2 * Math.PI)
                                
                                ctx.beginPath()
                                ctx.arc(centerX, centerY, radius, 0, 2 * Math.PI)
                                ctx.strokeStyle = Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.2)
                                ctx.lineWidth = lineWidth
                                ctx.lineCap = "round"
                                ctx.stroke()
                                
                                ctx.beginPath()
                                ctx.arc(centerX, centerY, radius, startAngle, endAngle)
                                ctx.strokeStyle = themeRef.accent
                                ctx.lineWidth = lineWidth
                                ctx.lineCap = "round"
                                ctx.stroke()
                            }
                            
                            NumberAnimation on rotationAngle {
                                running: root.isLoading
                                from: 0
                                to: 360
                                duration: themeRef.animVerySlow
                                loops: Animation.Infinite
                            }
                            
                            SequentialAnimation on arcLength {
                    running: root.isLoading
                                loops: Animation.Infinite
                                NumberAnimation {
                                    from: 0.2
                                    to: 0.8
                                    duration: themeRef.animSlow
                                    easing.type: Easing.InOutQuad
                                }
                                NumberAnimation {
                                    from: 0.8
                                    to: 0.2
                                    duration: themeRef.animSlow
                                    easing.type: Easing.InOutQuad
                                }
                            }
                            
                            onRotationAngleChanged: requestPaint()
                            onArcLengthChanged: requestPaint()
                        }
                }
                
                Text {
                    text: qsTr("Loading more...")
                        color: themeRef.textSecondary
                        font.pixelSize: themeRef.fontSizeMd
                    font.family: themeRef.fontSecondary
                        font.weight: Font.Medium
                    anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
        }
    }
}
