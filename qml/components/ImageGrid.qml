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
    readonly property int targetCellSize: {
        var size = settingsManager.imageSize
        if (size === "small") return themeRef.imageSizeSmall
        if (size === "large") return themeRef.imageSizeLarge
        return themeRef.imageSizeNormal
    }
    
    // Calculate columns based on available width and target cell size
    readonly property int columns: {
        if (width <= 0) return 1
        var spacing = themeRef.spacingMd
        var targetSize = targetCellSize
        return Math.max(1, Math.floor(width / (targetSize + spacing)))
    }
    
    // Calculate cell size
    readonly property int cellSize: {
        if (columns <= 0) return targetCellSize
        var spacing = themeRef.spacingMd
        return Math.floor((width - spacing * (columns + 1)) / columns)
    }
    
    // Дебаунс таймер для оптимизации частых вызовов checkLoadMore
    // Увеличена задержка для снижения нагрузки на CPU
    Timer {
        id: loadMoreDebounce
        interval: 300  // 300ms задержка (увеличено с 200ms)
        onTriggered: checkLoadMore()
    }
    
    // Check for more content when layout changes (с дебаунсом)
    onColumnsChanged: {
        loadMoreDebounce.restart()
    }
    
    onWidthChanged: {
        loadMoreDebounce.restart()
    }
    
    signal imageClicked(string imageId, int index)
    signal loadMoreRequested()  // Emitted when user scrolls near the end
    
    // Prevent multiple simultaneous load requests
    property bool _loadRequestPending: false
    
    // Function to check if more content should be loaded
    function checkLoadMore() {
        if (root._loadRequestPending || root.isLoading || !gridView.model) {
            return
        }
        
        // If content doesn't fill the viewport, load more immediately
        if (gridView.contentHeight <= gridView.height) {
            root._loadRequestPending = true
            root.loadMoreRequested()
            return
        }
        
        // For scrolling: check if user is near the end
        var distanceFromEnd = gridView.contentHeight - (gridView.contentY + gridView.height)
        // Load more when within 2 screen heights of the end
        if (distanceFromEnd < gridView.height * 2 && distanceFromEnd >= 0) {
            root._loadRequestPending = true
            root.loadMoreRequested()
        }
    }
    
    // Reset load request flag when loading finishes
    onIsLoadingChanged: {
        if (!isLoading) {
            // Reset flag after a short delay to allow content to render
            Qt.callLater(function() {
                root._loadRequestPending = false
                // Check again after loading completes in case we need more content
                Qt.callLater(function() {
                    checkLoadMore()
                })
            })
        }
    }
    
    // Check on component completion (с дебаунсом)
    Component.onCompleted: {
        loadMoreDebounce.restart()
    }
    
    GridView {
        id: gridView
        anchors.fill: parent
        model: root.model
        cellWidth: root.cellSize + themeRef.spacingMd
        cellHeight: root.cellSize + themeRef.spacingMd
        clip: true
        cacheBuffer: Math.max(0, (root.cellSize + themeRef.spacingMd) * 1)  // Кэшировать 1 экран вперед и назад (уменьшено для экономии ОЗУ)
        boundsBehavior: Flickable.StopAtBounds
        flickDeceleration: 2000  // Более плавное замедление
        maximumFlickVelocity: themeRef.flickVelocityMax
        preferredHighlightBegin: 0
        preferredHighlightEnd: 0
        
        // Infinite scroll: detect when user is near the end (с дебаунсом)
        onContentYChanged: {
            loadMoreDebounce.restart()
        }
        
        // Check when content height changes (new images loaded) (с дебаунсом)
        onContentHeightChanged: {
            loadMoreDebounce.restart()
        }
        
        // Middle mouse button scrolling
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
            
            // Visual indicator for middle mouse scrolling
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
                    size: 20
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
                onFavoriteClicked: {
                    // Логировать клик по избранному в сетке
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
        
        // Check for more content when model changes (с дебаунсом)
        onModelChanged: {
            loadMoreDebounce.restart()
        }
        
        // Also check when count changes (new items added)
        Connections {
            target: gridView.model
            function onCountChanged() {
                Qt.callLater(function() {
                    checkLoadMore()
                })
            }
        }
        
        // Loading indicator footer
        footer: Item {
            width: gridView.width
            height: root.isLoading ? 80 : 0
            visible: root.isLoading
            
            Behavior on height {
                NumberAnimation { duration: 200 }
            }
            
            Row {
                anchors.centerIn: parent
                spacing: themeRef.spacingMd
                visible: root.isLoading
                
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
