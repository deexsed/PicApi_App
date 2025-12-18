import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects

Rectangle {
    id: root
    width: expanded ? themeRef.navBarWidthExpanded : themeRef.navBarWidth
    color: "transparent"
    
    required property QtObject themeRef
    property int currentIndex: 0
    property bool expanded: false
    
    signal navigate(int index)
    
    Behavior on width {
        NumberAnimation { duration: themeRef.animNormal; easing.type: Easing.OutCubic }
    }
    
    // Background with glass effect
    Rectangle {
        anchors.fill: parent
        color: themeRef.glass
        
        // Subtle gradient overlay
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0.03) }
                GradientStop { position: 0.5; color: "transparent" }
                GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.1) }
            }
        }
    }
    
    // Accent glow at top
    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 120
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(1, 0.88, 0, 0.06) }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }
    
    // Border on the right
    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(1, 0.88, 0, 0.3) }
            GradientStop { position: 0.3; color: themeRef.border }
            GradientStop { position: 0.7; color: themeRef.border }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: themeRef.spacingMd
        spacing: themeRef.spacingXs
        
        // Logo / App title
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            
            Row {
                anchors.centerIn: parent
                spacing: themeRef.spacingMd
                
                // Animated logo with glow
                Item {
                    width: 40
                    height: 40
                    
                    // Glow effect
                    Rectangle {
                        anchors.centerIn: parent
                        width: 50
                        height: 50
                        radius: 25
                        color: "transparent"
                        
                        Rectangle {
                            anchors.fill: parent
                            radius: parent.radius
                            gradient: Gradient {
                                GradientStop { position: 0.0; color: Qt.rgba(1, 0.88, 0, 0.2) }
                                GradientStop { position: 1.0; color: "transparent" }
                            }
                        }
                        
                        SequentialAnimation on opacity {
                            loops: Animation.Infinite
                            NumberAnimation { to: 0.6; duration: themeRef.animVerySlow * 3; easing.type: Easing.InOutSine }
                            NumberAnimation { to: 1.0; duration: themeRef.animVerySlow * 3; easing.type: Easing.InOutSine }
                        }
                    }
                    
                    Rectangle {
                        id: logoRect
                        anchors.centerIn: parent
                        width: 40
                        height: 40
                        radius: themeRef.radiusMd
                        
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0.0; color: themeRef.accent }
                            GradientStop { position: 1.0; color: themeRef.gradientPrimaryEnd }
                        }
                        
                        Text {
                            anchors.centerIn: parent
                            text: "P"
                            color: themeRef.textOnAccent
                            font.pixelSize: 20
                            font.bold: true
                            font.family: themeRef.fontDisplay
                            font.letterSpacing: -1
                        }
                    }
                }
                
                // Title with tech font
                Column {
                    visible: root.expanded
                    spacing: 0
                    anchors.verticalCenter: parent.verticalCenter
                    
                    opacity: root.expanded ? 1 : 0
                    Behavior on opacity {
                        NumberAnimation { duration: themeRef.animFast }
                    }
                    
                    Text {
                        text: "PICAPI"
                        color: themeRef.textPrimary
                        font.pixelSize: themeRef.fontSizeXl
                        font.bold: true
                        font.family: themeRef.fontDisplay
                        font.letterSpacing: 3
                    }
                    
                    Text {
                        text: qsTr("GALLERY")
                        color: themeRef.accent
                        font.pixelSize: themeRef.fontSizeXs
                        font.family: themeRef.fontMono
                        font.letterSpacing: 4
                        opacity: 0.8
                    }
                }
            }
        }
        
        // Separator with gradient glow
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 2
            
            Rectangle {
                anchors.centerIn: parent
                width: parent.width - themeRef.spacingMd * 2
                height: 1
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: "transparent" }
                    GradientStop { position: 0.3; color: themeRef.accent }
                    GradientStop { position: 0.7; color: themeRef.accent }
                    GradientStop { position: 1.0; color: "transparent" }
                }
                opacity: 0.4
            }
        }
        
        Item { Layout.preferredHeight: themeRef.spacingMd }
        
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
        
        // Version info
        Column {
            Layout.fillWidth: true
            spacing: 2
            visible: root.expanded
            
            opacity: root.expanded ? 0.5 : 0
            Behavior on opacity {
                NumberAnimation { duration: themeRef.animFast }
            }
            
            Rectangle {
                width: parent.width - themeRef.spacingMd * 2
                anchors.horizontalCenter: parent.horizontalCenter
                height: 1
                color: themeRef.border
            }
            
            Item { width: 1; height: themeRef.spacingSm }
            
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "v1.0.0"
                color: themeRef.textMuted
                font.pixelSize: themeRef.fontSizeXs
                font.family: themeRef.fontMono
            }
        }
        
        Item { Layout.preferredHeight: themeRef.spacingSm }
        
        // Theme toggle button
        Rectangle {
            Layout.fillWidth: root.expanded
            Layout.preferredWidth: root.expanded ? -1 : themeRef.navItemHeight
            Layout.preferredHeight: themeRef.buttonHeightMd
            Layout.alignment: root.expanded ? Qt.AlignLeft : Qt.AlignHCenter
            Layout.leftMargin: root.expanded ? themeRef.spacingXs : 0
            Layout.rightMargin: root.expanded ? themeRef.spacingXs : 0
            color: themeToggleHover.hovered ? themeRef.surfaceHover : "transparent"
            radius: themeRef.radiusMd
            border.width: themeToggleHover.hovered ? 1 : 0
            border.color: themeRef.border
            
            Behavior on color {
                ColorAnimation { duration: themeRef.animFast }
            }
            
            HoverHandler { id: themeToggleHover }
            TapHandler { onTapped: themeRef.toggleTheme() }
            
            Row {
                anchors.centerIn: parent
                spacing: themeRef.spacingMd
                
                // Sun/Moon icon with rotation animation
                Icon {
                    size: themeRef.iconMd
                    source: themeRef.isDark ? "resources/icons/sun.svg" : "resources/icons/moon.svg"
                    color: themeToggleHover.hovered ? themeRef.accent : themeRef.textSecondary
                    anchors.verticalCenter: parent.verticalCenter
                    
                    rotation: themeRef.isDark ? 0 : 180
                    Behavior on rotation { NumberAnimation { duration: themeRef.animMedium; easing.type: Easing.OutBack } }
                }
                
                Text {
                    visible: root.expanded
                    text: themeRef.isDark ? qsTr("Light Mode") : qsTr("Dark Mode")
                    color: themeToggleHover.hovered ? themeRef.accent : themeRef.textSecondary
                    font.pixelSize: themeRef.fontSizeSm
                    font.family: themeRef.fontSecondary
                    anchors.verticalCenter: parent.verticalCenter
                    
                    opacity: root.expanded ? 1 : 0
                    Behavior on opacity {
                        NumberAnimation { duration: themeRef.animFast }
                    }
                }
            }
        }
        
        Item { Layout.preferredHeight: themeRef.spacingXs }
        
        // Expand/collapse button
        Rectangle {
            Layout.fillWidth: root.expanded
            Layout.preferredWidth: root.expanded ? -1 : themeRef.navItemHeight
            Layout.preferredHeight: themeRef.buttonHeightMd
            Layout.alignment: root.expanded ? Qt.AlignLeft : Qt.AlignHCenter
            Layout.leftMargin: root.expanded ? themeRef.spacingXs : 0
            Layout.rightMargin: root.expanded ? themeRef.spacingXs : 0
            color: expandHover.hovered ? themeRef.surfaceHover : "transparent"
            radius: themeRef.radiusMd
            border.width: expandHover.hovered ? 1 : 0
            border.color: themeRef.border
            
            Behavior on color {
                ColorAnimation { duration: themeRef.animFast }
            }
            
            HoverHandler { id: expandHover }
            TapHandler { onTapped: root.expanded = !root.expanded }
            
            Row {
                anchors.centerIn: parent
                spacing: themeRef.spacingMd
                
                // Menu/Arrow icon with animation
                Icon {
                    size: themeRef.iconMd
                    source: root.expanded ? "resources/icons/chevron-left.svg" : "resources/icons/menu.svg"
                    color: themeRef.textSecondary
                    anchors.verticalCenter: parent.verticalCenter
                }
                
                Text {
                    visible: root.expanded
                    text: qsTr("Collapse")
                    color: themeRef.textSecondary
                    font.pixelSize: themeRef.fontSizeSm
                    font.family: themeRef.fontSecondary
                    anchors.verticalCenter: parent.verticalCenter
                    
                    opacity: root.expanded ? 1 : 0
                    Behavior on opacity {
                        NumberAnimation { duration: themeRef.animFast }
                    }
                }
            }
        }
    }
    
    // Nav item component with clean design
    component NavItem: Item {
        id: navItem
        height: themeRef.navItemHeight
        
        required property QtObject themeRef
        property string label: ""
        property string iconType: ""
        property bool isActive: false
        property bool expanded: false
        
        signal clicked()
        
        HoverHandler { id: itemHover }
        TapHandler { onTapped: navItem.clicked() }
        
        // Background - square when collapsed, full width when expanded
        Rectangle {
            anchors.centerIn: parent
            width: navItem.expanded ? parent.width - themeRef.spacingSm * 2 : themeRef.navItemHeight - themeRef.spacingSm
            height: themeRef.navItemHeight - themeRef.spacingSm
            radius: themeRef.radiusMd
            color: navItem.isActive ? themeRef.accent : 
                   (itemHover.hovered ? Qt.rgba(1, 1, 1, 0.06) : "transparent")
            
            Behavior on color {
                ColorAnimation { duration: themeRef.animFast }
            }
            
            Behavior on width {
                NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic }
            }
        }
        
        Row {
            anchors.centerIn: parent
            spacing: themeRef.spacingMd
            
            // Icon
            Icon {
                size: themeRef.iconMd
                source: {
                    if (navItem.iconType === "home") return "resources/icons/home.svg"
                    if (navItem.iconType === "gallery") return "resources/icons/layout-grid.svg"
                    if (navItem.iconType === "settings") return "resources/icons/settings.svg"
                    return ""
                }
                color: navItem.isActive ? themeRef.textOnAccent : 
                       (itemHover.hovered ? themeRef.textPrimary : themeRef.textSecondary)
                anchors.verticalCenter: parent.verticalCenter
                
                // Scale on hover
                scale: itemHover.hovered && !navItem.isActive ? 1.1 : 1.0
                Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
            }
            
            // Label text (only when expanded)
            Text {
                visible: navItem.expanded
                text: navItem.label
                color: navItem.isActive ? themeRef.textOnAccent : 
                       (itemHover.hovered ? themeRef.textPrimary : themeRef.textSecondary)
                font.pixelSize: themeRef.fontSizeMd
                font.weight: navItem.isActive ? Font.DemiBold : Font.Normal
                font.family: themeRef.fontSecondary
                anchors.verticalCenter: parent.verticalCenter
                
                opacity: navItem.expanded ? 1 : 0
                Behavior on opacity {
                    NumberAnimation { duration: themeRef.animFast }
                }
            }
        }
    }
}
