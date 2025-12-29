import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    height: themeRef.inputHeight
    color: themeRef.surface
    radius: themeRef.radiusLg
    border.width: searchField.activeFocus ? themeRef.borderWidthNormal : themeRef.borderWidthThin
    border.color: searchField.activeFocus ? themeRef.accent : themeRef.border
    
    required property QtObject themeRef
    property alias text: searchField.text
    property alias placeholderText: searchField.placeholderText
    
    signal searchRequested(string query)
    signal textChanged(string text)
    
    Behavior on border.width { NumberAnimation { duration: themeRef.animFast } }
    Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
    
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: themeRef.spacingLg
        anchors.rightMargin: themeRef.spacingMd
        spacing: themeRef.spacingMd
        
        // Search icon
        Icon {
            Layout.preferredWidth: themeRef.iconSm
            Layout.preferredHeight: themeRef.iconSm
            source: "resources/icons/search.svg"
            color: searchField.activeFocus ? themeRef.accent : themeRef.textMuted
            
            Behavior on color { ColorAnimation { duration: themeRef.animFast } }
        }
        
        // Search input
        TextField {
            id: searchField
            Layout.fillWidth: true
            Layout.fillHeight: true
            
            placeholderText: qsTr("Search...")
            placeholderTextColor: themeRef.textMuted
            color: themeRef.textPrimary
            font.pixelSize: themeRef.fontSizeMd
            font.family: themeRef.fontSecondary
            
            background: Rectangle {
                color: themeRef.transparent
            }
            
            onTextChanged: root.textChanged(text)
            onAccepted: root.searchRequested(text)
        }
        
        // Clear button
        Rectangle {
            Layout.preferredWidth: themeRef.buttonIconSizeSm
            Layout.preferredHeight: themeRef.buttonIconSizeSm
            radius: themeRef.radiusSm
            color: clearHover.hovered ? themeRef.surfaceHover : themeRef.transparent
            visible: searchField.text.length > 0
            
            HoverHandler { id: clearHover }
            TapHandler { onTapped: searchField.clear() }
            
            Icon {
                anchors.centerIn: parent
                size: themeRef.iconSm
                source: "resources/icons/close.svg"
                color: clearHover.hovered ? themeRef.textPrimary : themeRef.textMuted
                
                Behavior on color { ColorAnimation { duration: themeRef.animFast } }
            }
        }
    }
}
