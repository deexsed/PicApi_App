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
        Component.onCompleted: enableAeroSnap()
    }
    
    // Current page state
    property int currentPage: 0 // 0: Home, 1: Gallery, 2: Settings, 3: Viewer
    property string selectedImageId: ""
    property int selectedImageIndex: -1
    property bool isMaximized: false
    
    // Navigation functions
    function navigateToHome() {
        currentPage = 0
    }
    
    function navigateToGallery() {
        currentPage = 1
    }
    
    function navigateToSettings() {
        currentPage = 2
    }
    
    function openViewer(imageId, index) {
        selectedImageId = imageId
        selectedImageIndex = index
        currentPage = 3
    }
    
    function closeViewer() {
        currentPage = 1
    }
    
    function toggleMaximize() {
        if (root.isMaximized) {
            root.showNormal()
            root.isMaximized = false
        } else {
            root.showMaximized()
            root.isMaximized = true
        }
    }
    
    // Get enabled APIs list
    function getEnabledApis() {
        var enabled = []
        for (var i = 0; i < apiModel.count; i++) {
            var api = apiModel.getApi(i)
            if (api.enabled) {
                enabled.push(api.id)
            }
        }
        return enabled
    }
    
    function refreshImages() {
        var enabled = getEnabledApis()
        if (enabled.length > 0) {
            apiManager.fetchFromEnabledApis(enabled, 5)
        } else {
            apiManager.fetchFromAllApis(5)
        }
    }
    
    // Track window state
    onVisibilityChanged: function(visibility) {
        if (visibility === Window.Minimized) {
            isMaximized = false
        }
    }
    
    onWindowStateChanged: function(windowState) {
        isMaximized = (windowState === Qt.WindowMaximized)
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
        
        // Bottom border with gradient
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: theme.accent }
                GradientStop { position: 0.15; color: theme.border }
                GradientStop { position: 0.85; color: theme.border }
                GradientStop { position: 1.0; color: theme.border }
            }
            opacity: 0.5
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
                    GradientStop { position: 0.0; color: theme.accent }
                    GradientStop { position: 1.0; color: theme.gradientPrimaryEnd }
                }
                
                Text {
                    anchors.centerIn: parent
                    text: "P"
                    color: theme.textOnAccent
                    font.pixelSize: theme.fontSizeSm
                    font.bold: true
                    font.family: theme.fontDisplay
                }
            }
            
            // Title
            Text {
                text: "PICAPI"
                color: theme.textPrimary
                font.pixelSize: theme.fontSizeSm
                font.bold: true
                font.family: theme.fontDisplay
                font.letterSpacing: 2
            }
            
            // Version badge
            Rectangle {
                Layout.preferredWidth: versionText.width + theme.spacingSm * 2
                Layout.preferredHeight: theme.iconSm + 2
                radius: theme.radiusXs
                color: theme.surface
                border.width: 1
                border.color: theme.border
                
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
            
            // Loading status indicator
            Row {
                spacing: theme.spacingXs
                visible: apiManager.isLoading
                
                LoadingIndicator {
                    width: theme.iconSm
                    height: theme.iconSm
                    size: theme.iconSm
                    running: apiManager.isLoading
                    themeRef: theme
                    indicatorColor: theme.accent
                }
                
                Text {
                    text: qsTr("Loading...")
                    color: theme.accent
                    font.pixelSize: theme.fontSizeXs
                    font.family: theme.fontMono
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
            
            Item { Layout.preferredWidth: theme.spacingMd }
            
            // Window controls - standard Windows style
            Row {
                spacing: 0
                
                // Minimize
                Rectangle {
                    width: theme.windowControlWidth
                    height: theme.titleBarHeight
                    color: minHover.hovered ? Qt.rgba(1, 1, 1, 0.08) : "transparent"
                    
                    Behavior on color { ColorAnimation { duration: theme.animFast } }
                    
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
                    color: maxHover.hovered ? Qt.rgba(1, 1, 1, 0.08) : "transparent"
                    
                    Behavior on color { ColorAnimation { duration: theme.animFast } }
                    
                    HoverHandler { id: maxHover }
                    TapHandler { onTapped: root.toggleMaximize() }
                    
                    Item {
                        anchors.centerIn: parent
                        width: theme.resizeCornerSize
                        height: theme.resizeCornerSize
                        
                        // Single square for normal state
                        Rectangle {
                            anchors.fill: parent
                            color: "transparent"
                            border.width: 1
                            border.color: maxHover.hovered ? theme.textPrimary : theme.textSecondary
                            visible: !root.isMaximized
                        }
                        
                        // Two overlapping squares for maximized state
                        Rectangle {
                            x: 2
                            y: 0
                            width: theme.spacingSm
                            height: theme.spacingSm
                            color: "transparent"
                            border.width: 1
                            border.color: maxHover.hovered ? theme.textPrimary : theme.textSecondary
                            visible: root.isMaximized
                        }
                        Rectangle {
                            x: 0
                            y: 2
                            width: theme.spacingSm
                            height: theme.spacingSm
                            color: theme.glass
                            border.width: 1
                            border.color: maxHover.hovered ? theme.textPrimary : theme.textSecondary
                            visible: root.isMaximized
                        }
                    }
                }
                
                // Close
                Rectangle {
                    width: theme.windowControlWidth
                    height: theme.titleBarHeight
                    color: closeHover.hovered ? theme.closeButtonHover : "transparent"
                    
                    Behavior on color { ColorAnimation { duration: theme.animFast } }
                    
                    HoverHandler { id: closeHover }
                    TapHandler { onTapped: Qt.quit() }
                    
                    Item {
                        anchors.centerIn: parent
                        width: theme.resizeCornerSize
                        height: theme.resizeCornerSize
                        
                        // X shape using two rotated rectangles
                        Rectangle {
                            anchors.centerIn: parent
                            width: theme.iconSm
                            height: 1
                            rotation: 45
                            color: closeHover.hovered ? theme.closeButtonIcon : theme.textSecondary
                        }
                        Rectangle {
                            anchors.centerIn: parent
                            width: theme.iconSm
                            height: 1
                            rotation: -45
                            color: closeHover.hovered ? theme.closeButtonIcon : theme.textSecondary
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
            currentIndex: currentPage < 3 ? currentPage : 1
            themeRef: theme
            
            onNavigate: function(index) {
                if (index === 0) navigateToHome()
                else if (index === 1) navigateToGallery()
                else if (index === 2) navigateToSettings()
            }
        }
        
        // Content area with left margin for nav bar
        Item {
            id: mainContent
            anchors.left: parent.left
            anchors.leftMargin: navBar.width
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            clip: true
            
            Behavior on anchors.leftMargin {
                NumberAnimation { duration: theme.animNormal; easing.type: Easing.OutCubic }
            }
            
            StackLayout {
                anchors.fill: parent
                currentIndex: currentPage
                
                // Home page with hero and sections
                WelcomePage {
                    id: welcomePage
                    themeRef: theme
                    onExploreClicked: navigateToGallery()
                    onRefreshRequested: refreshImages()
                }
                
                // Gallery page
                GalleryPage {
                    id: galleryPage
                    themeRef: theme
                    onImageClicked: function(imageId, index) {
                        imageManager.addToHistory(imageId)
                        root.openViewer(imageId, index)
                    }
                    onRefreshRequested: refreshImages()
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
                            root.selectedImageId = img.id
                            root.selectedImageIndex = newIndex
                        }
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
            NumberAnimation { duration: theme.animNormal }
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
                    color: "transparent"
                    
                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radius
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: theme.accentGlow }
                            GradientStop { position: 1.0; color: "transparent" }
                        }
                    }
                    
                    SequentialAnimation on scale {
                        loops: Animation.Infinite
                        running: loadingOverlay.visible
                        NumberAnimation { to: 1.2; duration: theme.animVerySlow * 2; easing.type: Easing.InOutSine }
                        NumberAnimation { to: 1.0; duration: theme.animVerySlow * 2; easing.type: Easing.InOutSine }
                    }
                }
                
                Rectangle {
                    anchors.centerIn: parent
                    width: theme.spacing4xl + theme.spacingSm
                    height: theme.spacing4xl + theme.spacingSm
                    radius: theme.radiusLg
                    
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: theme.accent }
                        GradientStop { position: 1.0; color: theme.gradientPrimaryEnd }
                    }
                    
                    Text {
                        anchors.centerIn: parent
                        text: "P"
                        color: theme.textOnAccent
                        font.pixelSize: theme.fontSize4xl
                        font.bold: true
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
    
    // Initialize on startup
    Component.onCompleted: {
        refreshImages()
        apiManager.fetchTags("waifu.pics")
        apiManager.fetchTags("waifu.im")
        apiManager.fetchTags("nekos.best")
    }
}
