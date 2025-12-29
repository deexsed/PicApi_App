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
    title: qsTr("PicAPI")
    color: theme.background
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
        // Clear existing images and start fresh
        imageManager.clearAllImages()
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
        
        apiManager.fetchFromEnabledApis(enabledProviders, 5, nsfwEnabled)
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
            
            apiManager.fetchFromEnabledApis(enabledProviders, 3, nsfwEnabled)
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
        layer.enabled: true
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
            
            // App icon with gradient background
            Rectangle {
                Layout.preferredWidth: theme.iconLg
                Layout.preferredHeight: theme.iconLg
                radius: theme.radiusSm
                
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: theme.gradientPrimaryStart }
                    GradientStop { position: 1.0; color: theme.gradientPrimaryEnd }
                }
                
                // Glow effect
                layer.enabled: true
                layer.effect: MultiEffect {
                    shadowEnabled: true
                    shadowColor: theme.shadowAccent
                    shadowBlur: theme.shadowGlow.blur * 0.3
                    shadowOpacity: theme.shadowGlow.opacity * 0.5
                }
                
                Text {
                    anchors.centerIn: parent
                    text: "P"
                    color: theme.textOnAccent
                    font.pixelSize: theme.fontSizeSm
                    font.weight: theme.fontWeightBold
                    font.family: theme.fontDisplay
                }
            }
            
            // Title
            Text {
                text: "PICAPI"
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
                    
                    Item {
                        anchors.centerIn: parent
                        width: theme.resizeCornerSize
                        height: theme.resizeCornerSize
                        
                        // Single square for normal state
                        Rectangle {
                            anchors.fill: parent
                            color: theme.transparent
                            border.width: theme.borderWidthThin
                            border.color: maxHover.hovered ? theme.textPrimary : theme.textSecondary
                            visible: !root.isMaximized
                        }
                        
                        // Two overlapping squares for maximized state
                        Rectangle {
                            x: theme.spacingXxs
                            y: 0
                            width: theme.spacingSm
                            height: theme.spacingSm
                            color: theme.transparent
                            border.width: theme.borderWidthThin
                            border.color: maxHover.hovered ? theme.textPrimary : theme.textSecondary
                            visible: root.isMaximized
                        }
                        Rectangle {
                            x: 0
                            y: theme.spacingXxs
                            width: theme.spacingSm
                            height: theme.spacingSm
                            color: theme.glass
                            border.width: theme.borderWidthThin
                            border.color: maxHover.hovered ? theme.textPrimary : theme.textSecondary
                            visible: root.isMaximized
                        }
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
                    
                    Item {
                        anchors.centerIn: parent
                        width: theme.resizeCornerSize
                        height: theme.resizeCornerSize
                        
                        // X shape using two rotated rectangles
                        Rectangle {
                            anchors.centerIn: parent
                            width: theme.iconSm
                            height: theme.separatorWidth
                            rotation: 45
                            color: closeHover.hovered ? theme.closeButtonIcon : theme.textSecondary
                            
                            Behavior on color {
                                ColorAnimation { duration: theme.animInstant }
                            }
                        }
                        Rectangle {
                            anchors.centerIn: parent
                            width: theme.iconSm
                            height: theme.separatorWidth
                            rotation: -45
                            color: closeHover.hovered ? theme.closeButtonIcon : theme.textSecondary
                            
                            Behavior on color {
                                ColorAnimation { duration: theme.animInstant }
                            }
                        }
                    }
                }
            }
        }
    }
    
    // Main content below title bar
    Item {
        id: contentArea
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: titleBar.bottom
        anchors.bottom: parent.bottom
        clip: true
        
        // Navigation sidebar
        NavigationBar {
            id: navBar
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            z: theme.zModal
            currentIndex: (currentPage === 3) ? 1 : currentPage
            themeRef: theme
            
            onNavigate: function(index) {
                if (index === 0) navigateToHome()
                else if (index === 1) navigateToGallery()
                else if (index === 2) navigateToSettings()
                else if (index === 4) navigateToHistory()
            }
        }
        
        // Content area with left margin for nav bar
        Item {
            id: mainContent
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            clip: true
            
            // Промежуточное свойство для синхронизированной анимации
            property real contentLeftMargin: navBar.expanded ? theme.navBarWidthExpanded : theme.navBarWidth
            
            anchors.leftMargin: contentLeftMargin
            
            // Синхронизированная анимация - запускается одновременно с изменением expanded
            // Используем PropertyAnimation напрямую для точной синхронизации
            Connections {
                target: navBar
                function onExpandedChanged() {
                    // Запускаем анимацию одновременно с изменением expanded
                    // Используем те же параметры, что и в NavigationBar
                    marginAnim.to = navBar.expanded ? theme.navBarWidthExpanded : theme.navBarWidth
                    marginAnim.start()
                }
            }
            
            PropertyAnimation {
                id: marginAnim
                target: mainContent
                property: "contentLeftMargin"
                duration: theme.animNormal
                easing.type: theme.easingSmooth
            }
            
            // Инициализация при загрузке
            Component.onCompleted: {
                contentLeftMargin = navBar.expanded ? theme.navBarWidthExpanded : theme.navBarWidth
            }
            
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
                    onExploreClicked: navigateToGallery()
                    onRefreshRequested: refreshImages(false)
                }
                
                // Gallery page
                GalleryPage {
                    id: galleryPage
                    themeRef: theme
                    apiManagerRef: apiManager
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
                        historyManager.addToHistory(imageId)
                        root.openViewer(imageId, index)
                    }
                    onLoadMoreRequested: function(nsfw) { loadMoreImages(nsfw) }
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
                    imageIndex: root.selectedImageIndex
                    onCloseRequested: root.closeViewer()
                    onNavigateImage: function(newIndex) {
                        if (newIndex >= 0 && newIndex < imageModel.count) {
                            var img = imageModel.getImage(newIndex)
                            if (img && img.id) {
                                root.selectedImageId = img.id
                                root.selectedImageIndex = newIndex
                                
                                // Логировать навигацию между изображениями
                                if (userActionTracker) {
                                    var direction = newIndex > root.selectedImageIndex ? "next" : "prev"
                                    userActionTracker.recordUserAction("Image navigation in viewer", {
                                        "imageId": img.id,
                                        "imageIndex": newIndex,
                                        "previousIndex": root.selectedImageIndex,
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
                
                // Автоматический переход к следующему изображению после загрузки новых
                property int _previousImageCount: 0
                property int _pendingNextIndex: -1
                
                Connections {
                    target: viewerPage
                    function onLoadMoreRequested(nsfw) {
                        // Сохраняем текущее количество изображений перед загрузкой
                        root._previousImageCount = imageModel.count
                        root._pendingNextIndex = root.selectedImageIndex
                    }
                }
                
                Connections {
                    target: apiManager
                    function onIsLoadingChanged() {
                        // Когда загрузка завершается и мы были на последнем изображении
                        if (!apiManager.isLoading && root._pendingNextIndex >= 0) {
                            // Небольшая задержка для обновления модели
                            Qt.callLater(function() {
                                if (imageModel.count > root._previousImageCount && 
                                    root._pendingNextIndex === root._previousImageCount - 1) {
                                    // Были на последнем, теперь есть новые - переходим к следующему
                                    var nextIndex = root._pendingNextIndex + 1
                                    if (nextIndex < imageModel.count) {
                                        var img = imageModel.getImage(nextIndex)
                                        root.selectedImageId = img.id
                                        root.selectedImageIndex = nextIndex
                                    }
                                }
                                // Сброс флага
                                root._pendingNextIndex = -1
                            })
                        }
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
            if (apiManager.supportsTagsFetch(p.apiId)) {
                var lastScan = settingsManager.lastTagsScanTime(p.apiId)
                var intervalMs = settingsManager.autoScanTagsInterval * msPerHour
                // Only scan if enough time has passed
                if (Date.now() - lastScan > intervalMs) {
                    apiManager.fetchTags(p.apiId)
                }
            }
        }
    }
    
    // Connection to handle received tags
    Connections {
        target: apiManager
        function onTagsReceived(apiId, tags) {
            if (tags.length > 0) {
                settingsManager.setCustomTags(apiId, tags)
                settingsManager.setLastTagsScanTime(apiId, Date.now())
            }
        }
    }
    
    // Initialize on startup
    Component.onCompleted: {
        // Обновить настройки NSFW когда они меняются
        settingsManager.nsfwEnabledChanged.connect(function() {
            refreshImages(settingsManager.nsfwEnabled)
        })
        
        // Автосканирование тегов при запуске если включено
        if (settingsManager.autoScanTags) {
            // Небольшая задержка перед сканированием
            Qt.callLater(function() {
                scanAllApiTags()
            })
        }
        
        // Загрузить изображения при старте
        refreshImages(settingsManager.nsfwEnabled)
    }
}
