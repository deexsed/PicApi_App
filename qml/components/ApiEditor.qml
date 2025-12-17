import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    color: themeRef.backgroundSecondary
    radius: themeRef.radiusLg
    
    required property QtObject themeRef
    property string editingId: ""
    property bool isEditing: editingId.length > 0
    
    signal saveRequested(string id, string name, string url)
    signal cancelRequested()
    
    function startEditing(id, name, url) {
        editingId = id
        nameField.text = name
        urlField.text = url
    }
    
    function startAdding() {
        editingId = ""
        nameField.text = ""
        urlField.text = ""
    }
    
    function clear() {
        editingId = ""
        nameField.text = ""
        urlField.text = ""
    }
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: themeRef.spacingXl
        spacing: themeRef.spacingLg
        
        // Header
        Text {
            text: root.isEditing ? qsTr("Edit API") : qsTr("Add API")
            color: "#ffffff"
            font.pixelSize: themeRef.fontSizeXl
            font.bold: true
            font.family: themeRef.fontFamily
        }
        
        // Name field
        ColumnLayout {
            Layout.fillWidth: true
            spacing: themeRef.spacingSm
            
            Text {
                text: qsTr("Name")
                color: "#cccccc"
                font.pixelSize: themeRef.fontSizeSm
                font.family: themeRef.fontFamily
            }
            
            TextField {
                id: nameField
                Layout.fillWidth: true
                Layout.preferredHeight: 44
                
                placeholderText: qsTr("Example: My Custom API")
                placeholderTextColor: "#999999"
                color: "#ffffff"
                font.pixelSize: themeRef.fontSizeMd
                font.family: themeRef.fontFamily
                
                background: Rectangle {
                    color: themeRef.backgroundTertiary
                    radius: themeRef.radiusMd
                    border.width: nameField.activeFocus ? 2 : 0
                    border.color: themeRef.accent
                }
                
                leftPadding: themeRef.spacingMd
                rightPadding: themeRef.spacingMd
            }
        }
        
        // URL field
        ColumnLayout {
            Layout.fillWidth: true
            spacing: themeRef.spacingSm
            
            Text {
                text: qsTr("API URL")
                color: "#cccccc"
                font.pixelSize: themeRef.fontSizeSm
                font.family: themeRef.fontFamily
            }
            
            TextField {
                id: urlField
                Layout.fillWidth: true
                Layout.preferredHeight: 44
                
                placeholderText: "https://api.example.com/image"
                placeholderTextColor: "#999999"
                color: "#ffffff"
                font.pixelSize: themeRef.fontSizeMd
                font.family: themeRef.fontFamily
                
                background: Rectangle {
                    color: themeRef.backgroundTertiary
                    radius: themeRef.radiusMd
                    border.width: urlField.activeFocus ? 2 : 0
                    border.color: themeRef.accent
                }
                
                leftPadding: themeRef.spacingMd
                rightPadding: themeRef.spacingMd
            }
            
            Text {
                text: qsTr("API must return JSON with 'url' or 'image' field")
                color: "#999999"
                font.pixelSize: themeRef.fontSizeXs
                font.family: themeRef.fontFamily
            }
        }
        
        // Spacer
        Item { Layout.fillHeight: true }
        
        // Buttons
        RowLayout {
            Layout.fillWidth: true
            spacing: themeRef.spacingMd
            
            Item { Layout.fillWidth: true }
            
            // Cancel button
            Rectangle {
                Layout.preferredWidth: 100
                Layout.preferredHeight: 40
                radius: themeRef.radiusMd
                color: cancelHover.hovered ? themeRef.backgroundHover : "transparent"
                border.width: 1
                border.color: themeRef.border
                
                HoverHandler {
                    id: cancelHover
                }
                
                TapHandler {
                    onTapped: {
                        root.clear()
                        root.cancelRequested()
                    }
                }
                
                Text {
                    anchors.centerIn: parent
                    text: qsTr("Cancel")
                    color: "#ffffff"
                    font.pixelSize: themeRef.fontSizeMd
                    font.family: themeRef.fontFamily
                }
            }
            
            // Save button
            Rectangle {
                Layout.preferredWidth: 120
                Layout.preferredHeight: 40
                radius: themeRef.radiusMd
                color: saveHover.hovered ? themeRef.accentHover : themeRef.accent
                opacity: nameField.text.length > 0 && urlField.text.length > 0 ? 1 : 0.5
                
                Behavior on color {
                    ColorAnimation { duration: themeRef.animFast }
                }
                
                HoverHandler {
                    id: saveHover
                    enabled: nameField.text.length > 0 && urlField.text.length > 0
                }
                
                TapHandler {
                    enabled: nameField.text.length > 0 && urlField.text.length > 0
                    onTapped: {
                        root.saveRequested(root.editingId, nameField.text, urlField.text)
                        root.clear()
                    }
                }
                
                Text {
                    anchors.centerIn: parent
                    text: qsTr("Save")
                    color: "#0a0a0a"
                    font.pixelSize: themeRef.fontSizeMd
                    font.bold: true
                    font.family: themeRef.fontFamily
                }
            }
        }
    }
}
