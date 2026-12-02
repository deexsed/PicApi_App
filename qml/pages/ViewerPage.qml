pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as Basic
import QtQuick.Dialogs
import QtQuick.Layouts
import "../components" as Components
import "../styles" as Styles

FocusScope {
    id: root

    required property Styles.Theme themeRef
    property bool fullscreen: false
    property string imageId
    property var collectionIds: null
    property var collectionManager: null
    property int imageIndex: -1
    property var imageInfo: null
    property bool gifPlaying: settingsManager.autoplayGif && themeRef.motionEnabled
    property bool desktopDetailsOpen: true
    property bool compactDetailsOpen: false
    property real zoom: 1
    property string pendingNextFrom
    property bool pendingFromOutsideGallery: false
    property int savedProbeSequence: 0
    property string savedProbeKey
    property string savedProbeImageId
    property bool savedProbeDirty: false
    property string checkedSavedImageId
    property bool selectedImageSaved: false

    readonly property bool wide: width >= 900
    readonly property bool detailsOpen: wide ? desktopDetailsOpen : compactDetailsOpen
    readonly property int inset: width >= 720 ? 24 : width >= 420 ? 14 : 8
    readonly property int controlSize: width < 420 ? 40 : 44
    readonly property string imageUrl: imageInfo?.url ?? ""
    readonly property string sourceName: {
        const source = imageInfo?.sourceApi
        return source ? apiModel.sourceNames[source] || source : qsTr("Unknown source")
    }
    readonly property var tags: imageInfo?.tags?.length ? imageInfo.tags : imageInfo?.tag ? [imageInfo.tag] : []
    readonly property bool animated: media.ready ? media.animated : !!imageInfo?.isGif
    readonly property Image currentImage: animated ? animatedImage : stillImage
    readonly property bool imageReady: media.ready && currentImage.status === Image.Ready
    readonly property bool imageBusy: media.loading || currentImage.status === Image.Loading
    readonly property bool imageFailed: media.failed || currentImage.status === Image.Error
    readonly property var orderedCollectionIds: {
        if (collectionIds === null || !collectionManager)
            return null
        const retained = new Set(collectionManager.imageIds)
        return collectionIds.filter(id => id === imageId || retained.has(id))
    }
    readonly property int collectionIndex: orderedCollectionIds?.indexOf(imageId) ?? -1
    readonly property int displayIndex: orderedCollectionIds === null ? imageIndex : collectionIndex
    readonly property int displayCount: orderedCollectionIds === null ? imageModel.count : orderedCollectionIds.length
    readonly property bool canGoPrevious: orderedCollectionIds === null
        ? imageModel.count > (imageIndex < 0 ? 0 : 1) : collectionIndex > 0
    readonly property bool canGoNext: !!imageId && (orderedCollectionIds === null
        ? !pendingNextFrom : collectionIndex >= 0 && collectionIndex + 1 < displayCount)
    readonly property string format: {
        if (animated)
            return "GIF"
        const path = imageUrl.replace(/^https?:\/\/[^/?#]+/i, "").split(/[?#]/, 1)[0]
        const match = path.match(/\.([a-z0-9]{2,5})$/i)
        return match ? match[1].toUpperCase() : qsTr("Unknown")
    }
    readonly property string dimensions: imageReady
        ? qsTr("%1 × %2 px").arg(currentImage.sourceSize.width).arg(currentImage.sourceSize.height) : ""

    signal closeRequested()
    signal fullscreenRequested()
    signal navigateImage(int newIndex)
    signal navigateCollectionImage(string imageId)
    signal loadMoreRequested(bool nsfw)

    focus: true

    function refreshImage() {
        imageIndex = visible && imageId ? imageModel.indexOf(imageId) : -1
        imageInfo = !visible || !imageId ? null : imageIndex >= 0
                  ? imageModel.getImageMetadata(imageIndex) : imageManager.getImageMetadata(imageId)
    }

    function scheduleSavedStatus() {
        if (!visible || !detailsOpen || !imageId)
            return
        savedProbeDirty = true
        Qt.callLater(requestSavedStatus)
    }

    function requestSavedStatus() {
        if (!savedProbeDirty || savedProbeKey || !visible || !detailsOpen || !imageId)
            return
        savedProbeDirty = false
        savedProbeImageId = imageId
        savedProbeKey = "viewer:" + (++savedProbeSequence)
        cacheManager.requestSavedImages([imageId], savedProbeKey)
    }

    function track(action, type, details) {
        userActionTracker?.recordUserAction(action, Object.assign({
            imageId: imageId,
            imageIndex: imageIndex,
            imageUrl: imageUrl,
            sourceApi: imageInfo?.sourceApi ?? "",
            type: type
        }, details))
    }

    function setDetails(open) {
        if (wide)
            desktopDetailsOpen = open
        else if (open)
            detailsPopup.open()
        else
            detailsPopup.close()
    }

    function openSaveDialog() {
        track("Save image dialog opened", "ImageSave")
        saveDialog.targetId = imageId
        saveDialog.open()
    }

    function navigatePrevious() {
        if (!canGoPrevious)
            return
        if (orderedCollectionIds !== null)
            navigateCollectionImage(orderedCollectionIds[collectionIndex - 1])
        else
            navigateImage(imageIndex > 0 ? imageIndex - 1 : imageModel.count - 1)
    }

    function navigateNext() {
        if (!imageId)
            return
        if (orderedCollectionIds !== null) {
            if (canGoNext)
                navigateCollectionImage(orderedCollectionIds[collectionIndex + 1])
            return
        }
        const next = imageIndex + 1
        if (next >= imageModel.count) {
            pendingNextFrom = imageId
            pendingFromOutsideGallery = imageIndex < 0
            if (!apiManager.isLoading) {
                loadMoreRequested(settingsManager.nsfwEnabled)
                Qt.callLater(completePendingNavigation)
            }
            return
        }
        if (next >= imageModel.count - 3 && !apiManager.isLoading)
            loadMoreRequested(settingsManager.nsfwEnabled)
        navigateImage(next)
    }

    function completePendingNavigation() {
        const from = pendingNextFrom
        if (!from || !visible || imageId !== from)
            return
        const index = imageModel.indexOf(from)
        if ((index >= 0 || pendingFromOutsideGallery) && index + 1 < imageModel.count) {
            pendingNextFrom = ""
            navigateImage(index + 1)
        } else if (!apiManager.isLoading) {
            pendingNextFrom = ""
        }
    }

    function togglePlayback(action) {
        gifPlaying = !gifPlaying
        track(action, "ImageView", { playing: gifPlaying })
    }

    function resetZoom() {
        zoom = 1
        if (viewport) {
            viewport.cancelFlick()
            viewport.contentX = 0
            viewport.contentY = 0
        }
    }

    function transformViewport(value, from, to) {
        const next = Math.max(1, Math.min(4, value))
        if (!imageReady || (next === zoom && from.x === to.x && from.y === to.y))
            return
        viewport.cancelFlick()
        const fromCenterX = viewport.contentX + from.x - viewport.contentWidth / 2
        const fromCenterY = viewport.contentY + from.y - viewport.contentHeight / 2
        const ratio = next / zoom
        zoom = next
        const newWidth = Math.max(viewport.width, currentImage.paintedWidth * next)
        const newHeight = Math.max(viewport.height, currentImage.paintedHeight * next)
        viewport.contentX = Math.max(0, Math.min(newWidth - viewport.width, newWidth / 2 + fromCenterX * ratio - to.x))
        viewport.contentY = Math.max(0, Math.min(newHeight - viewport.height, newHeight / 2 + fromCenterY * ratio - to.y))
    }

    function zoomAt(value, position) {
        transformViewport(value, position, position)
    }

    function zoomCentered(value) {
        zoomAt(value, Qt.point(viewport.width / 2, viewport.height / 2))
    }

    onImageIdChanged: {
        pendingNextFrom = ""
        checkedSavedImageId = ""
        gifPlaying = settingsManager.autoplayGif && themeRef.motionEnabled
        refreshImage()
        scheduleSavedStatus()
        resetZoom()
        if (slideshow.running)
            slideshow.restart()
    }
    onWideChanged: {
        if (wide && compactDetailsOpen)
            detailsPopup.close()
    }
    onDetailsOpenChanged: scheduleSavedStatus()
    onVisibleChanged: {
        refreshImage()
        if (visible) {
            forceActiveFocus()
            scheduleSavedStatus()
            if (themeRef.motionEnabled)
                stageIntro.restart()
        } else {
            detailsPopup.close()
            pendingNextFrom = ""
            checkedSavedImageId = ""
        }
    }
    Component.onCompleted: refreshImage()

    Keys.onLeftPressed: {
        root.track("Keyboard navigation: previous image", "ImageNavigation", { key: "Left" })
        root.navigatePrevious()
    }
    Keys.onRightPressed: {
        root.track("Keyboard navigation: next image", "ImageNavigation", { key: "Right" })
        root.navigateNext()
    }
    Keys.onEscapePressed: {
        if (root.fullscreen) {
            root.fullscreenRequested()
            return
        }
        root.track("Keyboard navigation: close viewer", "ViewerClose", { key: "Escape" })
        root.closeRequested()
    }
    Keys.onSpacePressed: event => {
        event.accepted = root.animated && root.imageReady
        if (event.accepted)
            root.togglePlayback("Keyboard navigation: GIF play/pause")
    }

    Components.MediaSource {
        id: media
        imageId: root.imageId
        imageUrl: root.imageUrl
        active: root.visible
        highPriority: true
    }

    Timer {
        id: slideshow
        interval: settingsManager.slideshowInterval * 1000
        running: root.visible && settingsManager.slideshowEnabled && root.displayIndex >= 0
                 && (root.orderedCollectionIds === null || root.canGoNext) && !saveDialog.visible
        repeat: true
        onTriggered: root.navigateNext()
    }

    Connections {
        target: imageModel
        function onCountChanged() {
            if (root.pendingNextFrom)
                Qt.callLater(root.completePendingNavigation)
            if (root.visible && root.imageId &&
                (root.imageIndex !== imageModel.indexOf(root.imageId) || !root.imageUrl)) {
                root.refreshImage()
            }
        }
        function onModelReset() { root.refreshImage() }
        function onDataChanged(topLeft, bottomRight, roles) {
            if (root.imageIndex >= topLeft.row && root.imageIndex <= bottomRight.row)
                root.refreshImage()
        }
    }

    Connections {
        target: favoriteManager
        function onFavoriteToggled(imageId, isFavorite) {
            if (imageId === root.imageId && root.imageIndex < 0)
                root.refreshImage()
        }
    }

    Connections {
        target: imageManager
        function onImageCached(imageId) {
            if (root.visible && root.imageId === imageId && root.imageIndex < 0)
                root.refreshImage()
        }
    }

    Connections {
        target: cacheManager
        function onDiskCacheSizeChanged() { root.scheduleSavedStatus() }
        function onSavedImagesReady(requestId, ids) {
            if (requestId !== root.savedProbeKey)
                return
            if (root.visible && root.imageId === root.savedProbeImageId) {
                root.checkedSavedImageId = root.imageId
                root.selectedImageSaved = ids.includes(root.imageId)
            }
            root.savedProbeKey = ""
            if (root.savedProbeDirty)
                Qt.callLater(root.requestSavedStatus)
        }
    }

    Connections {
        target: settingsManager
        function onAutoplayGifChanged() {
            root.gifPlaying = settingsManager.autoplayGif && root.themeRef.motionEnabled
        }
    }

    Connections {
        target: root.themeRef
        function onMotionEnabledChanged() {
            root.gifPlaying = settingsManager.autoplayGif && root.themeRef.motionEnabled
        }
    }

    Connections {
        target: apiManager
        function onIsLoadingChanged() {
            if (!apiManager.isLoading && root.pendingNextFrom)
                Qt.callLater(root.completePendingNavigation)
        }
    }

    FolderDialog {
        id: saveDialog
        title: qsTr("Select folder to save image")
        property string targetId

        onAccepted: imageManager.saveImageToFolder(targetId, selectedFolder)
    }

    Rectangle {
        anchors.fill: parent
        color: root.themeRef.background
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.inset
        spacing: root.inset >= 14 ? 14 : 8

        RowLayout {
            Layout.fillWidth: true
            spacing: root.width >= 480 ? 10 : 2

            ViewerButton {
                iconName: "back"
                text: qsTr("Back")
                onClicked: {
                    root.track("Viewer closed", "ViewerClose")
                    root.closeRequested()
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 2

                Basic.Label {
                    Layout.fillWidth: true
                    visible: root.width >= 560
                    text: qsTr("Image viewer")
                    color: root.themeRef.textSecondary
                    font.family: root.themeRef.fontMono
                    font.pixelSize: 11
                    elide: Text.ElideRight
                }

                Basic.Label {
                    Layout.fillWidth: true
                    text: root.sourceName
                    color: root.themeRef.textPrimary
                    font.family: root.themeRef.fontDisplay
                    font.pixelSize: root.width >= 640 ? 28 : root.width >= 420 ? 20 : 16
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    Accessible.role: Accessible.Heading
                }
            }

            ViewerButton {
                iconName: "heart"
                text: root.imageInfo?.isFavorite ? qsTr("Remove from favorites") : qsTr("Add to favorites")
                selected: !!root.imageInfo?.isFavorite
                icon.color: selected ? root.themeRef.ruby : root.themeRef.textPrimary
                enabled: !!root.imageUrl
                onClicked: {
                    const wasFavorite = !!root.imageInfo?.isFavorite
                    favoriteManager.toggleFavorite(root.imageId)
                    root.track("Favorite toggled in viewer", "FavoriteToggle",
                               { wasFavorite: wasFavorite, isFavorite: !wasFavorite })
                }
            }

            ViewerButton {
                iconName: "download"
                text: qsTr("Save image")
                enabled: !!root.imageUrl
                onClicked: root.openSaveDialog()
            }

            ViewerButton {
                iconName: "external-link"
                text: qsTr("Open in browser")
                enabled: /^https?:\/\//i.test(root.imageUrl)
                onClicked: {
                    root.track("Image opened in browser", "ImageOpenExternal")
                    Qt.openUrlExternally(root.imageUrl)
                }
            }

            ViewerButton {
                iconName: root.fullscreen ? "window-restore" : "square"
                text: root.fullscreen ? qsTr("Exit full screen") : qsTr("Full screen")
                onClicked: root.fullscreenRequested()
            }

            ViewerButton {
                id: detailsButton
                iconName: "info"
                text: qsTr("Image Information")
                selected: root.detailsOpen
                onClicked: root.setDetails(!root.detailsOpen)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0
            spacing: 14

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 0
                Layout.minimumHeight: 0
                spacing: 8

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 0
                    radius: root.themeRef.radiusLg
                    color: root.themeRef.mediaCanvas
                    border.color: root.themeRef.border

                    OpacityAnimator on opacity {
                        id: stageIntro
                        running: false
                        from: 0.76
                        to: 1
                        duration: 160
                        easing.type: Easing.BezierSpline
                        easing.bezierCurve: root.themeRef.easeOut
                    }

                    Flickable {
                        id: viewport
                        anchors.fill: parent
                        anchors.margins: root.width >= 600 ? 20 : 8
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        interactive: root.zoom > 1 && !pinch.active
                        contentWidth: Math.max(width, root.currentImage.paintedWidth * root.zoom)
                        contentHeight: Math.max(height, root.currentImage.paintedHeight * root.zoom)
                        onWidthChanged: returnToBounds()
                        onHeightChanged: returnToBounds()

                        Item {
                            width: viewport.contentWidth
                            height: viewport.contentHeight

                            Image {
                                id: stillImage
                                anchors.centerIn: parent
                                width: viewport.width
                                height: viewport.height
                                scale: root.zoom
                                visible: root.imageReady && !root.animated
                                source: media.ready && !media.animated ? media.source.toString() + "/full" : ""
                                asynchronous: true
                                cache: false
                                fillMode: Image.PreserveAspectFit
                            }

                            AnimatedImage {
                                id: animatedImage
                                anchors.centerIn: parent
                                width: viewport.width
                                height: viewport.height
                                scale: root.zoom
                                visible: root.imageReady && root.animated
                                playing: root.visible && root.animated && root.gifPlaying
                                paused: root.themeRef.windowGeometryChanging
                                source: media.ready && media.animated ? media.source : ""
                                asynchronous: true
                                cache: false
                                fillMode: Image.PreserveAspectFit
                            }
                        }

                        TapHandler {
                            parent: viewport
                            enabled: root.imageReady
                            exclusiveSignals: TapHandler.SingleTap | TapHandler.DoubleTap
                            onSingleTapped: {
                                if (root.animated)
                                    root.togglePlayback("GIF play/pause toggled")
                            }
                            onDoubleTapped: point => root.zoomAt(root.zoom > 1 ? 1 : 2, point.position)
                        }

                        WheelHandler {
                            parent: viewport
                            target: null
                            enabled: root.imageReady
                            onWheel: event => {
                                const delta = event.angleDelta.y || event.pixelDelta.y
                                if (delta)
                                    root.zoomAt(root.zoom * Math.pow(1.2, delta / 120), Qt.point(event.x, event.y))
                            }
                        }

                        PinchHandler {
                            parent: viewport
                            id: pinch
                            target: null
                            enabled: root.imageReady
                            property real previousScale: 1
                            property point previousPosition

                            onActiveChanged: {
                                if (active) {
                                    previousScale = activeScale
                                    previousPosition = centroid.position
                                    viewport.cancelFlick()
                                }
                            }
                            onUpdated: {
                                if (!active)
                                    return
                                const position = centroid.position
                                root.transformViewport(root.zoom * activeScale / previousScale,
                                                       previousPosition, position)
                                previousScale = activeScale
                                previousPosition = position
                            }
                        }
                    }

                    ColumnLayout {
                        anchors.centerIn: parent
                        width: Math.min(320, Math.max(0, parent.width - 24))
                        spacing: 10
                        visible: root.imageBusy || root.imageFailed || !root.imageId

                        Components.LoadingIndicator {
                            themeRef: root.themeRef
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: 32
                            Layout.preferredHeight: 32
                            visible: root.imageBusy
                            running: visible && root.visible
                        }

                        Components.Icon {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: 24
                            Layout.preferredHeight: 24
                            visible: !root.imageBusy
                            source: root.imageId ? "resources/icons/warning.svg" : "resources/icons/image.svg"
                            color: root.imageId ? root.themeRef.error : root.themeRef.textMuted
                        }

                        Basic.Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                            text: root.imageBusy ? qsTr("Loading image…")
                                  : root.imageId ? qsTr("Failed to load image") : qsTr("No image selected")
                            color: root.themeRef.textSecondary
                            font.family: root.themeRef.fontFamily
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: transport.implicitHeight + 8
                    color: root.themeRef.surface
                    radius: root.themeRef.radiusLg
                    border.color: root.themeRef.border

                    GridLayout {
                        id: transport
                        readonly property bool stacked: width < navigationControls.implicitWidth +
                                                                 transportTools.implicitWidth + columnSpacing
                        readonly property bool showFacts: width >= 628
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 4
                        columns: stacked ? 1 : showFacts ? 3 : 2
                        columnSpacing: 4
                        rowSpacing: 2

                        Basic.Label {
                            visible: transport.showFacts
                            Layout.row: 0
                            Layout.column: 0
                            Layout.fillWidth: true
                            Layout.preferredWidth: transportTools.implicitWidth
                            Layout.minimumWidth: 0
                            Layout.leftMargin: 10
                            text: root.imageReady ? root.format + "    /    " + root.dimensions : ""
                            color: root.themeRef.textSecondary
                            font.family: root.themeRef.fontMono
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }

                        RowLayout {
                            id: navigationControls
                            Layout.row: 0
                            Layout.column: transport.showFacts ? 1 : 0
                            Layout.fillWidth: !transport.showFacts
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 1

                            Item { Layout.fillWidth: true; visible: !transport.showFacts }

                            ViewerButton {
                                iconName: "chevron-left"
                                text: qsTr("Previous image")
                                enabled: root.canGoPrevious
                                onClicked: root.navigatePrevious()
                            }

                            Basic.Label {
                                Layout.preferredWidth: 72
                                horizontalAlignment: Text.AlignHCenter
                                text: root.pendingNextFrom ? qsTr("Loading…")
                                      : root.displayIndex >= 0 ? qsTr("%1 / %2").arg(root.displayIndex + 1).arg(root.displayCount)
                                      : "—"
                                color: root.themeRef.textPrimary
                                elide: Text.ElideRight
                                font.family: root.themeRef.fontMono
                                font.pixelSize: 12
                            }

                            ViewerButton {
                                iconName: "chevron-right"
                                text: qsTr("Next image")
                                enabled: root.canGoNext
                                onClicked: root.navigateNext()
                            }

                            Item { Layout.fillWidth: true; visible: !transport.showFacts }
                        }

                        RowLayout {
                            id: transportTools
                            Layout.row: transport.stacked ? 1 : 0
                            Layout.column: transport.stacked ? 0 : transport.showFacts ? 2 : 1
                            Layout.alignment: transport.stacked ? Qt.AlignHCenter : Qt.AlignRight
                            Layout.fillWidth: transport.showFacts
                            spacing: 1

                            Item { Layout.fillWidth: true; visible: transport.showFacts }

                            ViewerButton {
                                iconName: root.gifPlaying ? "pause" : "play"
                                text: root.gifPlaying ? qsTr("Pause GIF") : qsTr("Play GIF")
                                visible: root.animated
                                enabled: root.imageReady
                                onClicked: root.togglePlayback("GIF play/pause toggled")
                            }

                            ViewerButton {
                                iconName: settingsManager.slideshowEnabled ? "pause" : "slideshow"
                                text: settingsManager.slideshowEnabled
                                      ? qsTr("Stop slideshow (%1 s)").arg(settingsManager.slideshowInterval)
                                      : qsTr("Start slideshow")
                                selected: settingsManager.slideshowEnabled
                                enabled: root.displayIndex >= 0
                                onClicked: {
                                    const enabled = !settingsManager.slideshowEnabled
                                    root.track("Slideshow toggled in viewer", "SettingsChange", { enabled: enabled })
                                    settingsManager.slideshowEnabled = enabled
                                }
                            }

                            Rectangle {
                                Layout.preferredWidth: 1
                                Layout.preferredHeight: 17
                                Layout.leftMargin: 3
                                Layout.rightMargin: 3
                                color: root.themeRef.divider
                            }

                            ViewerButton {
                                iconName: "minus"
                                text: qsTr("Zoom out")
                                enabled: root.imageReady && root.zoom > 1
                                onClicked: root.zoomCentered(root.zoom / 1.25)
                            }

                            ViewerButton {
                                showText: true
                                text: Math.round(root.zoom * 100) + "%"
                                accessibleLabel: qsTr("Reset zoom")
                                enabled: root.imageReady
                                onClicked: root.resetZoom()
                            }

                            ViewerButton {
                                iconName: "add"
                                text: qsTr("Zoom in")
                                enabled: root.imageReady && root.zoom < 4
                                onClicked: root.zoomCentered(root.zoom * 1.25)
                            }
                        }
                    }
                }
            }

            Loader {
                Layout.fillHeight: true
                Layout.preferredWidth: root.width >= 1120 ? 304 : 272
                Layout.minimumHeight: 0
                active: root.visible && root.wide && root.desktopDetailsOpen
                visible: active
                sourceComponent: inspectorContent
            }
        }
    }

    Basic.Popup {
        id: detailsPopup
        parent: Basic.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(400, parent ? parent.width - 2 * root.inset : 400)
        height: Math.min(610, parent ? parent.height - 2 * root.inset : 610)
        padding: 0
        modal: true
        focus: true
        closePolicy: Basic.Popup.CloseOnEscape | Basic.Popup.CloseOnPressOutside
        background: null
        onAboutToShow: root.compactDetailsOpen = true
        onAboutToHide: root.compactDetailsOpen = false
        onClosed: {
            if (root.visible)
                detailsButton.forceActiveFocus()
        }

        contentItem: Loader {
            active: detailsPopup.visible
            sourceComponent: inspectorContent
        }

        enter: Transition {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: root.themeRef.motionEnabled ? 170 : 0
                easing.type: Easing.BezierSpline
                easing.bezierCurve: root.themeRef.easeOut
            }
        }

        Basic.Overlay.modal: Rectangle {
            color: Qt.rgba(root.themeRef.overlay.r, root.themeRef.overlay.g, root.themeRef.overlay.b, 0.48)
        }
    }

    Component {
        id: inspectorContent

        Components.ViewerInspector {
            themeRef: root.themeRef
            imageId: root.imageId
            imageUrl: root.imageUrl
            sourceName: root.sourceName
            format: root.imageUrl ? root.format : ""
            dimensions: root.dimensions
            statusText: !root.imageUrl ? "" : root.imageFailed ? qsTr("Failed to load image")
                        : root.imageBusy ? qsTr("Loading image…")
                        : root.checkedSavedImageId === root.imageId && root.selectedImageSaved ? qsTr("Saved in cache")
                        : media.ready ? qsTr("Cached")
                        : root.checkedSavedImageId === root.imageId ? qsTr("Not cached") : ""
            restricted: !!root.imageInfo?.isNsfw
            imageTimestamp: root.imageInfo?.timestamp ?? 0
            tags: root.tags
            onCloseRequested: {
                root.setDetails(false)
                if (root.wide)
                    detailsButton.forceActiveFocus()
            }
        }
    }

    component ViewerButton: Components.AppButton {
        property bool showText: false
        property string accessibleLabel: text
        property real visualScale: down ? 0.96 : 1

        themeRef: root.themeRef
        quiet: true
        iconOnly: !showText
        implicitWidth: showText ? 47 : root.controlSize
        implicitHeight: root.controlSize
        horizontalPadding: 0
        font.family: root.themeRef.fontMono
        font.pixelSize: 12
        Accessible.name: accessibleLabel
        Basic.ToolTip.visible: hovered || visualFocus
        Basic.ToolTip.text: accessibleLabel

        contentItem.scale: visualScale
        background.scale: visualScale
        Behavior on visualScale {
            enabled: root.themeRef.motionEnabled
            NumberAnimation {
                duration: 110
                easing.type: Easing.BezierSpline
                easing.bezierCurve: root.themeRef.easeOut
            }
        }
    }

}
