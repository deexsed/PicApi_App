pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../styles"

Button {
    id: root

    required property Theme themeRef
    property string iconName: ""
    property bool primary: false
    property bool selected: false
    property bool destructive: false
    property bool quiet: false
    property bool iconOnly: false
    property bool alignLeft: false
    readonly property color ink: destructive && down ? themeRef.closeButtonIcon
                               : destructive ? themeRef.error
                               : primary ? themeRef.textOnAccent
                               : selected ? themeRef.accent : themeRef.textPrimary

    display: iconOnly ? AbstractButton.IconOnly : AbstractButton.TextBesideIcon
    implicitHeight: 44
    implicitWidth: iconOnly ? implicitHeight : Math.max(44, implicitContentWidth + leftPadding + rightPadding)
    horizontalPadding: iconOnly ? 0 : 13
    verticalPadding: 0
    spacing: 8
    hoverEnabled: true

    font.family: themeRef.fontPrimary
    font.pixelSize: 13
    font.weight: primary || selected ? Font.DemiBold : Font.Medium
    icon.width: 17
    icon.height: 17
    icon.color: ink
    icon.source: iconName ? "qrc:/qt/qml/picapiApp/resources/icons/" + iconName + ".svg" : ""
    palette.buttonText: ink
    palette.brightText: ink
    opacity: enabled ? 1 : 0.48

    Accessible.name: text
    ToolTip.visible: iconOnly && (hovered || visualFocus)
    ToolTip.text: text
    ToolTip.delay: 400

    contentItem: Item {
        implicitWidth: face.implicitWidth
        implicitHeight: face.implicitHeight
        GridLayout {
            id: face
            readonly property bool stacked: root.display === AbstractButton.TextUnderIcon
            width: Math.min(implicitWidth, parent.width)
            height: implicitHeight
            x: root.alignLeft ? 0 : (parent.width - width) / 2
            anchors.verticalCenter: parent.verticalCenter
            columns: stacked ? 1 : 2
            columnSpacing: root.spacing
            rowSpacing: root.spacing

            Icon {
                Layout.alignment: Qt.AlignCenter
                visible: root.iconName.length > 0 && root.display !== AbstractButton.TextOnly
                source: visible ? "resources/icons/" + root.iconName + ".svg" : ""
                color: root.icon.color
                size: root.icon.width
            }

            Label {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                visible: root.text.length > 0 && root.display !== AbstractButton.IconOnly
                text: root.text
                textFormat: Text.PlainText
                horizontalAlignment: face.stacked ? Text.AlignHCenter : Text.AlignLeft
                elide: Text.ElideRight
                font: root.font
                color: root.ink
            }
        }
    }

    background: Rectangle {
        radius: root.themeRef.radiusMd
        color: root.destructive && root.down ? root.themeRef.closeButtonHover
              : root.primary ? (root.down ? root.themeRef.accentPressed
                                : root.hovered ? root.themeRef.accentHover : root.themeRef.accent)
              : root.down ? root.themeRef.surfaceActive
              : root.selected ? root.themeRef.accentMuted
              : root.hovered ? (root.destructive ? root.themeRef.errorMuted : root.themeRef.surfaceHover)
              : root.quiet ? "transparent" : root.themeRef.surface
        border.width: root.visualFocus ? 2 : root.quiet || root.primary ? 0 : 1
        border.color: root.visualFocus ? root.themeRef.accent : root.themeRef.border
    }
}
