import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    width: expanded ? themeRef.navBarWidthExpanded : themeRef.navBarWidth
    color: themeRef.backgroundSecondary
    
    required property QtObject themeRef
    property int currentIndex: 0
    property bool expanded: false
    
    signal navigate(int index)
    
    Behavior on width {
        NumberAnimation { duration: themeRef.animNormal; easing.type: Easing.OutCubic }
    }
    
    // Subtle gradient overlay
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0.02) }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }
    
    // Border on the right
    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: themeRef.border
    }
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: themeRef.spacingMd
        spacing: themeRef.spacingSm
        
        // Logo / App title
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 48
            
            Row {
                anchors.centerIn: parent
                spacing: themeRef.spacingMd
                
                // Animated logo
                Rectangle {
                    id: logoRect
                    width: 36
                    height: 36
                    radius: themeRef.radiusMd
                    
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: themeRef.accent }
                        GradientStop { position: 1.0; color: themeRef.secondary }
                    }
                    
                    Text {
                        anchors.centerIn: parent
                        text: "P"
                        color: themeRef.textOnAccent
                        font.pixelSize: 18
                        font.bold: true
                        font.family: themeRef.fontFamily
                    }
                }
                
                Text {
                    visible: root.expanded
                    text: "PicAPI"
                    color: "#ffffff"
                    font.pixelSize: themeRef.fontSizeXl
                    font.bold: true
                    font.family: themeRef.fontFamily
                    anchors.verticalCenter: parent.verticalCenter
                    
                    opacity: root.expanded ? 1 : 0
                    Behavior on opacity {
                        NumberAnimation { duration: themeRef.animFast }
                    }
                }
            }
        }
        
        // Separator with gradient
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "transparent" }
                GradientStop { position: 0.5; color: themeRef.border }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }
        
        Item { Layout.preferredHeight: themeRef.spacingSm }
        
        // Navigation items
        NavItem {
            Layout.fillWidth: true
            label: qsTr("Home")
            iconType: "home"
            isActive: currentIndex === 0
            expanded: root.expanded
            themeRef: root.themeRef
            onClicked: navigate(0)
        }
        
        NavItem {
            Layout.fillWidth: true
            label: qsTr("Gallery")
            iconType: "gallery"
            isActive: currentIndex === 1
            expanded: root.expanded
            themeRef: root.themeRef
            onClicked: navigate(1)
        }
        
        NavItem {
            Layout.fillWidth: true
            label: qsTr("Settings")
            iconType: "settings"
            isActive: currentIndex === 2
            expanded: root.expanded
            themeRef: root.themeRef
            onClicked: navigate(2)
        }
        
        // Spacer
        Item { Layout.fillHeight: true }
        
        // Separator
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "transparent" }
                GradientStop { position: 0.5; color: themeRef.border }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }
        
        // Expand/collapse button
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            color: expandHover.hovered ? themeRef.backgroundHover : "transparent"
            radius: themeRef.radiusMd
            
            Behavior on color {
                ColorAnimation { duration: themeRef.animFast }
            }
            
            HoverHandler { id: expandHover }
            TapHandler { onTapped: root.expanded = !root.expanded }
            
            Row {
                anchors.centerIn: parent
                spacing: themeRef.spacingMd
                
                // Arrow icon
                Text {
                    text: root.expanded ? "◀" : "▶"
                    color: "#ffffff"
                    font.pixelSize: 10
                    anchors.verticalCenter: parent.verticalCenter
                }
                
                Text {
                    visible: root.expanded
                    text: qsTr("Collapse")
                    color: "#ffffff"
                    font.pixelSize: themeRef.fontSizeSm
                    font.family: themeRef.fontFamily
                    anchors.verticalCenter: parent.verticalCenter
                    
                    opacity: root.expanded ? 1 : 0
                    Behavior on opacity {
                        NumberAnimation { duration: themeRef.animFast }
                    }
                }
            }
        }
    }
    
    // Nav item component
    component NavItem: Rectangle {
        id: navItem
        height: 44
        color: isActive ? themeRef.accentMuted : (itemHover.hovered ? themeRef.backgroundHover : "transparent")
        radius: themeRef.radiusMd
        
        required property QtObject themeRef
        property string label: ""
        property string iconType: ""
        property bool isActive: false
        property bool expanded: false
        
        signal clicked()
        
        Behavior on color {
            ColorAnimation { duration: themeRef.animFast }
        }
        
        HoverHandler { id: itemHover }
        TapHandler { onTapped: navItem.clicked() }
        
        Row {
            anchors.left: parent.left
            anchors.leftMargin: navItem.expanded ? themeRef.spacingMd : (parent.width - 28) / 2
            anchors.verticalCenter: parent.verticalCenter
            spacing: themeRef.spacingMd
            
            Behavior on anchors.leftMargin {
                NumberAnimation { duration: themeRef.animNormal; easing.type: Easing.OutCubic }
            }
            
            // Icon with circular background
            Rectangle {
                width: 28
                height: 28
                radius: 14
                color: navItem.isActive ? themeRef.accent : themeRef.backgroundTertiary
                
                Behavior on color {
                    ColorAnimation { duration: themeRef.animFast }
                }
                
                // Icons drawn with shapes
                Item {
                    anchors.centerIn: parent
                    width: 14
                    height: 14
                    
                    // Home icon
                    Canvas {
                        id: homeIcon
                        anchors.fill: parent
                        visible: navItem.iconType === "home"
                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            var color = "#ffffff"
                            ctx.strokeStyle = color
                            ctx.fillStyle = color
                            ctx.lineWidth = 1.5
                            ctx.lineCap = "round"
                            ctx.lineJoin = "round"
                            
                            // House roof
                            ctx.beginPath()
                            ctx.moveTo(1, 7)
                            ctx.lineTo(7, 1)
                            ctx.lineTo(13, 7)
                            ctx.stroke()
                            
                            // House body
                            ctx.beginPath()
                            ctx.moveTo(3, 6)
                            ctx.lineTo(3, 13)
                            ctx.lineTo(11, 13)
                            ctx.lineTo(11, 6)
                            ctx.stroke()
                        }
                        Component.onCompleted: requestPaint()
                        Connections {
                            target: navItem
                            function onIsActiveChanged() { homeIcon.requestPaint() }
                        }
                    }
                    
                    // Gallery icon (grid)
                    Canvas {
                        id: galleryIcon
                        anchors.fill: parent
                        visible: navItem.iconType === "gallery"
                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            var color = "#ffffff"
                            ctx.strokeStyle = color
                            ctx.lineWidth = 1.5
                            ctx.lineCap = "round"
                            
                            // 4 squares grid
                            ctx.strokeRect(1, 1, 5, 5)
                            ctx.strokeRect(8, 1, 5, 5)
                            ctx.strokeRect(1, 8, 5, 5)
                            ctx.strokeRect(8, 8, 5, 5)
                        }
                        Component.onCompleted: requestPaint()
                        Connections {
                            target: navItem
                            function onIsActiveChanged() { galleryIcon.requestPaint() }
                        }
                    }
                    
                    // Settings icon (gear)
                    Canvas {
                        id: settingsIcon
                        anchors.fill: parent
                        visible: navItem.iconType === "settings"
                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            var color = "#ffffff"
                            ctx.strokeStyle = color
                            ctx.lineWidth = 1.5
                            
                            // Outer circle
                            ctx.beginPath()
                            ctx.arc(7, 7, 5, 0, 2 * Math.PI)
                            ctx.stroke()
                            
                            // Inner circle
                            ctx.beginPath()
                            ctx.arc(7, 7, 2, 0, 2 * Math.PI)
                            ctx.stroke()
                        }
                        Component.onCompleted: requestPaint()
                        Connections {
                            target: navItem
                            function onIsActiveChanged() { settingsIcon.requestPaint() }
                        }
                    }
                }
            }
            
            Text {
                visible: navItem.expanded
                text: navItem.label
                color: "#ffffff"
                font.pixelSize: themeRef.fontSizeMd
                font.bold: navItem.isActive
                font.family: themeRef.fontFamily
                anchors.verticalCenter: parent.verticalCenter
                
                opacity: navItem.expanded ? 1 : 0
                Behavior on opacity {
                    NumberAnimation { duration: themeRef.animFast }
                }
            }
        }
        
        // Active indicator line
        Rectangle {
            visible: navItem.isActive
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: 3
            height: 20
            radius: 2
            color: themeRef.accent
        }
    }
}
