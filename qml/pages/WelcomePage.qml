import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root
    
    required property QtObject themeRef
    
    signal exploreClicked()
    signal refreshRequested()
    
    // Background
    Rectangle {
        anchors.fill: parent
        color: themeRef.background
        
        // Subtle animated gradient
        Rectangle {
            width: 600
            height: 600
            x: -200
            y: -200
            radius: 300
            opacity: 0.03
            
            gradient: Gradient {
                GradientStop { position: 0.0; color: themeRef.accent }
                GradientStop { position: 1.0; color: "transparent" }
            }
            
            SequentialAnimation on x {
                loops: Animation.Infinite
                NumberAnimation { to: 100; duration: 20000; easing.type: Easing.InOutSine }
                NumberAnimation { to: -200; duration: 20000; easing.type: Easing.InOutSine }
            }
        }
    }
    
    ColumnLayout {
        anchors.centerIn: parent
        spacing: themeRef.spacingXxl
        width: Math.min(parent.width * 0.8, 600)
        
        // Logo
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            width: 100
            height: 100
            radius: 24
            
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: themeRef.accent }
                GradientStop { position: 1.0; color: themeRef.secondary }
            }
            
            Text {
                anchors.centerIn: parent
                text: "P"
                color: "#ffffff"
                font.pixelSize: 48
                font.bold: true
                font.family: themeRef.fontFamily
            }
            
            SequentialAnimation on scale {
                loops: Animation.Infinite
                NumberAnimation { to: 1.05; duration: 2000; easing.type: Easing.InOutQuad }
                NumberAnimation { to: 1.0; duration: 2000; easing.type: Easing.InOutQuad }
            }
        }
        
        // Title
        Text {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Welcome to PicAPI")
            color: "#ffffff"
            font.pixelSize: 36
            font.bold: true
            font.family: themeRef.fontFamily
        }
        
        // Subtitle
        Text {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Discover beautiful anime artwork")
            color: "#cccccc"
            font.pixelSize: themeRef.fontSizeLg
            font.family: themeRef.fontFamily
        }
        
        Item { Layout.preferredHeight: themeRef.spacingLg }
        
        // Stats
        RowLayout {
            Layout.fillWidth: true
            spacing: themeRef.spacingLg
            
            StatItem {
                Layout.fillWidth: true
                themeRef: root.themeRef
                value: imageModel.count
                label: qsTr("Images")
            }
            
            StatItem {
                Layout.fillWidth: true
                themeRef: root.themeRef
                value: imageManager.favoritesCount()
                label: qsTr("Favorites")
            }
            
            StatItem {
                Layout.fillWidth: true
                themeRef: root.themeRef
                value: tagModel.count
                label: qsTr("Tags")
            }
        }
        
        Item { Layout.preferredHeight: themeRef.spacingXl }
        
        // Action buttons
        Row {
            Layout.alignment: Qt.AlignHCenter
            spacing: themeRef.spacingMd
            
            // Explore Gallery
            Rectangle {
                width: exploreRow.width + themeRef.spacingXxl * 2
                height: 48
                radius: 24
                
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: exploreHover.hovered ? themeRef.accentHover : themeRef.accent }
                    GradientStop { position: 1.0; color: exploreHover.hovered ? "#ffaa00" : themeRef.secondary }
                }
                
                HoverHandler { id: exploreHover }
                TapHandler { onTapped: root.exploreClicked() }
                
                Row {
                    id: exploreRow
                    anchors.centerIn: parent
                    spacing: themeRef.spacingSm
                    
                    Text {
                        text: qsTr("Explore Gallery")
                        color: "#ffffff"
                        font.pixelSize: themeRef.fontSizeMd
                        font.bold: true
                        font.family: themeRef.fontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: "→"
                        color: "#ffffff"
                        font.pixelSize: themeRef.fontSizeMd
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                
                scale: exploreHover.hovered ? 1.03 : 1.0
                Behavior on scale { NumberAnimation { duration: 100 } }
            }
            
            // Load Images
            Rectangle {
                width: loadRow.width + themeRef.spacingXl * 2
                height: 48
                radius: 24
                color: loadHover.hovered ? themeRef.backgroundHover : themeRef.backgroundSecondary
                border.width: 1
                border.color: themeRef.border
                
                HoverHandler { id: loadHover }
                TapHandler { onTapped: root.refreshRequested() }
                
                Row {
                    id: loadRow
                    anchors.centerIn: parent
                    spacing: themeRef.spacingSm
                    
                    Text {
                        text: "↻"
                        color: "#ffffff"
                        font.pixelSize: themeRef.fontSizeMd
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: qsTr("Load Images")
                        color: "#ffffff"
                        font.pixelSize: themeRef.fontSizeMd
                        font.family: themeRef.fontFamily
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                
                scale: loadHover.hovered ? 1.03 : 1.0
                Behavior on scale { NumberAnimation { duration: 100 } }
            }
        }
    }
    
    // Stat Item Component
    component StatItem: Rectangle {
        id: statItem
        height: 80
        color: themeRef.backgroundSecondary
        radius: themeRef.radiusMd
        
        required property QtObject themeRef
        property int value: 0
        property string label: ""
        
        Column {
            anchors.centerIn: parent
            spacing: themeRef.spacingXs
            
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: statItem.value.toString()
                color: themeRef.accent
                font.pixelSize: themeRef.fontSizeXxl
                font.bold: true
                font.family: themeRef.fontFamily
            }
            
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: statItem.label
                color: "#cccccc"
                font.pixelSize: themeRef.fontSizeSm
                font.family: themeRef.fontFamily
            }
        }
    }
}
