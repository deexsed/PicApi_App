pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import "pages"
import "components"
import "styles"

ApplicationWindow {
    id: root

    enum Route { Home, Gallery, Settings, Viewer, History }

    width: theme.windowWidth
    height: theme.windowHeight
    minimumWidth: theme.windowMinWidth
    minimumHeight: theme.windowMinHeight
    visible: true
    title: Qt.application.displayName
    color: theme.background
    font.family: theme.fontPrimary

    palette.window: theme.surface
    palette.windowText: theme.textPrimary
    palette.base: theme.background
    palette.alternateBase: theme.backgroundSecondary
    palette.text: theme.textPrimary
    palette.placeholderText: theme.textMuted
    palette.button: theme.surface
    palette.buttonText: theme.textPrimary
    palette.highlight: theme.accent
    palette.highlightedText: theme.textOnAccent
    palette.link: theme.textLink
    palette.mid: theme.border

    readonly property bool customFrame: Qt.platform.os === "windows"
    flags: customFrame ? Qt.Window | Qt.FramelessWindowHint | Qt.WindowMinimizeButtonHint | Qt.WindowMaximizeButtonHint
                       : Qt.Window
    readonly property bool maximized: visibility === Window.Maximized
    readonly property bool compactNavigation: width < theme.navBottomBreakpoint || height < 490
    readonly property int windowControlsWidth: theme.windowControlWidth * 3
    property int enabledSourceCount: 0

    property int currentPage: Main.Home
    property int previousPage: Main.Gallery
    property string selectedImageId: ""

    Theme { id: theme }

    WindowHelper {
        id: windowHelper
        window: root
        titleBarHeight: titleBar.height
        resizeMargin: theme.resizeHandleSize
        controlButtonsWidth: root.windowControlsWidth
        Component.onCompleted: {
            if (root.customFrame)
                enableAeroSnap()
        }
    }
    onClosing: windowHelper.disableAeroSnap()

    function track(action: string, fields: var) {
        userActionTracker?.recordUserAction(action, fields)
    }

    function navigateTo(page: int) {
        if (page === currentPage)
            return
        const names = ["Home", "Gallery", "Settings", "Viewer", "History"]
        track("Navigate to " + names[page], { page: names[page], type: "PageNavigation" })
        currentPage = page
    }

    function openSources() {
        settingsPage.openSection("sources")
        navigateTo(Main.Settings)
    }

    function updateSourceCount() {
        enabledSourceCount = settingsManager.getEnabledProviderIds().length
    }

    function openViewer(imageId: string, index: int) {
        if (!imageId)
            return
        if (index >= 0)
            imageModel.restoreForViewer(index)
        historyManager.addToHistory(imageId)
        const image = imageManager.getImageMetadata(imageId)
        track("Image view opened", {
            imageId: imageId, imageIndex: index,
            imageUrl: image.url ?? "", sourceApi: image.sourceApi ?? "", type: "ImageView"
        })
        previousPage = currentPage
        selectedImageId = imageId
        currentPage = Main.Viewer
    }

    function changeViewerImage(index: int) {
        const image = imageModel.getImageMetadata(index)
        if (!image.id)
            return
        const previousIndex = imageModel.indexOf(selectedImageId)
        imageModel.restoreForViewer(index)
        selectedImageId = image.id
        historyManager.addToHistory(image.id)
        track("Image navigation in viewer", {
            imageId: image.id, imageIndex: index, previousIndex: previousIndex,
            direction: index > previousIndex ? "next" : "prev",
            imageUrl: image.url, sourceApi: image.sourceApi, type: "ImageNavigation"
        })
    }

    function refreshImages() {
        track("Images refreshed", { nsfwEnabled: settingsManager.nsfwEnabled, type: "ImageRefresh" })
        apiManager.refreshGallery(5, settingsManager.nsfwEnabled, imageModel.filterApi,
                                  imageModel.filterTags, imageModel.matchAllTags)
    }

    function loadMoreImages(nsfw: bool) {
        if (apiManager.isLoading)
            return
        track("More images loaded", { nsfwEnabled: nsfw, currentCount: imageModel.count, type: "ImageLoadMore" })
        apiManager.fetchFromEnabledApis(3, nsfw, imageModel.filterApi, imageModel.filterTags, imageModel.matchAllTags)
    }

    header: Rectangle {
        id: titleBar
        visible: root.customFrame || apiManager.isLoading || progressManager.isActive
        implicitHeight: root.customFrame ? 42 : visible ? 32 : 0
        color: theme.navigationSurface

        MouseArea {
            anchors.fill: parent
            anchors.rightMargin: root.windowControlsWidth
            enabled: root.customFrame
            acceptedButtons: Qt.LeftButton
            onPressed: root.startSystemMove()
            onDoubleClicked: windowHelper.toggleMaximize()
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            spacing: 8

            Image {
                visible: root.customFrame
                Layout.preferredWidth: 21
                Layout.preferredHeight: 21
                source: "qrc:/qt/qml/picapiApp/resources/picapi-icon.png"
                sourceSize: Qt.size(42, 42)
                fillMode: Image.PreserveAspectFit
            }

            Label {
                visible: root.customFrame
                text: root.title
                color: theme.textPrimary
                font.pixelSize: 13
                font.weight: Font.DemiBold
            }

            Label {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.rightMargin: 5
                horizontalAlignment: root.customFrame ? Text.AlignRight : Text.AlignLeft
                text: progressManager.isActive ? progressManager.currentOperation
                      + (progressManager.statusText ? " · " + progressManager.statusText : "")
                      : apiManager.isLoading ? qsTr("Loading images…") : ""
                textFormat: Text.PlainText
                color: theme.textSecondary
                font.pixelSize: 12
                elide: Text.ElideRight
            }

            RowLayout {
                visible: root.customFrame
                spacing: 0

                AppButton {
                    themeRef: theme
                    Layout.preferredWidth: theme.windowControlWidth
                    Layout.fillHeight: true
                    text: qsTr("Minimize")
                    iconName: "minus"
                    iconOnly: true
                    quiet: true
                    onClicked: root.showMinimized()
                }
                AppButton {
                    themeRef: theme
                    Layout.preferredWidth: theme.windowControlWidth
                    Layout.fillHeight: true
                    text: root.maximized ? qsTr("Restore window") : qsTr("Maximize")
                    iconName: root.maximized ? "window-restore" : "square"
                    iconOnly: true
                    quiet: true
                    onClicked: windowHelper.toggleMaximize()
                }
                AppButton {
                    themeRef: theme
                    Layout.preferredWidth: theme.windowControlWidth
                    Layout.fillHeight: true
                    text: qsTr("Close window")
                    iconName: "close"
                    iconOnly: true
                    destructive: true
                    quiet: true
                    onClicked: root.close()
                }
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: theme.border
        }

        ProgressBar {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 2
            visible: progressManager.isActive || apiManager.isLoading
            from: 0
            to: 100
            value: progressManager.isActive ? progressManager.progress : 0
            indeterminate: apiManager.isLoading && !progressManager.isActive && theme.motionEnabled
            Accessible.name: qsTr("Loading images…")
        }
    }

    GridLayout {
        anchors.fill: parent
        rowSpacing: 0
        columnSpacing: 0

        NavigationBar {
            Layout.row: root.compactNavigation ? 1 : 0
            Layout.column: 0
            Layout.fillWidth: root.compactNavigation
            Layout.fillHeight: !root.compactNavigation
            themeRef: theme
            currentIndex: root.currentPage === Main.Viewer ? root.previousPage : root.currentPage
            compact: root.compactNavigation
            canExpand: root.width >= theme.navExpandedBreakpoint
            collapsed: settingsManager.sidebarCollapsed
            onNavigate: index => root.navigateTo(index)
            onCollapseRequested: collapsed => settingsManager.sidebarCollapsed = collapsed
        }

        Item {
            id: mainContent
            Layout.row: 0
            Layout.column: root.compactNavigation ? 0 : 1
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 0
            Layout.minimumHeight: 0
            clip: true

            StackLayout {
                anchors.fill: parent
                currentIndex: root.currentPage

                WelcomePage {
                    themeRef: theme
                    imageCount: imageModel.catalogueCount
                    favoriteCount: favoriteManager.count
                    tagCount: tagModel.count
                    loadingImages: apiManager.isLoading
                    enabledSourceCount: root.enabledSourceCount
                    animateArtwork: settingsManager.animateHomeArtwork
                    sourcesModel: apiModel
                    onExploreClicked: root.navigateTo(Main.Gallery)
                    onRefreshRequested: root.refreshImages()
                    onSourcesClicked: root.openSources()
                    onSourceClicked: id => {
                        root.openSources()
                        settingsPage.selectSource(id)
                    }
                    onFavoritesClicked: {
                        galleryPage.showFavorites()
                        root.navigateTo(Main.Gallery)
                    }
                }

                GalleryPage {
                    id: galleryPage
                    themeRef: theme
                    onImageClicked: (imageId, index) => root.openViewer(imageId, index)
                    onLoadMoreRequested: nsfw => root.loadMoreImages(nsfw)
                    onClearRequested: {
                        apiManager.cancelImageRequests()
                        imageManager.clearAllImages()
                    }
                    onSettingsRequested: root.openSources()
                }

                SettingsPage {
                    id: settingsPage
                    themeRef: theme
                }

                ViewerPage {
                    themeRef: theme
                    imageId: root.selectedImageId
                    onCloseRequested: root.navigateTo(root.previousPage)
                    onNavigateImage: index => root.changeViewerImage(index)
                    onLoadMoreRequested: nsfw => root.loadMoreImages(nsfw)
                }

                HistoryPage {
                    themeRef: theme
                    onImageClicked: (imageId, index) => root.openViewer(imageId, index)
                    onExploreClicked: root.navigateTo(Main.Gallery)
                }
            }

            Column {
                z: theme.zNotification
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: 12
                width: Math.min(390, parent.width - 24)
                spacing: 6

                Repeater {
                    model: notifications
                    NotificationToast {
                        required property int index
                        required property string uid
                        required property int kind
                        required property string heading
                        required property string detail
                        required property int timeout
                        width: parent.width
                        visible: index < 3
                        themeRef: theme
                        notificationType: kind
                        title: heading
                        message: detail
                        duration: timeout
                        onDismissRequested: notificationManager.dismissNotification(uid)
                        onVisibleChanged: {
                            if (visible)
                                notificationManager.markAsRead(uid)
                        }
                    }
                }
            }
        }
    }

    ListModel { id: notifications }

    function appendNotification(entry: var, row: int) {
        if (entry.id)
            notifications.insert(row, {
                uid: entry.id, kind: entry.type, heading: entry.title, detail: entry.message, timeout: entry.duration
            })
    }

    Connections {
        target: notificationManager
        function onNotificationAdded(id) {
            root.appendNotification(notificationManager.getNotification(id), 0)
        }
        function onNotificationDismissed(id) {
            for (let i = 0; i < notifications.count; ++i) {
                if (notifications.get(i).uid === id) {
                    notifications.remove(i)
                    break
                }
            }
        }
        function onAllNotificationsDismissed() { notifications.clear() }
    }

    Connections {
        target: settingsManager
        function onProviderSettingsChanged() { root.updateSourceCount() }
        function onCustomApisChanged() { root.updateSourceCount() }
    }

    Timer {
        readonly property int hour: 60 * 60 * 1000
        interval: settingsManager.autoScanTagsInterval * hour
        running: settingsManager.autoScanTags
        repeat: true
        onTriggered: root.scanAllApiTags()
    }

    function scanAllApiTags() {
        const interval = settingsManager.autoScanTagsInterval * 60 * 60 * 1000
        const now = Date.now()
        for (const provider of settingsManager.getAllProviders()) {
            if (provider.enabled && provider.supportsTagsFetch
                    && now - settingsManager.lastTagsScanTime(provider.id) >= interval) {
                apiManager.fetchTags(provider.id)
            }
        }
    }

    Component.onCompleted: {
        updateSourceCount()
        for (const item of notificationManager.getNotifications())
            appendNotification(item, notifications.count)
        if (settingsManager.autoScanTags)
            Qt.callLater(scanAllApiTags)
        if (imageModel.count === 0)
            Qt.callLater(function() {
                if (imageModel.count === 0 && !apiManager.isLoading)
                    apiManager.fetchFromEnabledApis(5, settingsManager.nsfwEnabled)
            })
    }
}
