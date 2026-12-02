import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import QtQuick.Effects
import "pages"
import "components"
import "styles"

ApplicationWindow {
    id: root
    width: theme.windowWidth
    height: theme.windowHeight
    minimumWidth: theme.windowMinWidth
    minimumHeight: theme.windowMinHeight
    visible: true
    title: Qt.application.displayName
    color: theme.background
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
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowMinimizeButtonHint | Qt.WindowMaximizeButtonHint
    
    // Theme instance
    Theme { id: theme }
    
    // Windows Aero Snap support
    WindowHelper {
        id: windowHelper
        window: root
        titleBarHeight: theme.titleBarHeight
        resizeMargin: theme.resizeHandleSize
        controlButtonsWidth: theme.windowControlWidth * 3  // 3 buttons: minimize, maximize, close
        Component.onCompleted: enableAeroSnap()
    }
    
    // Обработка закрытия окна
    onClosing: function(close) {
        // Отключить native event filter перед закрытием
        if (windowHelper) {
            windowHelper.disableAeroSnap()
        }
        close.accepted = true
    }
    
    // Current page state
    property int currentPage: 0 // 0: Home, 1: Gallery, 2: Settings, 3: Viewer, 4: History
    property int previousPage: 1 // Track previous page for back navigation
    property string selectedImageId: ""
    property int selectedImageIndex: -1
    property bool isMaximized: false
    readonly property bool compactNavigation: contentArea.width < theme.navBottomBreakpoint

    function navigateTo(index) {
        switch (index) {
        case 0: navigateToHome(); break
        case 1: navigateToGallery(); break
        case 2: navigateToSettings(); break
        case 4: navigateToHistory(); break
        }
    }
    
    // Navigation functions
    function navigateToHome() {
        if (userActionTracker) {
            userActionTracker.recordUserAction("Navigate to Home", {"page": "Home", "type": "PageNavigation"})
        }
        currentPage = 0
    }
    
    function navigateToGallery() {
        if (userActionTracker) {
            userActionTracker.recordUserAction("Navigate to Gallery", {"page": "Gallery", "type": "PageNavigation"})
        }
        currentPage = 1
    }
    
    function navigateToSettings() {
        if (userActionTracker) {
            userActionTracker.recordUserAction("Navigate to Settings", {"page": "Settings", "type": "PageNavigation"})
        }
        currentPage = 2
    }
    
    function navigateToHistory() {
        if (userActionTracker) {
            userActionTracker.recordUserAction("Navigate to History", {"page": "History", "type": "PageNavigation"})
        }
        currentPage = 4
    }
    
    function openViewer(imageId, index) {
        selectedImageId = imageId
        selectedImageIndex = index
        previousPage = currentPage  // Remember where we came from
        currentPage = 3
        
        // Логировать просмотр изображения
        if (userActionTracker) {
            var img = imageModel.getImage(index)
            userActionTracker.recordUserAction("Image view opened", {
                "imageId": imageId,
                "imageIndex": index,
                "imageUrl": img ? img.url : "",
                "sourceApi": img ? img.sourceApi : "",
                "type": "ImageView"
            })
        }
    }
    
    function closeViewer() {
        currentPage = previousPage  // Return to previous page
    }
    
    function toggleMaximize() {
        windowHelper.toggleMaximize()
        root.isMaximized = windowHelper.isMaximized()
    }
    
    function refreshImages(nsfw) {
        var nsfwEnabled = nsfw || false
        var enabledProviders = settingsManager.getEnabledProviderIds()
        
        // Логировать обновление изображений
        if (userActionTracker) {
            userActionTracker.recordUserAction("Images refreshed", {
                "nsfwEnabled": nsfwEnabled,
                "providers": enabledProviders.join(","),
                "type": "ImageRefresh"
            })
        }
        
        apiManager.refreshGallery(5, nsfwEnabled, imageModel.filterApi,
                                  imageModel.filterTags, imageModel.matchAllTags)
    }
    
    function loadMoreImages(nsfw) {
        // Load more images without clearing existing ones
        if (!apiManager.isLoading) {
            var nsfwEnabled = nsfw || false
            var enabledProviders = settingsManager.getEnabledProviderIds()
            
            // Логировать загрузку дополнительных изображений
            if (userActionTracker) {
                userActionTracker.recordUserAction("More images loaded", {
                    "nsfwEnabled": nsfwEnabled,
                    "providers": enabledProviders.join(","),
                    "currentCount": imageModel.count,
                    "type": "ImageLoadMore"
                })
            }
            
            apiManager.fetchFromEnabledApis(3, nsfwEnabled, imageModel.filterApi,
                                            imageModel.filterTags, imageModel.matchAllTags)
        }
    }
    
    // Track window state
    onVisibilityChanged: function(visibility) {
        if (visibility === Window.Minimized) {
            isMaximized = false
        }
    }
    
    onWindowStateChanged: function(windowState) {
        // Use WindowHelper to get accurate state on Windows
        isMaximized = windowHelper.isMaximized()
    }
    
    // Custom title bar with modern design
    Rectangle {
        id: titleBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: theme.titleBarHeight
        color: theme.glass
        z: theme.zMax
        
        // Shadow effect
        layer.enabled: GraphicsInfo.api !== GraphicsInfo.Software
        layer.effect: MultiEffect {
            shadowEnabled: true
            shadowColor: theme.shadowColor
            shadowBlur: theme.shadowSm.blur
            shadowOpacity: theme.shadowSm.opacity * theme.shadowOpacity
            shadowVerticalOffset: theme.shadowSm.y
        }
        
        // Bottom border with gradient
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: theme.separatorWidth
            
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: theme.accent }
                GradientStop { position: 0.15; color: theme.border }
                GradientStop { position: 0.85; color: theme.border }
                GradientStop { position: 1.0; color: theme.border }
            }
            opacity: theme.overlayOpacity * 0.5
        }
        
        // Drag area - startSystemMove handles Aero Snap automatically
        MouseArea {
            anchors.fill: parent
            anchors.rightMargin: theme.windowControlWidth * 3
            
            onPressed: function(mouse) {
                // startSystemMove works with Aero Snap even when maximized
                // (it will restore the window first, then start dragging)
                    root.startSystemMove()
            }
            
            onDoubleClicked: root.toggleMaximize()
        }
        
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: theme.spacingMd
            anchors.rightMargin: 0
            spacing: theme.spacingSm
            
            Image {
                Layout.preferredWidth: theme.iconLg
                Layout.preferredHeight: theme.iconLg
                source: "qrc:/qt/qml/picapiApp/resources/picapi-icon.png"
                sourceSize: Qt.size(96, 96)
                fillMode: Image.PreserveAspectFit
            }
            
            // Title
            Text {
                text: root.title
                color: theme.textPrimary
                font.pixelSize: theme.fontSizeSm
                font.weight: theme.fontWeightBold
                font.family: theme.fontDisplay
                font.letterSpacing: theme.trackingWide * 8
            }
            
            // Version badge
            Rectangle {
                Layout.preferredWidth: versionText.width + theme.spacingSm * 2
                Layout.preferredHeight: theme.iconSm + theme.spacingXxs
                radius: theme.radiusXs
                color: theme.surface
                border.width: theme.borderWidthThin
                border.color: theme.surfaceBorder
                
                opacity: theme.opacityVisible
                
                Text {
                    id: versionText
                    anchors.centerIn: parent
                    text: "v1.0"
                    color: theme.textMuted
                    font.pixelSize: theme.fontSizeXxs
                    font.family: theme.fontMono
                }
            }
            
            Item { Layout.fillWidth: true }
            
            Item { Layout.preferredWidth: theme.spacingLg }
            
            // Window controls - standard Windows style
            Row {
                spacing: theme.spacingNone
                
                // Minimize
                Rectangle {
                    width: theme.windowControlWidth
                    height: theme.titleBarHeight
                    color: minHover.hovered ? theme.backgroundHover : theme.transparent
                    
                    Behavior on color {
                        ColorAnimation { duration: theme.animInstant }
                    }
                    
                    HoverHandler { id: minHover }
                    TapHandler { onTapped: root.showMinimized() }
                    
                    Icon {
                        anchors.centerIn: parent
                        size: theme.iconXs
                        source: "resources/icons/minus.svg"
                        color: minHover.hovered ? theme.textPrimary : theme.textSecondary
                    }
                }
                
                // Maximize/Restore
                Rectangle {
                    width: theme.windowControlWidth
                    height: theme.titleBarHeight
                    color: maxHover.hovered ? theme.backgroundHover : theme.transparent
                    
                    Behavior on color {
                        ColorAnimation { duration: theme.animInstant }
                    }
                    
                    HoverHandler { id: maxHover }
                    TapHandler { onTapped: root.toggleMaximize() }
                    
                    Icon {
                        anchors.centerIn: parent
                        size: theme.iconXs
                        source: root.isMaximized ? "resources/icons/window-restore.svg" : "resources/icons/square.svg"
                        color: maxHover.hovered ? theme.textPrimary : theme.textSecondary
                    }
                }
                
                // Close
                Rectangle {
                    width: theme.windowControlWidth
                    height: theme.titleBarHeight
                    color: closeHover.hovered ? theme.closeButtonHover : theme.transparent
                    
                    Behavior on color {
                        ColorAnimation { duration: theme.animInstant }
                    }
                    
                    HoverHandler { id: closeHover }
                    
                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.LeftButton
                        onClicked: root.close()
                    }
                    
                    Icon {
                        anchors.centerIn: parent
                        size: theme.iconSm
                        source: "resources/icons/close.svg"
                        color: closeHover.hovered ? theme.closeButtonIcon : theme.textSecondary

                        Behavior on color {
                            ColorAnimation { duration: theme.animInstant }
                        }
                    }
                }
            }
        }
    }
    
    GridLayout {
        id: contentArea
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: titleBar.bottom
        anchors.bottom: parent.bottom
        rowSpacing: 0
        columnSpacing: 0

        NavigationBar {
            Layout.row: root.compactNavigation ? 1 : 0
            Layout.column: 0
            Layout.fillWidth: root.compactNavigation
            Layout.fillHeight: !root.compactNavigation
            themeRef: theme
            currentIndex: root.currentPage === 3 ? root.previousPage : root.currentPage
            compact: root.compactNavigation
            canExpand: contentArea.width >= theme.navExpandedBreakpoint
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
            clip: true

            // Global progress indicator (visible on all pages)
            ProgressIndicator {
                id: globalProgressIndicator
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.margins: theme.spacingMd
                z: theme.zNotification
                themeRef: theme

                isActive: progressManager ? progressManager.isActive : false
                progress: progressManager ? progressManager.progress : 0
                operationName: progressManager ? progressManager.currentOperation : ""
                statusText: progressManager ? progressManager.statusText : ""

                visible: isActive

                Behavior on opacity {
                    NumberAnimation {
                        duration: theme.animFast
                        easing.type: Easing.OutCubic
                    }
                }
            }
            
            // Контейнер уведомлений
            Column {
                id: notificationContainer
                anchors.top: globalProgressIndicator.visible ? globalProgressIndicator.bottom : parent.top
                anchors.right: parent.right
                anchors.topMargin: theme.spacingMd
                anchors.rightMargin: theme.spacingMd
                anchors.leftMargin: theme.spacingMd
                spacing: theme.spacingSm
                z: theme.zNotification + 1
                width: Math.min(400, parent.width - theme.spacingMd * 2)
                
                Repeater {
                    model: notificationManager ? notificationManager.getNotifications() : []
                    
                    NotificationToast {
                        required property var modelData
                        themeRef: theme
                        notificationId: modelData.id
                        notificationType: modelData.type
                        title: modelData.title
                        message: modelData.message
                        duration: modelData.duration
                        
                        Component.onCompleted: {
                            // Автоматически отметить как прочитанное через небольшую задержку
                            if (notificationManager && !modelData.isRead) {
                                Qt.callLater(function() {
                                    notificationManager.markAsRead(modelData.id)
                                })
                            }
                        }
                    }
                }
            }
            
            StackLayout {
                anchors.fill: parent
                currentIndex: currentPage
                
                // Home page with hero and sections
                WelcomePage {
                    id: welcomePage
                    themeRef: theme
                    imageCount: imageModel.count
                    favoriteCount: favoriteManager.count
                    tagCount: tagModel.count
                    loadingImages: apiManager.isLoading
                    sourcesModel: apiModel
                    onExploreClicked: navigateToGallery()
                    onRefreshRequested: refreshImages(settingsManager.nsfwEnabled)
                    onSourcesClicked: {
                        settingsPage.openSection("sources")
                        navigateToSettings()
                    }
                }
                
                // Gallery page
                GalleryPage {
                    id: galleryPage
                    themeRef: theme
                    onImageClicked: function(imageId, index) {
                        // Логировать клик по изображению в галерее
                        if (userActionTracker) {
                            var img = imageModel.getImage(index)
                            userActionTracker.recordUserAction("Image clicked in gallery", {
                                "imageId": imageId,
                                "imageIndex": index,
                                "imageUrl": img ? img.url : "",
                                "sourceApi": img ? img.sourceApi : "",
                                "type": "ImageClick"
                            })
                            // Логировать добавление в историю
                            userActionTracker.recordUserAction("Image added to history", {
                                "imageId": imageId,
                                "imageIndex": index,
                                "type": "HistoryAdd"
                            })
                        }
                        imageModel.restoreForViewer(index)
                        historyManager.addToHistory(imageId)
                        root.openViewer(imageId, index)
                    }
                    onLoadMoreRequested: function(nsfw) { loadMoreImages(nsfw) }
                    onClearRequested: {
                        apiManager.cancelImageRequests()
                        imageManager.clearAllImages()
                    }
                }
                
                // Settings page
                SettingsPage {
                    id: settingsPage
                    themeRef: theme
                }
                
                // Image viewer
                ViewerPage {
                    id: viewerPage
                    themeRef: theme
                    imageId: root.selectedImageId
                    onCloseRequested: root.closeViewer()
                    onNavigateImage: function(newIndex) {
                        if (newIndex >= 0 && newIndex < imageModel.count) {
                            var img = imageModel.getImage(newIndex)
                            if (img && img.id) {
                                const previousIndex = root.selectedImageIndex
                                imageModel.restoreForViewer(newIndex)
                                root.selectedImageId = img.id
                                root.selectedImageIndex = newIndex
                                
                                // Логировать навигацию между изображениями
                                if (userActionTracker) {
                                    var direction = newIndex > previousIndex ? "next" : "prev"
                                    userActionTracker.recordUserAction("Image navigation in viewer", {
                                        "imageId": img.id,
                                        "imageIndex": newIndex,
                                        "previousIndex": previousIndex,
                                        "direction": direction,
                                        "imageUrl": img ? img.url : "",
                                        "sourceApi": img ? img.sourceApi : "",
                                        "type": "ImageNavigation"
                                    })
                                }
                            }
                        }
                    }
                    onLoadMoreRequested: function(nsfw) { 
                        loadMoreImages(nsfw)
                    }
                }
                
                // History page
                HistoryPage {
                    id: historyPage
                    themeRef: theme
                    onImageClicked: function(imageId, index) {
                        // Логировать добавление в историю (если еще не добавлено)
                        if (userActionTracker) {
                            userActionTracker.recordUserAction("Image added to history from history page", {
                                "imageId": imageId,
                                "imageIndex": index,
                                "type": "HistoryAdd"
                            })
                        }
                        historyManager.addToHistory(imageId)
                        root.openViewer(imageId, index)
                    }
                }
            }
        }
    }
    
    // Global loading overlay
    Rectangle {
        id: loadingOverlay
        anchors.fill: parent
        color: theme.overlay
        opacity: apiManager.isLoading && imageModel.count === 0 ? theme.overlayOpacity : 0
        visible: opacity > 0
        z: theme.zMax + theme.zMax
        
        Behavior on opacity {
            NumberAnimation { 
                duration: theme.animNormal
                easing.type: theme.easingSmooth
            }
        }
        
        Column {
            anchors.centerIn: parent
            spacing: theme.spacingXl
            
            // Animated logo
            Item {
                width: theme.iconXxl + theme.spacingXxl
                height: theme.iconXxl + theme.spacingXxl
                anchors.horizontalCenter: parent.horizontalCenter
                
                Rectangle {
                    anchors.centerIn: parent
                    width: theme.spacing5xl + theme.spacingXs
                    height: theme.spacing5xl + theme.spacingXs
                    radius: width / 2
                    color: theme.transparent
                    
                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radius
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: theme.accentGlow }
                            GradientStop { position: 1.0; color: theme.transparent }
                        }
                    }
                    
                    SequentialAnimation on scale {
                        loops: Animation.Infinite
                        running: loadingOverlay.visible
                        NumberAnimation { 
                            to: 1.2
                            duration: theme.animVerySlow * 2
                            easing.type: Easing.InOutSine
                        }
                        NumberAnimation { 
                            to: 1.0
                            duration: theme.animVerySlow * 2
                            easing.type: Easing.InOutSine
                        }
                    }
                }
                
                Rectangle {
                    anchors.centerIn: parent
                    width: theme.spacing4xl + theme.spacingSm
                    height: theme.spacing4xl + theme.spacingSm
                    radius: theme.radiusLg
                    
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: theme.gradientPrimaryStart }
                        GradientStop { position: 1.0; color: theme.gradientPrimaryEnd }
                    }
                    
                    Text {
                        anchors.centerIn: parent
                        text: "P"
                        color: theme.textOnAccent
                        font.pixelSize: theme.fontSize4xl
                        font.weight: theme.fontWeightBold
                        font.family: theme.fontDisplay
                    }
                }
            }
            
            LoadingIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                size: theme.iconXxl
                running: loadingOverlay.visible
                themeRef: theme
            }
            
            Column {
                spacing: theme.spacingXs
                anchors.horizontalCenter: parent.horizontalCenter
                
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Loading images...")
                    color: theme.textPrimary
                    font.pixelSize: theme.fontSizeLg
                    font.family: theme.fontSecondary
                }
                
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Please wait")
                    color: theme.textMuted
                    font.pixelSize: theme.fontSizeSm
                    font.family: theme.fontMono
                }
            }
        }
    }
    
    // Resize handles - use startSystemResize for smooth resizing
    MouseArea {
        width: theme.resizeHandleSize
        anchors.right: parent.right
        anchors.top: titleBar.bottom
        anchors.bottom: parent.bottom
        cursorShape: Qt.SizeHorCursor
        acceptedButtons: Qt.LeftButton
        
        onPressed: function(mouse) {
            if (!root.isMaximized) {
                root.startSystemResize(Qt.RightEdge)
            }
        }
    }
    
    MouseArea {
        height: theme.resizeHandleSize
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        cursorShape: Qt.SizeVerCursor
        acceptedButtons: Qt.LeftButton
        
        onPressed: function(mouse) {
            if (!root.isMaximized) {
                root.startSystemResize(Qt.BottomEdge)
            }
        }
    }
    
    MouseArea {
        width: theme.resizeCornerSize
        height: theme.resizeCornerSize
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        cursorShape: Qt.SizeFDiagCursor
        acceptedButtons: Qt.LeftButton
        
        onPressed: function(mouse) {
            if (!root.isMaximized) {
                root.startSystemResize(Qt.BottomEdge | Qt.RightEdge)
            }
        }
    }
    
    // Timer for auto-scanning tags
    Timer {
        id: autoScanTagsTimer
        readonly property int msPerSecond: 1000
        readonly property int secondsPerMinute: 60
        readonly property int minutesPerHour: 60
        readonly property int msPerHour: msPerSecond * secondsPerMinute * minutesPerHour
        
        interval: settingsManager.autoScanTagsInterval * msPerHour
        repeat: true
        running: settingsManager.autoScanTags
        onTriggered: {
            if (userActionTracker) {
                userActionTracker.recordUserAction("Auto scan tags triggered", {
                    "type": "ApiRequest"
                })
            }
            scanAllApiTags()
        }
    }
    
    // Function to scan tags for all supported APIs
    function scanAllApiTags() {
        var providers = settingsManager.getAllProviders()
        var msPerSecond = 1000
        var secondsPerMinute = 60
        var minutesPerHour = 60
        var msPerHour = msPerSecond * secondsPerMinute * minutesPerHour
        
        for (var i = 0; i < providers.length; i++) {
            var p = providers[i]
            if (p.enabled && p.supportsTagsFetch) {
                var lastScan = settingsManager.lastTagsScanTime(p.id)
                var intervalMs = settingsManager.autoScanTagsInterval * msPerHour
                // Only scan if enough time has passed
                if (Date.now() - lastScan > intervalMs) {
                    apiManager.fetchTags(p.id)
                }
            }
        }
    }
    
    // Initialize on startup
    Component.onCompleted: {
        // Автосканирование тегов при запуске если включено
        if (settingsManager.autoScanTags) {
            // Небольшая задержка перед сканированием
            Qt.callLater(function() {
                scanAllApiTags()
            })
        }
        
        // Загрузить изображения при старте
        if (imageModel.count === 0)
            apiManager.fetchFromEnabledApis(5, settingsManager.nsfwEnabled)
    }
}
