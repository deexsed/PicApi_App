pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../styles"

ColumnLayout {
    id: root

    required property Theme themeRef
    required property string title
    property string description: ""
    property bool compact: false
    readonly property int titleSize: compact ? 26 : themeRef.headingSize(width)
    spacing: 5

    Label {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        text: root.title
        color: root.themeRef.textPrimary
        font.family: root.themeRef.fontDisplay
        font.pixelSize: root.titleSize
        font.weight: Font.DemiBold
        font.letterSpacing: -root.titleSize * 0.035
        wrapMode: Text.Wrap
        Accessible.role: Accessible.Heading
    }

    Label {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        visible: root.description.length > 0
        text: root.description
        color: root.themeRef.textSecondary
        font.family: root.themeRef.fontPrimary
        font.pixelSize: 14
        wrapMode: Text.Wrap
    }
}
