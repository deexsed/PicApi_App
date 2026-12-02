pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import "../styles"

ViewportGrid {
    id: grid

    freezeGeometry: themeRef.windowGeometryChanging

    required property Theme themeRef
    required property string density
    required property bool showNsfw
    required property bool autoplay
    required property var sourceTitles
    signal imageClicked(string imageId, int index)

    readonly property int gap: width < 520 ? 10 : 14
    readonly property int rowGap: width < 520 ? 12 : 16
    readonly property int captionHeight: 47
    readonly property int scrollbarSpace: 10
    readonly property real prefetchDistance: Math.max(height * 2, cellHeight * 4,
        Math.min(height * 6, Math.max(0, verticalVelocity, middleScroll.velocity) * 1.25))
    readonly property bool needsMoreImages: !freezeGeometry && height > 0
        && contentHeight - (viewportOffset + height) <= prefetchDistance
    readonly property bool needsVisibleImages: !freezeGeometry && (count === 0
        || (needsMoreImages && (viewportOffset > 0 || contentHeight <= height + cellHeight)))
    readonly property int prefetchImagesPerSource: Math.max(4, Math.min(16, columns * 2))
    property int columns: 1
    property bool keyboardSelection: false
    property bool previewsLoading: false
    readonly property real viewportOffset: Math.max(0, contentY - originY)
    readonly property int firstVisibleIndex: Math.floor(viewportOffset / Math.max(1, cellHeight)) * columns
    readonly property int visibleEnd: Math.min(count, Math.ceil((viewportOffset + height) / Math.max(1, cellHeight)) * columns)

    function updateVisiblePreviewStatus() {
        let waiting = false
        if (themeRef.windowGeometryChanging)
            return
        if (visible && height > 0) {
            for (let i = firstVisibleIndex; i < visibleEnd; ++i) {
                const tile = itemAtIndex(i)
                if (!tile || tile.pooled) {
                    waiting = true
                    continue
                }
                if (tile.previewSkipped || tile.imageShown)
                    continue
                // A slow preview must not delay the ones already decoded.
                if (tile.thumbnailReady)
                    tile.presentedId = tile.imageId
                else
                    waiting = true
            }
        }
        previewsLoading = waiting
    }

    function schedulePreviewStatus() {
        Qt.callLater(updateVisiblePreviewStatus)
    }

    onFirstVisibleIndexChanged: schedulePreviewStatus()
    onVisibleEndChanged: schedulePreviewStatus()
    onVisibleChanged: {
        if (!visible)
            middleScroll.engaged = false
        schedulePreviewStatus()
    }
    onActiveFocusChanged: {
        if (!activeFocus)
            middleScroll.engaged = false
    }

    function resetPosition() {
        middleScroll.engaged = false
        cancelFlick()
        currentIndex = -1
        keyboardSelection = false
        positionViewAtBeginning()
    }

    function updateGeometry() {
        if (themeRef.windowGeometryChanging || width <= scrollbarSpace)
            return
        const target = density === "small" ? themeRef.imageSizeSmall
                     : density === "large" ? themeRef.imageSizeLarge
                     : themeRef.imageSizeNormal
        const available = width - scrollbarSpace
        const nextColumns = Math.max(1, Math.floor((available + gap) / (target + gap)))
        const nextWidth = Math.floor(available / nextColumns)
        const nextHeight = Math.round(Math.max(1, nextWidth - gap) * 0.75) + captionHeight + rowGap
        if (columns === nextColumns && cellWidth === nextWidth && cellHeight === nextHeight)
            return

        const top = Math.max(0, contentY - originY)
        const anchor = Math.min(count - 1, Math.floor(top / cellHeight) * columns)
        const offset = (top % cellHeight) / cellHeight
        cancelFlick()
        columns = nextColumns
        cellWidth = nextWidth
        cellHeight = nextHeight
        forceLayout()
        if (anchor >= 0) {
            positionViewAtIndex(anchor, GridView.Beginning)
            const wanted = originY + Math.floor(anchor / columns) * cellHeight + offset * cellHeight
            contentY = Math.min(wanted, originY + Math.max(0, contentHeight - height))
        }
    }

    onWidthChanged: Qt.callLater(updateGeometry)
    onDensityChanged: Qt.callLater(updateGeometry)
    Connections {
        target: grid.themeRef
        function onWindowGeometryChangingChanged() {
            if (!grid.themeRef.windowGeometryChanging) {
                Qt.callLater(grid.updateGeometry)
                grid.schedulePreviewStatus()
            }
        }
    }
    Component.onCompleted: updateGeometry()

    reuseItems: true
    cellWidth: themeRef.imageSizeNormal + gap
    cellHeight: Math.round(themeRef.imageSizeNormal * 0.75) + captionHeight + rowGap
    cacheBuffer: cellHeight
    boundsBehavior: Flickable.StopAtBounds
    keyNavigationEnabled: false
    currentIndex: -1
    activeFocusOnTab: true
    focus: true

    Keys.onPressed: event => {
        if (event.key === Qt.Key_Escape && middleScroll.engaged) {
            middleScroll.engaged = false
            event.accepted = true
        } else if (count > 0 && [Qt.Key_Left, Qt.Key_Right, Qt.Key_Up, Qt.Key_Down].includes(event.key)) {
            const step = event.key === Qt.Key_Left ? -1 : event.key === Qt.Key_Right ? 1
                       : event.key === Qt.Key_Up ? -columns : columns
            currentIndex = currentIndex < 0 ? Math.min(firstVisibleIndex, count - 1)
                : Math.max(0, Math.min(count - 1, currentIndex + step))
            keyboardSelection = true
            positionViewAtIndex(currentIndex, GridView.Contain)
            event.accepted = true
        } else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && currentIndex >= 0) {
            const image = model.getImageMetadata(currentIndex)
            if (image.id)
                imageClicked(image.id, currentIndex)
            event.accepted = true
        } else if (event.key === Qt.Key_Home && count > 0) {
            middleScroll.engaged = false
            currentIndex = 0
            keyboardSelection = true
            positionViewAtBeginning()
            event.accepted = true
        } else if (event.key === Qt.Key_End) {
            middleScroll.engaged = false
            if (count > 0) {
                currentIndex = count - 1
                keyboardSelection = true
            }
            positionViewAtEnd()
            event.accepted = true
        }
    }

    ScrollBar.vertical: ScrollBar {
        id: scroll
        policy: grid.contentHeight > grid.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
        width: grid.scrollbarSpace
        padding: 2
        hoverEnabled: true
        contentItem: Rectangle {
            implicitWidth: 6
            radius: 3
            color: scroll.hovered || scroll.pressed ? grid.themeRef.scrollbarHandleHover
                                                   : grid.themeRef.scrollbarHandle
        }
    }

    MouseArea {
        id: middleScroll
        parent: grid
        anchors.fill: parent
        z: 1
        acceptedButtons: engaged ? Qt.AllButtons : Qt.MiddleButton
        preventStealing: true
        hoverEnabled: engaged
        cursorShape: engaged ? Qt.SizeVerCursor : undefined

        property bool engaged: false
        property real pressX
        property real pressY
        property real pointerY
        readonly property real scrollEnd: grid.originY + Math.max(0, grid.contentHeight - grid.height)
        readonly property real velocity: {
            if (!engaged || !containsMouse)
                return 0
            const offset = pointerY - pressY
            const distance = Math.max(0, Math.abs(offset) - 10)
            return Math.sign(offset) * Math.min(2400, distance * (5 + distance * 0.045))
        }
        readonly property bool scrolling: velocity < 0 ? grid.contentY > grid.originY
            : velocity > 0 && grid.contentY < scrollEnd

        onScrollEndChanged: {
            if (scrollEnd <= grid.originY)
                engaged = false
        }

        onPressed: mouse => {
            if (engaged) {
                engaged = false
                return
            }
            if (scrollEnd <= grid.originY) {
                mouse.accepted = false
                return
            }
            grid.cancelFlick()
            grid.forceActiveFocus(Qt.MouseFocusReason)
            pressX = mouse.x
            pressY = mouse.y
            pointerY = mouse.y
            engaged = true
        }
        onPositionChanged: mouse => pointerY = mouse.y
        onCanceled: engaged = false
        onWheel: wheel => {
            engaged = false
            wheel.accepted = false
        }

        FrameAnimation {
            running: middleScroll.scrolling
            onTriggered: {
                const next = grid.contentY + middleScroll.velocity * Math.min(frameTime, 0.05)
                grid.contentY = Math.min(middleScroll.scrollEnd, Math.max(grid.originY, next))
            }
        }

        Rectangle {
            visible: middleScroll.engaged
            x: middleScroll.pressX - width / 2
            y: middleScroll.pressY - height / 2
            width: 28
            height: width
            radius: width / 2
            color: grid.themeRef.surface
            border.color: grid.themeRef.borderFocus

            Text {
                anchors.centerIn: parent
                text: "↕"
                color: grid.themeRef.textPrimary
                font.pixelSize: 17
            }
        }
    }

    delegate: Item {
        id: tile

        required property int index
        required property string imageId
        required property string imageUrl
        required property string previewUrl
        required property string sourceApi
        required property string tag
        required property var tags
        required property bool isFavorite
        required property bool isNsfw

        width: grid.cellWidth
        height: grid.cellHeight

        property bool pooled: false
        property string presentedId: ""
        readonly property bool thumbnailReady: card.thumbnailReady
        readonly property bool imageShown: card.imageReady
        readonly property bool previewSkipped: card.previewFailed
        readonly property real viewportTop: grid.contentY
        readonly property real viewportBottom: viewportTop + grid.height
        readonly property bool available: !pooled && grid.visible && grid.height > 0
        readonly property bool onScreen: available && y + height > viewportTop && y < viewportBottom
        readonly property bool nearScreen: available && y + height > viewportTop - grid.cellHeight
                                           && y < viewportBottom + grid.cellHeight
        onPreviewSkippedChanged: grid.schedulePreviewStatus()
        onThumbnailReadyChanged: grid.schedulePreviewStatus()
        onImageShownChanged: grid.schedulePreviewStatus()
        Component.onCompleted: grid.schedulePreviewStatus()
        GridView.onPooled: {
            pooled = true
            presentedId = ""
            grid.schedulePreviewStatus()
        }
        GridView.onReused: {
            pooled = false
            grid.schedulePreviewStatus()
        }

        ImageCard {
            id: card
            width: Math.max(1, tile.width - grid.gap)
            height: Math.max(1, tile.height - grid.rowGap)
            themeRef: grid.themeRef
            captionHeight: grid.captionHeight
            imageId: tile.imageId
            imageUrl: tile.imageUrl
            previewUrl: tile.previewUrl
            sourceApi: grid.sourceTitles[tile.sourceApi] ?? tile.sourceApi
            tag: tile.tag || tile.tags?.[0] || ""
            presented: tile.presentedId === tile.imageId
            favorite: tile.isFavorite
            concealed: tile.isNsfw && !grid.showNsfw
            loadMedia: tile.nearScreen
            inViewport: tile.onScreen
            autoplay: grid.autoplay
            scrolling: grid.moving || middleScroll.scrolling
            enabled: tile.onScreen
            onClicked: {
                grid.currentIndex = tile.index
                grid.keyboardSelection = false
                grid.imageClicked(tile.imageId, tile.index)
            }
            onFavoriteClicked: {
                imageModel.restoreForViewer(tile.index)
                favoriteManager.toggleFavorite(tile.imageId)
            }
        }

        Rectangle {
            anchors.fill: card
            visible: grid.activeFocus && grid.keyboardSelection && grid.currentIndex === tile.index
            color: "transparent"
            radius: grid.themeRef.radiusLg
            border.width: 2
            border.color: grid.themeRef.borderFocus
        }
    }
}
