pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic as Basic
import QtQuick.Layouts
import "../components"
import "../styles"

Item {
    id: root

    required property Theme themeRef
    required property bool favorites
    signal imageClicked(string imageId, var navigationIds)
    readonly property var collection: favorites ? favoriteManager : historyManager
    readonly property string cacheRequestKey: favorites ? "favorites" : "history"
    property var searchResults: []
    signal exploreClicked()

    readonly property int gutter: themeRef.pagePadding(width)
    readonly property var imageIds: Array.from(collection.imageIds)
    readonly property var displayIds: searchField.text.trim() ? searchResults : imageIds
    readonly property var sourceNames: apiModel.sourceNames

    function updateSearch() {
        const query = searchField.text.trim().toLocaleLowerCase()
        if (!query) {
            searchResults = []
            return
        }
        const nsfwAllowed = settingsManager.nsfwEnabled
        searchResults = imageIds.filter(id => {
            const entry = collection.getEntry(id)
            return !!entry.url && (nsfwAllowed || !entry.isNsfw)
                && [sourceNames[entry.sourceApi], entry.sourceApi, entry.tag, ...(entry.tags ?? [])]
                    .join(" ").toLocaleLowerCase().includes(query)
        })
    }

    onImageIdsChanged: if (searchField.text.trim()) updateSearch()
    onSourceNamesChanged: if (searchField.text.trim()) updateSearch()

    Timer {
        id: searchDebounce
        interval: 120
        onTriggered: root.updateSearch()
    }

    Connections {
        target: settingsManager
        function onNsfwEnabledChanged() { root.updateSearch() }
    }

    function openImage(imageId) {
        const nsfwAllowed = settingsManager.nsfwEnabled
        const ids = displayIds.filter(id => {
            const entry = collection.getEntry(id)
            return entry.url && (nsfwAllowed || !entry.isNsfw)
        })
        imageClicked(imageId, ids)
    }
    property var savedImages: new Set()
    property bool savedRequestRunning: false
    property bool savedRequestPending: false

    function queueSavedStatus() {
        if (visible) {
            if (savedRequestRunning)
                savedRequestPending = true
            else
                savedDebounce.restart()
        }
    }

    onVisibleChanged: queueSavedStatus()
    onDisplayIdsChanged: queueSavedStatus()

    Connections {
        target: root.collection
        function onEntryChanged() { if (searchField.text.trim()) searchDebounce.restart() }
    }

    Timer {
        id: savedDebounce
        interval: 100
        onTriggered: {
            if (root.visible) {
                root.savedRequestRunning = true
                cacheManager.requestSavedImages(historyGrid.visibleIds, root.cacheRequestKey)
            }
        }
    }

    Connections {
        target: cacheManager
        function onDiskCacheSizeChanged() { root.queueSavedStatus() }
        function onSavedImagesReady(requestId, ids) {
            if (requestId !== root.cacheRequestKey)
                return
            root.savedRequestRunning = false
            root.savedImages = new Set(ids)
            if (root.savedRequestPending) {
                root.savedRequestPending = false
                root.queueSavedStatus()
            }
        }
    }

    ColumnLayout {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: root.gutter
        width: Math.max(0, Math.min(1440, parent.width - 2 * root.gutter))
        spacing: root.width < 550 ? 12 : 20

        GridLayout {
            Layout.fillWidth: true
            columns: root.favorites ? 1 : 2
            columnSpacing: 10
            rowSpacing: 7

            SectionHeading {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                themeRef: root.themeRef
                compact: root.height < 410
                title: root.favorites ? qsTr("Favorites") : qsTr("History")
                description: root.height < 410 ? "" : root.favorites
                             ? qsTr("Images you marked as favorites") : qsTr("Your recently viewed images")
            }

            AppButton {
                themeRef: root.themeRef
                text: qsTr("Clear history")
                iconName: "delete"
                iconOnly: root.width < 520
                destructive: true
                visible: !root.favorites
                enabled: root.imageIds.length > 0
                onClicked: clearDialog.open()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: root.imageIds.length > 0
            spacing: 8

            TextField {
                id: searchField
                Layout.fillWidth: true
                Layout.maximumWidth: 420
                placeholderText: qsTr("Search by source or tag")
                Accessible.name: placeholderText
                selectByMouse: true
                implicitHeight: 38
                color: root.themeRef.textPrimary
                background: Rectangle {
                    radius: root.themeRef.radiusMd
                    color: root.themeRef.surface
                    border.color: searchField.activeFocus ? root.themeRef.accent : root.themeRef.border
                }
                onTextChanged: searchDebounce.restart()
                Keys.onEscapePressed: clear()
            }

            AppButton {
                themeRef: root.themeRef
                text: qsTr("Clear search")
                iconName: "close"
                iconOnly: true
                quiet: true
                implicitHeight: 38
                visible: searchField.text.length > 0
                onClicked: searchField.clear()
            }

            Label {
                text: Number(root.displayIds.length).toLocaleString(Qt.locale(), "f", 0)
                Accessible.name: qsTr("Images: %1").arg(text)
                color: root.themeRef.textMuted
                font.family: root.themeRef.fontMono
                font.pixelSize: 12
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ViewportGrid {
                id: historyGrid

                freezeGeometry: root.themeRef.windowGeometryChanging
                visible: count > 0
                cacheBuffer: 0
                reuseItems: true
                boundsBehavior: Flickable.StopAtBounds
                model: root.displayIds
                readonly property int firstVisibleRow: Math.max(0, Math.floor((contentY - originY) / cellHeight))
                readonly property int lastVisibleRow: firstVisibleRow + Math.ceil(height / cellHeight) + 1
                readonly property var visibleIds: root.displayIds.slice(firstVisibleRow * columns, lastVisibleRow * columns)
                onVisibleIdsChanged: root.queueSavedStatus()

                readonly property int columns: Math.max(1, Math.min(7, Math.floor(width / (width < 430 ? 136 : 192))))
                readonly property real gap: width < 550 ? 8 : 12
                cellWidth: width / columns
                cellHeight: Math.min(225, Math.round(cellWidth * 0.63)) + 73
                ScrollBar.vertical: ScrollBar {}

                delegate: Item {
                    id: cell

                    required property string modelData
                    property bool pooled: false
                    width: historyGrid.cellWidth
                    height: historyGrid.cellHeight
                    GridView.onPooled: pooled = true
                    GridView.onReused: pooled = false

                    Basic.Button {
                        id: card

                        readonly property string modelData: cell.modelData
                        readonly property bool pooled: cell.pooled
                        property var entry: ({})
                        readonly property bool permitted: !entry.isNsfw || settingsManager.nsfwEnabled
                        readonly property bool available: !!entry.url && permitted
                        readonly property bool inViewport: cell.y + height > historyGrid.contentY
                                          && cell.y < historyGrid.contentY + historyGrid.height
                        readonly property bool favorite: {
                            const count = favoriteManager.count
                            return count > 0 && favoriteManager.isFavorite(modelData)
                        }
                        readonly property bool saved: root.savedImages.has(modelData)
                        readonly property string subject: !permitted ? qsTr("Hidden by content settings")
                            : entry.url ? entry.tag || root.sourceNames[entry.sourceApi] || entry.sourceApi || qsTr("Unknown") : qsTr("Image unavailable")
                        readonly property string stamp: entry.timestamp > 0
                            ? new Date(entry.timestamp).toLocaleString(Qt.locale(), Locale.ShortFormat) : ""

                        onModelDataChanged: entry = root.collection.getEntry(modelData)
                        Component.onCompleted: entry = root.collection.getEntry(modelData)
                        Connections {
                            target: root.collection
                            enabled: !card.pooled
                            function onEntryChanged(id) {
                                if (id === card.modelData)
                                    card.entry = root.collection.getEntry(id)
                            }
                        }

                        width: Math.max(0, cell.width - historyGrid.gap)
                        height: Math.max(0, cell.height - historyGrid.gap)
                        horizontalPadding: 0
                        verticalPadding: 0
                        hoverEnabled: true
                        focusPolicy: Qt.StrongFocus
                        text: [subject, stamp, entry.isGif ? "GIF" : "",
                               saved ? qsTr("Saved locally") : ""].filter(Boolean).join(", ")
                        onClicked: {
                            if (available)
                                root.openImage(modelData)
                        }

                        background: null

                        MediaSource {
                            id: media
                            imageId: card.modelData
                            imageUrl: card.entry.url || ""
                            active: root.visible && card.available && !card.pooled && card.inViewport
                        }

                        contentItem: Rectangle {
                            id: cardPanel
                            radius: root.themeRef.radiusLg
                            color: card.down ? root.themeRef.surfaceActive
                                  : card.hovered ? root.themeRef.surfaceHover : root.themeRef.surface
                            border.width: card.visualFocus ? 2 : 1
                            border.color: card.visualFocus || card.hovered ? root.themeRef.accent : root.themeRef.border

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 7
                                spacing: 6

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    color: root.themeRef.mediaCanvas
                                    clip: true

                                    Icon {
                                        anchors.centerIn: parent
                                        visible: thumb.status !== Image.Ready && animation.status !== Image.Ready
                                        source: card.permitted ? "resources/icons/image.svg" : "resources/icons/eye-off.svg"
                                        color: root.themeRef.textMuted
                                        size: 22
                                    }

                                    Image {
                                        id: thumb
                                        anchors.fill: parent
                                        source: media.thumbnailSource
                                        visible: animation.status !== Image.Ready
                                        asynchronous: true
                                        cache: false
                                        fillMode: Image.PreserveAspectCrop
                                    }

                                    AnimatedImage {
                                        id: animation
                                        anchors.fill: parent
                                        source: media.ready && media.animated && settingsManager.autoplayGif
                                                && root.themeRef.motionEnabled ? media.source : ""
                                        playing: media.ready && media.animated && settingsManager.autoplayGif
                                              && root.themeRef.motionEnabled && !historyGrid.moving
                                        paused: root.themeRef.windowGeometryChanging
                                        visible: status === Image.Ready
                                        cache: false
                                        asynchronous: true
                                        fillMode: Image.PreserveAspectCrop
                                    }

                                    MediaCorners {
                                        anchors.fill: parent
                                        surround: cardPanel.color
                                        cornerRadius: root.themeRef.radiusMd
                                    }

                                    Row {
                                        anchors.top: parent.top
                                        anchors.right: parent.right
                                        anchors.margins: 6
                                        spacing: 4
                                        Indicator { visible: card.entry.isGif === true; text: "GIF" }
                                        Indicator {
                                            visible: card.saved
                                            symbol: "save"
                                            Accessible.name: qsTr("Saved locally")
                                        }
                                        Indicator {
                                            visible: !root.favorites && card.favorite
                                            symbol: "heart"
                                            Accessible.name: qsTr("Favorites")
                                        }
                                    }
                                }

                                Label {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: card.subject
                                    color: root.themeRef.textPrimary
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 4

                                    Label {
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        text: card.stamp
                                        color: root.themeRef.textSecondary
                                        font.pixelSize: 12
                                        elide: Text.ElideRight
                                    }

                                    AppButton {
                                        themeRef: root.themeRef
                                        text: root.favorites ? qsTr("Remove from favorites") : qsTr("Remove from history")
                                        iconName: root.favorites ? "heart" : "delete"
                                        iconOnly: true
                                        quiet: true
                                        selected: root.favorites
                                        implicitHeight: 30
                                        onClicked: {
                                            if (root.favorites)
                                                favoriteManager.toggleFavorite(card.modelData)
                                            else
                                                historyManager.removeEntry(card.modelData)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(parent.width, 340)
                visible: historyGrid.count === 0
                spacing: 10

                Icon {
                    Layout.alignment: Qt.AlignHCenter
                    size: 32
                    source: root.favorites ? "resources/icons/heart.svg" : "resources/icons/clock.svg"
                    color: root.themeRef.accent
                }
                Label {
                    Layout.fillWidth: true
                    text: searchField.text.trim() ? qsTr("No matching images")
                          : root.favorites ? qsTr("No favorites yet") : qsTr("No history yet")
                    color: root.themeRef.textPrimary
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                }
                Label {
                    Layout.fillWidth: true
                    visible: !searchField.text.trim()
                    text: root.favorites ? qsTr("Mark an image with a heart to find it here.")
                                         : qsTr("Images you view will appear here")
                    color: root.themeRef.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                }
                AppButton {
                    Layout.alignment: Qt.AlignHCenter
                    themeRef: root.themeRef
                    text: searchField.text.trim() ? qsTr("Clear search") : qsTr("Explore gallery")
                    iconName: "layout-grid"
                    primary: true
                    onClicked: {
                        if (searchField.text.trim())
                            searchField.clear()
                        else
                            root.exploreClicked()
                    }
                }
            }
        }
    }

    ConfirmDialog {
        id: clearDialog
        themeRef: root.themeRef
        title: qsTr("Clear history?")
        message: qsTr("Remove all images from your viewing history?")
        cancelText: qsTr("Cancel")
        confirmText: qsTr("Clear")
        onAccepted: {
            userActionTracker?.recordUserAction("History cleared", { count: historyManager.count, type: "HistoryClear" })
            historyManager.clearHistory()
        }
    }

    component Indicator: Rectangle {
        id: badge
        property string text: ""
        property string symbol: ""
        width: badge.text ? label.implicitWidth + 12 : 23
        height: 23
        radius: 5
        color: "#d9151e1b"
        Accessible.role: Accessible.StaticText
        Label {
            id: label
            anchors.centerIn: parent
            text: badge.text
            visible: text.length > 0
            color: "white"
            font.pixelSize: 10
            font.weight: Font.DemiBold
        }
        Icon {
            anchors.centerIn: parent
            visible: badge.symbol.length > 0
            source: badge.symbol ? "resources/icons/" + badge.symbol + ".svg" : ""
            color: "white"
            size: 13
        }
    }
}
