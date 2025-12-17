import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import "pages"
import "components"
import "styles"

ApplicationWindow {
    id: root
    width: 1400
    height: 900
    minimumWidth: 1000
    minimumHeight: 700
    visible: true
    title: qsTr("PicAPI")
    color: theme.background
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowMinimizeButtonHint | Qt.WindowMaximizeButtonHint
    
    // Theme instance
    Theme { id: theme }
    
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
    
    // Custom title bar
    Rectangle {
        id: titleBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 32
        color: theme.backgroundSecondary
        z: 100
        
        // Drag area - use startSystemMove for smooth dragging
        MouseArea {
            anchors.fill: parent
            anchors.rightMargin: 140
            
            onPressed: function(mouse) {
                if (!root.isMaximized) {
                    root.startSystemMove()
                }
            }
            
            onDoubleClicked: root.toggleMaximize()
        }
        
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: theme.spacingSm
            anchors.rightMargin: 0
            spacing: theme.spacingSm
            
            // App icon with gradient background
            Rectangle {
                Layout.preferredWidth: 22
                Layout.preferredHeight: 22
                radius: 5
                gradient: Gradient {
                    GradientStop { position: 0.0; color: theme.accent }
                    GradientStop { position: 1.0; color: theme.secondary }
                }
                
                Text {
                    anchors.centerIn: parent
                    text: "P"
                    color: theme.textOnAccent
                    font.pixelSize: 11
                    font.bold: true
                    font.family: theme.fontFamily
                }
            }
            
            // Title
            Text {
                text: "PicAPI"
                color: "#ffffff"
                font.pixelSize: theme.fontSizeSm
                font.bold: true
                font.family: theme.fontFamily
            }
            
            Item { Layout.fillWidth: true }
            
            // Window controls
            Row {
                spacing: 0
                
                // Minimize
                Rectangle {
                    width: 46
                    height: 32
                    color: minHover.hovered ? Qt.rgba(1, 1, 1, 0.1) : "transparent"
                    
                    HoverHandler { id: minHover }
                    TapHandler { onTapped: root.showMinimized() }
                    
                    Rectangle {
                        anchors.centerIn: parent
                        width: 10
                        height: 1
                        color: "#ffffff"
                    }
                }
                
                // Maximize/Restore
                Rectangle {
                    width: 46
                    height: 32
                    color: maxHover.hovered ? Qt.rgba(1, 1, 1, 0.1) : "transparent"
                    
                    HoverHandler { id: maxHover }
                    TapHandler { onTapped: root.toggleMaximize() }
                    
                    Item {
                        anchors.centerIn: parent
                        width: 10
                        height: 10
                        
                        Rectangle {
                            anchors.fill: parent
                            color: "transparent"
                            border.width: 1
                            border.color: "#ffffff"
                            visible: !root.isMaximized
                        }
                        
                        Item {
                            anchors.fill: parent
                            visible: root.isMaximized
                            
                            Rectangle {
                                x: 2; y: 0
                                width: 8; height: 8
                                color: "transparent"
                                border.width: 1
                                border.color: "#ffffff"
                            }
                            
                            Rectangle {
                                x: 0; y: 2
                                width: 8; height: 8
                                color: theme.backgroundSecondary
                                border.width: 1
                                border.color: "#ffffff"
                            }
                        }
                    }
                }
                
                // Close
                Rectangle {
                    width: 46
                    height: 32
                    color: closeHover.hovered ? "#e81123" : "transparent"
                    
                    HoverHandler { id: closeHover }
                    TapHandler { onTapped: Qt.quit() }
                    
                    Item {
                        anchors.centerIn: parent
                        width: 10
                        height: 10
                        
                        Rectangle {
                            anchors.centerIn: parent
                            width: 14; height: 1
                            rotation: 45
                            color: "#ffffff"
                        }
                        Rectangle {
                            anchors.centerIn: parent
                            width: 14; height: 1
                            rotation: -45
                            color: "#ffffff"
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
            z: 50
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
        z: 200
        
        Behavior on opacity {
            NumberAnimation { duration: theme.animNormal }
        }
        
        Column {
            anchors.centerIn: parent
            spacing: theme.spacingLg
            
            LoadingIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                size: 64
                running: loadingOverlay.visible
                themeRef: theme
            }
            
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Loading images...")
                color: "#ffffff"
                font.pixelSize: theme.fontSizeLg
                font.family: theme.fontFamily
            }
        }
    }
    
    // Resize handles - use startSystemResize for smooth resizing
    MouseArea {
        width: 5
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
        height: 5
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
        width: 10
        height: 10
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
