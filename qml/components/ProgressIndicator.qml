pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../styles"

Rectangle {
    id: root

    required property Theme themeRef
    property real progress: 0
    property string operationName: ""
    property string statusText: ""
    property bool isActive: false

    visible: isActive
    implicitHeight: details.implicitHeight + 22
    color: themeRef.surface
    radius: themeRef.radiusLg
    border.color: themeRef.border

    ColumnLayout {
        id: details
        anchors.fill: parent
        anchors.margins: 11
        spacing: 6

        Label {
            Layout.fillWidth: true
            text: root.operationName
            textFormat: Text.PlainText
            color: root.themeRef.textPrimary
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }

        UsageBar {
            Layout.fillWidth: true
            themeRef: root.themeRef
            to: 100
            value: root.progress
            Accessible.name: root.operationName
        }

        Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: root.statusText
            textFormat: Text.PlainText
            color: root.themeRef.textSecondary
            font.pixelSize: 12
            elide: Text.ElideRight
        }
    }
}
