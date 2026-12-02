pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "../components" as Components
import "../styles" as Styles

FocusScope {
    id: root

    required property Styles.Theme themeRef
    property string imageId: ""
    property int imageIndex: -1
    property var imageInfo: null
    property bool gifPlaying: settingsManager.autoplayGif
    property bool desktopDetailsOpen: true
    property bool compactDetailsOpen: false
    property real zoom: 1
    property string pendingNextFrom: ""

    readonly property bool wide: width >= 900
    readonly property bool detailsOpen: wide ? desktopDetailsOpen : compactDetailsOpen
    readonly property int inset: width >= 720 ? 24 : width >= 420 ? 16 : 8
    readonly property string imageUrl: imageInfo?.url ?? ""
    readonly property string sourceName: imageInfo?.sourceApi || qsTr("Unknown source")
    readonly property var tags: imageInfo?.tags?.length ? imageInfo.tags : imageInfo?.tag ? [imageInfo.tag] : []
    readonly property bool animated: media.ready ? media.animated : !!imageInfo?.isGif
    readonly property Image currentImage: animated ? animatedImage : stillImage
    readonly property bool imageReady: media.ready && currentImage.status === Image.Ready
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
    signal navigateImage(int newIndex)
    signal loadMoreRequested(bool nsfw)

    focus: true

    function refreshImage() {
        imageIndex = visible && imageId ? imageModel.indexOf(imageId) : -1
        imageInfo = !visible || !imageId ? null : imageIndex >= 0
                  ? imageModel.getImage(imageIndex) : imageManager.getImageInfo(imageId)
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
        else
            compactDetailsOpen = open
    }

    function navigatePrevious() {
        if (imageModel.count > 1)
            navigateImage(imageIndex > 0 ? imageIndex - 1 : imageModel.count - 1)
    }

    function navigateNext() {
        if (!imageId)
            return
        const next = imageIndex + 1
        if (next >= imageModel.count) {
            pendingNextFrom = imageId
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
        if (apiManager.isLoading || !pendingNextFrom)
            return
        const from = pendingNextFrom
        pendingNextFrom = ""
        const next = imageModel.indexOf(from) + 1
        if (visible && imageId === from && next < imageModel.count)
            navigateImage(next)
    }

    function togglePlayback(action) {
        gifPlaying = !gifPlaying
        track(action, "ImageView", { playing: gifPlaying })
    }

    function resetZoom() {
        viewport.cancelFlick()
        zoom = 1
        viewport.contentX = 0
        viewport.contentY = 0
    }

    function zoomAt(value, x, y) {
        const next = Math.max(1, Math.min(4, value))
        if (!imageReady || next === zoom)
            return
        viewport.cancelFlick()
        const fromCenterX = viewport.contentX + x - viewport.contentWidth / 2
        const fromCenterY = viewport.contentY + y - viewport.contentHeight / 2
        const ratio = next / zoom
        zoom = next
        const newWidth = Math.max(viewport.width, currentImage.paintedWidth * next)
        const newHeight = Math.max(viewport.height, currentImage.paintedHeight * next)
        viewport.contentX = Math.max(0, Math.min(newWidth - viewport.width, newWidth / 2 + fromCenterX * ratio - x))
        viewport.contentY = Math.max(0, Math.min(newHeight - viewport.height, newHeight / 2 + fromCenterY * ratio - y))
    }

    function zoomCentered(value) {
        zoomAt(value, viewport.width / 2, viewport.height / 2)
    }

    onImageIdChanged: {
        pendingNextFrom = ""
        gifPlaying = settingsManager.autoplayGif
        refreshImage()
        resetZoom()
        if (slideshow.running)
            slideshow.restart()
    }
    onVisibleChanged: {
        refreshImage()
        if (visible)
            forceActiveFocus()
        else {
            compactDetailsOpen = false
            pendingNextFrom = ""
        }
    }
    Component.onCompleted: refreshImage()

    Keys.onLeftPressed: {
        if (!root.wide && root.detailsOpen)
            return
        root.track("Keyboard navigation: previous image", "ImageNavigation", { key: "Left" })
        root.navigatePrevious()
    }
    Keys.onRightPressed: {
        if (!root.wide && root.detailsOpen)
            return
        root.track("Keyboard navigation: next image", "ImageNavigation", { key: "Right" })
        root.navigateNext()
    }
    Keys.onEscapePressed: {
        if (!root.wide && root.detailsOpen) {
            root.setDetails(false)
            detailsButton.forceActiveFocus()
        } else {
            root.track("Keyboard navigation: close viewer", "ViewerClose", { key: "Escape" })
            root.closeRequested()
        }
    }
    Keys.onSpacePressed: {
        if (root.animated && root.imageReady && (root.wide || !root.detailsOpen))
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
        running: root.visible && settingsManager.slideshowEnabled && root.imageIndex >= 0 && !saveDialog.visible
        repeat: true
        onTriggered: root.navigateNext()
    }

    Connections {
        target: imageModel
        function onCountChanged() { root.refreshImage() }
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
        target: settingsManager
        function onAutoplayGifChanged() { root.gifPlaying = settingsManager.autoplayGif }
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
        property bool targetAnimated

        onAccepted: {
            imageManager.saveImageToFolder(targetId, selectedFolder, targetAnimated)
        }
    }

    Rectangle {
        anchors.fill: parent
        color: root.themeRef.background
    }

    ColumnLayout {
        id: layout
        anchors.fill: parent
        anchors.margins: root.inset
        spacing: root.width >= 720 ? 16 : 8

        RowLayout {
            Layout.fillWidth: true
            spacing: root.width >= 520 ? 8 : 2

            ViewerButton {
                iconName: "back"
                text: qsTr("Back")
                onClicked: {
                    root.track("Viewer closed", "ViewerClose")
                    root.closeRequested()
                }
            }

            Label {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.leftMargin: root.width >= 520 ? 4 : 0
                text: root.sourceName
                color: root.themeRef.textPrimary
                font.family: root.themeRef.fontFamily
                font.pixelSize: root.width >= 520 ? 22 : 16
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                textFormat: Text.PlainText
                Accessible.role: Accessible.Heading
            }

            ViewerButton {
                iconName: "heart"
                text: root.imageInfo?.isFavorite ? qsTr("Remove from favorites") : qsTr("Add to favorites")
                selected: !!root.imageInfo?.isFavorite
                selectedColor: root.themeRef.ruby
                selectedBackground: root.themeRef.rubyMuted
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
                onClicked: {
                    root.track("Save image dialog opened", "ImageSave")
                    saveDialog.targetId = root.imageId
                    saveDialog.targetAnimated = root.animated
                    saveDialog.open()
                }
            }

            ViewerButton {
                iconName: "external-link"
                text: qsTr("Open in browser")
                enabled: !!root.imageUrl
                onClicked: {
                    root.track("Image opened in browser", "ImageOpenExternal")
                    Qt.openUrlExternally(root.imageUrl)
                }
            }

            ViewerButton {
                id: detailsButton
                iconName: "info"
                text: qsTr("Image Information")
                selected: root.detailsOpen
                onClicked: {
                    root.setDetails(!root.detailsOpen)
                    if (!root.wide && root.detailsOpen)
                        closeDetails.forceActiveFocus()
                }
            }
        }

        Item {
            id: workspace
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                id: viewingArea
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: root.wide && root.detailsOpen ? details.left : parent.right
                anchors.rightMargin: root.wide && root.detailsOpen ? 16 : 0
                enabled: root.wide || !root.detailsOpen
                spacing: root.width >= 720 ? 12 : 8

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: root.themeRef.radiusLg
                    color: root.themeRef.mediaCanvas
                    border.color: root.themeRef.border

                    Flickable {
                        id: viewport
                        anchors.fill: parent
                        anchors.margins: root.inset
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        interactive: root.zoom > 1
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
                                visible: !root.animated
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
                                visible: root.animated
                                playing: root.visible && root.animated && root.gifPlaying
                                source: media.ready && media.animated ? media.source : ""
                                asynchronous: true
                                cache: false
                                fillMode: Image.PreserveAspectFit
                            }
                        }
                    }

                    Item {
                        anchors.fill: viewport

                        TapHandler {
                            enabled: root.imageReady
                            exclusiveSignals: TapHandler.SingleTap | TapHandler.DoubleTap
                            onSingleTapped: {
                                if (root.animated)
                                    root.togglePlayback("GIF play/pause toggled")
                            }
                            onDoubleTapped: (point) => root.zoomAt(root.zoom > 1 ? 1 : 2,
                                                                     point.position.x, point.position.y)
                        }

                        WheelHandler {
                            target: null
                            enabled: root.imageReady
                            onWheel: (event) => {
                                const delta = event.angleDelta.y || event.pixelDelta.y
                                if (delta)
                                    root.zoomAt(root.zoom * Math.pow(1.2, delta / 120), event.x, event.y)
                            }
                        }

                        PinchHandler {
                            id: pinch
                            target: null
                            enabled: root.imageReady
                            property real initialZoom: 1
                            onActiveChanged: {
                                if (active)
                                    initialZoom = root.zoom
                            }
                            onActiveScaleChanged: {
                                if (active)
                                    root.zoomAt(initialZoom * activeScale, centroid.position.x, centroid.position.y)
                            }
                        }
                    }

                    Components.LoadingIndicator {
                        anchors.centerIn: parent
                        size: 32
                        showGlow: false
                        running: media.loading || root.currentImage.status === Image.Loading
                        visible: running
                        themeRef: root.themeRef
                    }

                    Column {
                        anchors.centerIn: parent
                        width: Math.max(0, parent.width - 2 * root.inset)
                        spacing: 10
                        visible: media.failed || root.currentImage.status === Image.Error || !root.imageId

                        Components.Icon {
                            anchors.horizontalCenter: parent.horizontalCenter
                            source: "resources/icons/" + (root.imageId ? "warning" : "image") + ".svg"
                            size: 24
                            color: root.imageId ? root.themeRef.error : root.themeRef.textMuted
                        }

                        Label {
                            width: parent.width
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                            text: root.imageId ? qsTr("Failed to load image") : qsTr("No image selected")
                            color: root.themeRef.textSecondary
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: transport.implicitHeight + 8
                    color: root.themeRef.surface
                    radius: root.themeRef.radiusMd
                    border.color: root.themeRef.border

                    GridLayout {
                        id: transport
                        readonly property bool stacked: width < 365
                        readonly property bool threeGroups: width >= 600
                        x: 6
                        y: 4
                        width: parent.width - 12
                        columns: stacked ? 1 : threeGroups ? 3 : 2
                        columnSpacing: 4
                        rowSpacing: 2

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumWidth: playbackControls.implicitWidth
                            Layout.preferredWidth: playbackControls.implicitWidth
                            Layout.horizontalStretchFactor: 1
                            visible: transport.threeGroups

                            Label {
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                verticalAlignment: Text.AlignVCenter
                                visible: root.imageReady
                                text: root.format + "  ·  " + root.dimensions
                                color: root.themeRef.textSecondary
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }
                        }

                        RowLayout {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.column: transport.threeGroups ? 1 : 0
                            Layout.fillWidth: !transport.stacked && !transport.threeGroups
                            spacing: 2

                            Item { Layout.fillWidth: true; visible: !transport.stacked && !transport.threeGroups }

                            ViewerButton {
                                iconName: "chevron-left"
                                text: qsTr("Previous image")
                                enabled: imageModel.count > 1
                                onClicked: root.navigatePrevious()
                            }

                            Label {
                                Layout.minimumWidth: 60
                                Layout.preferredWidth: Math.max(60, implicitWidth + 8)
                                horizontalAlignment: Text.AlignHCenter
                                text: root.imageIndex >= 0 ? qsTr("%1 / %2").arg(root.imageIndex + 1).arg(imageModel.count) : "—"
                                color: root.themeRef.textPrimary
                                font.family: root.themeRef.fontMono
                                font.pixelSize: 12
                            }

                            ViewerButton {
                                iconName: "chevron-right"
                                text: qsTr("Next image")
                                enabled: !!root.imageId && (root.imageIndex < imageModel.count - 1 || !apiManager.isLoading)
                                onClicked: root.navigateNext()
                            }

                            Item { Layout.fillWidth: true; visible: !transport.stacked && !transport.threeGroups }
                        }

                        RowLayout {
                            id: playbackControls
                            Layout.row: transport.stacked ? 1 : 0
                            Layout.column: transport.stacked ? 0 : transport.threeGroups ? 2 : 1
                            Layout.alignment: transport.stacked ? Qt.AlignHCenter : Qt.AlignRight
                            Layout.fillWidth: transport.threeGroups
                            Layout.horizontalStretchFactor: transport.threeGroups ? 1 : -1
                            spacing: 2

                            Item { Layout.fillWidth: true; visible: transport.threeGroups }

                            ViewerButton {
                                iconName: root.gifPlaying ? "pause" : "play"
                                text: root.gifPlaying ? qsTr("Pause GIF") : qsTr("Play GIF")
                                visible: root.animated
                                enabled: root.imageReady
                                onClicked: root.togglePlayback("GIF play/pause toggled")
                            }

                            ViewerButton {
                                iconName: "slideshow"
                                text: settingsManager.slideshowEnabled
                                      ? qsTr("Stop slideshow (%1 s)").arg(settingsManager.slideshowInterval)
                                      : qsTr("Start slideshow")
                                selected: settingsManager.slideshowEnabled
                                enabled: root.imageIndex >= 0
                                onClicked: {
                                    const enabled = !settingsManager.slideshowEnabled
                                    root.track("Slideshow toggled in viewer", "SettingsChange", { enabled: enabled })
                                    settingsManager.slideshowEnabled = enabled
                                }
                            }

                            Rectangle {
                                Layout.preferredWidth: 1
                                Layout.preferredHeight: 18
                                Layout.leftMargin: 4
                                Layout.rightMargin: 4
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
                                Accessible.name: qsTr("Reset zoom")
                                ToolTip.text: Accessible.name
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

            Rectangle {
                anchors.fill: parent
                visible: !root.wide && root.detailsOpen
                color: Qt.rgba(root.themeRef.overlay.r, root.themeRef.overlay.g, root.themeRef.overlay.b, 0.38)
                TapHandler { onTapped: { root.setDetails(false); detailsButton.forceActiveFocus() } }
            }

            Rectangle {
                id: details
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                width: Math.min(parent.width, root.wide ? root.themeRef.viewerInfoPanelWidth : 340)
                visible: root.detailsOpen
                color: root.themeRef.surface
                radius: root.themeRef.radiusLg
                border.color: root.themeRef.border

                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.AllButtons
                }

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 16
                        Layout.rightMargin: 8
                        Layout.topMargin: 8
                        Layout.bottomMargin: 8
                        spacing: 4

                        Label {
                            Layout.fillWidth: true
                            text: qsTr("Image Information")
                            wrapMode: Text.Wrap
                            color: root.themeRef.textPrimary
                            font.family: root.themeRef.fontFamily
                            font.pixelSize: 16
                            font.weight: Font.DemiBold
                            Accessible.role: Accessible.Heading
                        }

                        ViewerButton {
                            id: closeDetails
                            iconName: "close"
                            text: qsTr("Close information")
                            onClicked: {
                                root.setDetails(false)
                                detailsButton.forceActiveFocus()
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 1
                        color: root.themeRef.divider
                    }

                    Flickable {
                        id: detailsScroll
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        contentWidth: width
                        contentHeight: metadata.height + 32
                        flickableDirection: Flickable.VerticalFlick
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        ColumnLayout {
                            id: metadata
                            x: 16
                            y: 16
                            width: detailsScroll.width - 32
                            spacing: 12

                            MetadataRow {
                                label: qsTr("Format")
                                value: root.format
                                visible: !!root.imageUrl
                            }

                            MetadataRow {
                                label: qsTr("Dimensions")
                                value: root.dimensions
                                visible: !!value
                            }

                            MetadataRow {
                                label: qsTr("Status")
                                value: media.ready || root.imageInfo?.isCached ? qsTr("Cached") : qsTr("Not cached")
                                visible: !!root.imageUrl
                            }

                            MetadataRow {
                                label: qsTr("Age rating")
                                value: "18+"
                                visible: !!root.imageInfo?.isNsfw
                            }

                            MetadataRow {
                                label: qsTr("Loaded")
                                value: root.imageInfo?.timestamp > 0
                                     ? Qt.formatDateTime(new Date(root.imageInfo.timestamp * 1000), Locale.ShortFormat) : ""
                                visible: !!value
                            }

                            MetadataRow {
                                label: qsTr("Image ID")
                                value: root.imageId
                                visible: !!value
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.topMargin: 4
                                Layout.preferredHeight: 1
                                visible: !!root.imageUrl
                                color: root.themeRef.divider
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                visible: root.tags.length > 0
                                spacing: 8

                                Label {
                                    text: qsTr("Tags")
                                    color: root.themeRef.textPrimary
                                    font.weight: Font.DemiBold
                                }

                                Flow {
                                    id: tagFlow
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: implicitHeight
                                    spacing: 5

                                    Repeater {
                                        model: root.tags
                                        delegate: Rectangle {
                                            id: tagChip
                                            required property string modelData
                                            width: Math.min(tagLabel.implicitWidth + 16, tagFlow.width)
                                            height: 26
                                            radius: root.themeRef.radiusSm
                                            color: root.themeRef.backgroundSecondary
                                            border.color: root.themeRef.border

                                            Label {
                                                id: tagLabel
                                                anchors.fill: parent
                                                anchors.leftMargin: 8
                                                anchors.rightMargin: 8
                                                verticalAlignment: Text.AlignVCenter
                                                elide: Text.ElideRight
                                                text: tagChip.modelData
                                                textFormat: Text.PlainText
                                                color: root.themeRef.textSecondary
                                                font.pixelSize: 12
                                            }
                                        }
                                    }
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                visible: !!root.imageUrl
                                spacing: 4

                                RowLayout {
                                    Layout.fillWidth: true

                                    Label {
                                        Layout.fillWidth: true
                                        text: qsTr("URL")
                                        color: root.themeRef.textPrimary
                                        font.weight: Font.DemiBold
                                    }

                                    ViewerButton {
                                        id: copyButton
                                        iconName: copyFeedback.running ? "check" : "copy"
                                        text: copyFeedback.running ? qsTr("URL copied") : qsTr("Copy URL")
                                        onClicked: {
                                            urlText.selectAll()
                                            urlText.copy()
                                            urlText.deselect()
                                            copyFeedback.restart()
                                        }

                                        Timer { id: copyFeedback; interval: 1500 }
                                        Connections {
                                            target: root
                                            function onImageIdChanged() { copyFeedback.stop() }
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    implicitHeight: urlText.implicitHeight + 20
                                    radius: root.themeRef.radiusMd
                                    color: root.themeRef.backgroundSecondary
                                    border.color: root.themeRef.border

                                    TextEdit {
                                        id: urlText
                                        x: 10
                                        y: 10
                                        width: parent.width - 20
                                        text: root.imageUrl
                                        textFormat: TextEdit.PlainText
                                        readOnly: true
                                        selectByMouse: true
                                        wrapMode: TextEdit.WrapAnywhere
                                        color: root.themeRef.textSecondary
                                        selectionColor: root.themeRef.accent
                                        selectedTextColor: root.themeRef.textOnAccent
                                        font.pixelSize: 12
                                        Accessible.name: qsTr("URL")
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    component ViewerButton: Button {
        id: control
        property string iconName: ""
        property bool showText: false
        property bool selected: false
        property color selectedColor: root.themeRef.accent
        property color selectedBackground: root.themeRef.accentMuted

        implicitWidth: showText ? 52 : root.width < 420 ? 36 : 40
        implicitHeight: root.width < 420 ? 36 : 40
        padding: 0
        hoverEnabled: true
        Accessible.name: text
        ToolTip.visible: hovered || visualFocus
        ToolTip.delay: root.themeRef.tooltipDelay
        ToolTip.text: text

        contentItem: Item {
            Label {
                anchors.centerIn: parent
                visible: control.showText
                text: control.text
                color: root.themeRef.textPrimary
                opacity: control.enabled ? 1 : 0.55
                font.family: root.themeRef.fontMono
                font.pixelSize: 12
            }

            Components.Icon {
                anchors.centerIn: parent
                size: 18
                source: control.iconName ? "resources/icons/" + control.iconName + ".svg" : ""
                opacity: control.enabled ? 1 : 0.4
                color: control.selected ? control.selectedColor : root.themeRef.textPrimary
            }
        }

        background: Rectangle {
            radius: root.themeRef.radiusSm
            color: control.down ? root.themeRef.surfaceActive
                                : control.selected ? control.selectedBackground
                                : control.hovered ? root.themeRef.surfaceHover : "transparent"
            border.color: control.visualFocus ? root.themeRef.borderFocus : "transparent"
            border.width: control.visualFocus ? 2 : 0
        }
    }

    component MetadataRow: RowLayout {
        id: row
        required property string label
        required property string value
        Layout.fillWidth: true
        spacing: 8

        Label {
            Layout.preferredWidth: 96
            Layout.alignment: Qt.AlignTop
            text: row.label
            color: root.themeRef.textMuted
            font.pixelSize: 13
            wrapMode: Text.Wrap
        }

        Label {
            Layout.fillWidth: true
            text: row.value
            textFormat: Text.PlainText
            color: root.themeRef.textPrimary
            font.pixelSize: 13
            wrapMode: Text.Wrap
        }
    }
}
