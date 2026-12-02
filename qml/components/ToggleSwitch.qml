pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import "../styles"

Switch {
    id: root

    required property Theme themeRef
    property bool labeled: false

    implicitWidth: labeled ? implicitContentWidth + rightPadding : 48
    implicitHeight: Math.max(38, implicitContentHeight + 6)
    padding: 0
    rightPadding: labeled ? 53 : 0
    hoverEnabled: true
    font.family: themeRef.fontPrimary
    font.pixelSize: 13
    Accessible.name: text

    indicator: Rectangle {
        x: root.labeled ? root.width - width - 2 : (root.width - width) / 2
        y: (root.height - height) / 2
        width: 42
        height: 24
        radius: height / 2
        color: root.checked ? root.themeRef.accent
               : root.hovered || root.down ? root.themeRef.surfaceActive : root.themeRef.backgroundSecondary
        border.width: root.visualFocus ? 2 : 1
        border.color: root.visualFocus ? root.themeRef.accent : root.checked ? root.themeRef.accent : root.themeRef.border

        Rectangle {
            width: 16
            height: width
            radius: width / 2
            anchors.verticalCenter: parent.verticalCenter
            x: 4 + (parent.width - width - 8) * root.visualPosition
            color: root.checked ? root.themeRef.textOnAccent : root.themeRef.textMuted
            Behavior on x {
                enabled: root.themeRef.motionEnabled && !root.pressed
                NumberAnimation { duration: 140; easing.type: Easing.OutCubic }
            }
        }
    }

    contentItem: Label {
        text: root.labeled ? root.text : ""
        textFormat: Text.PlainText
        color: root.enabled ? root.themeRef.textPrimary : root.themeRef.textMuted
        font: root.font
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.Wrap
    }
}
