import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects

Rectangle {
    id: root
    color: "transparent"
    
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
        
        // Header with icon
        Row {
            spacing: themeRef.spacingMd
            
            Icon {
                size: 24
                source: root.isEditing ? "resources/icons/edit.svg" : "resources/icons/add.svg"
                color: themeRef.accent
                anchors.verticalCenter: parent.verticalCenter
            }
            
            Column {
                spacing: 2
                
                Text {
                    text: root.isEditing ? qsTr("Edit API") : qsTr("Add API")
                    color: themeRef.textPrimary
                    font.pixelSize: themeRef.fontSizeXl
                    font.bold: true
                    font.family: themeRef.fontDisplay
                }
                
                Text {
                    text: root.isEditing ? qsTr("Modify existing source") : qsTr("Add a new image source")
                    color: themeRef.textMuted
                    font.pixelSize: themeRef.fontSizeSm
                    font.family: themeRef.fontSecondary
                }
            }
        }
        
        // Separator
        Rectangle {
            Layout.fillWidth: true
            height: 1
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: themeRef.accent }
                GradientStop { position: 0.5; color: themeRef.border }
                GradientStop { position: 1.0; color: "transparent" }
            }
            opacity: 0.5
        }
        
        Item { height: themeRef.spacingSm }
        
        // Name field
        ColumnLayout {
            Layout.fillWidth: true
            spacing: themeRef.spacingSm
            
            Text {
                text: qsTr("Name")
                color: themeRef.textSecondary
                font.pixelSize: themeRef.fontSizeSm
                font.family: themeRef.fontMono
                font.letterSpacing: 0.5
            }
            
            TextField {
                id: nameField
                Layout.fillWidth: true
                Layout.preferredHeight: themeRef.inputHeight
                
                placeholderText: qsTr("Example: My Custom API")
                placeholderTextColor: themeRef.textMuted
                color: themeRef.textPrimary
                font.pixelSize: themeRef.fontSizeMd
                font.family: themeRef.fontSecondary
                
                background: Rectangle {
                    color: themeRef.surface
                    radius: themeRef.radiusMd
                    border.width: nameField.activeFocus ? 2 : 1
                    border.color: nameField.activeFocus ? themeRef.accent : themeRef.border
                    
                    Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
                }
                
                leftPadding: themeRef.spacingMd
                rightPadding: themeRef.spacingMd
            }
        }
        
        // URL field
        ColumnLayout {
            Layout.fillWidth: true
            spacing: themeRef.spacingSm
            
            Row {
                spacing: themeRef.spacingXs
                
                Icon {
                    size: 12
                    source: "resources/icons/at.svg"
                    color: themeRef.textSecondary
                    anchors.verticalCenter: parent.verticalCenter
                }
                
                Text {
                    text: qsTr("API URL")
                    color: themeRef.textSecondary
                    font.pixelSize: themeRef.fontSizeSm
                    font.family: themeRef.fontMono
                    font.letterSpacing: 0.5
                }
            }
            
            TextField {
                id: urlField
                Layout.fillWidth: true
                Layout.preferredHeight: themeRef.inputHeight
                
                placeholderText: "https://api.example.com/image"
                placeholderTextColor: themeRef.textMuted
                color: themeRef.textPrimary
                font.pixelSize: themeRef.fontSizeMd
                font.family: themeRef.fontMono
                
                background: Rectangle {
                    color: themeRef.surface
                    radius: themeRef.radiusMd
                    border.width: urlField.activeFocus ? 2 : 1
                    border.color: urlField.activeFocus ? themeRef.accent : themeRef.border
                    
                    Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
                }
                
                leftPadding: themeRef.spacingMd
                rightPadding: themeRef.spacingMd
            }
            
            // Help text
            Row {
                spacing: themeRef.spacingXs
                
                Icon {
                    size: 14
                    source: "resources/icons/info.svg"
                    color: themeRef.textMuted
                    anchors.verticalCenter: parent.verticalCenter
                }
                
                Text {
                    text: qsTr("API must return JSON with 'url' or 'image' field")
                    color: themeRef.textMuted
                    font.pixelSize: themeRef.fontSizeXs
                    font.family: themeRef.fontSecondary
                }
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
                Layout.preferredHeight: themeRef.buttonHeightMd
                radius: themeRef.radiusMd
                color: cancelHover.hovered ? themeRef.surfaceHover : themeRef.surface
                border.width: 1
                border.color: cancelHover.hovered ? themeRef.accent : themeRef.border
                
                Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
                
                HoverHandler { id: cancelHover }
                
                TapHandler {
                    onTapped: {
                        root.clear()
                        root.cancelRequested()
                    }
                }
                
                Text {
                    anchors.centerIn: parent
                    text: qsTr("Cancel")
                    color: themeRef.textSecondary
                    font.pixelSize: themeRef.fontSizeMd
                    font.family: themeRef.fontSecondary
                }
            }
            
            // Save button
            Rectangle {
                Layout.preferredWidth: 120
                Layout.preferredHeight: themeRef.buttonHeightMd
                radius: themeRef.radiusMd
                opacity: nameField.text.length > 0 && urlField.text.length > 0 ? 1 : 0.5
                
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: saveHover.hovered ? themeRef.accentHover : themeRef.accent }
                    GradientStop { position: 1.0; color: saveHover.hovered ? themeRef.accentHover : themeRef.gradientPrimaryEnd }
                }
                
                layer.enabled: saveHover.hovered && nameField.text.length > 0 && urlField.text.length > 0
                layer.effect: MultiEffect {
                    shadowEnabled: true
                    shadowColor: themeRef.accent
                    shadowBlur: 0.3
                    shadowOpacity: 0.3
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
                
                Row {
                    anchors.centerIn: parent
                    spacing: themeRef.spacingSm
                    
                    Icon {
                        size: 16
                        source: "resources/icons/check.svg"
                        color: themeRef.textOnAccent
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: qsTr("Save")
                        color: themeRef.textOnAccent
                        font.pixelSize: themeRef.fontSizeMd
                        font.bold: true
                        font.family: themeRef.fontSecondary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                
                scale: saveHover.hovered ? 1.02 : 1.0
                Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
            }
        }
    }
}
