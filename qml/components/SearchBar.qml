import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    height: 48
    color: themeRef.backgroundTertiary
    radius: themeRef.radiusLg
    border.width: searchField.activeFocus ? 2 : 0
    border.color: themeRef.accent
    
    required property QtObject themeRef
    property alias text: searchField.text
    property alias placeholderText: searchField.placeholderText
    
    signal searchRequested(string query)
    signal textChanged(string text)
    
    Behavior on border.width {
        NumberAnimation { duration: themeRef.animFast }
    }
    
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: themeRef.spacingLg
        anchors.rightMargin: themeRef.spacingMd
        spacing: themeRef.spacingMd
        
        // Search icon
        Image {
            Layout.preferredWidth: 24
            Layout.preferredHeight: 24
            source: "qrc:/qt/qml/picapiApp/resources/icons/search.svg"
            sourceSize.width: 24
            sourceSize.height: 24
            fillMode: Image.PreserveAspectFit
            smooth: true
            mipmap: true
            opacity: 0.8
        }
        
        // Search input
        TextField {
            id: searchField
            Layout.fillWidth: true
            Layout.fillHeight: true
            
            placeholderText: qsTr("Search...")
            placeholderTextColor: "#999999"
            color: "#ffffff"
            font.pixelSize: themeRef.fontSizeMd
            font.family: themeRef.fontFamily
            
            background: Rectangle {
                color: "transparent"
            }
            
            onTextChanged: root.textChanged(text)
            onAccepted: root.searchRequested(text)
        }
        
        // Clear button
        Rectangle {
            Layout.preferredWidth: 32
            Layout.preferredHeight: 32
            radius: themeRef.radiusRound
            color: clearHover.hovered ? themeRef.backgroundHover : "transparent"
            visible: searchField.text.length > 0
            
            HoverHandler {
                id: clearHover
            }
            
            TapHandler {
                onTapped: searchField.clear()
            }
            
            Image {
                anchors.centerIn: parent
                width: 16
                height: 16
                source: "qrc:/qt/qml/picapiApp/resources/icons/close.svg"
                sourceSize.width: 16
                sourceSize.height: 16
                fillMode: Image.PreserveAspectFit
                smooth: true
                opacity: 0.8
            }
        }
    }
}
