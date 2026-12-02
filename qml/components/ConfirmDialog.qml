pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../styles"

Popup {
    id: root

    required property Theme themeRef
    required property string title
    required property string message
    required property string confirmText
    required property string cancelText

    signal accepted()

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.max(0, Math.min(408, parent.width - 24)) : 0
    contentWidth: availableWidth
    implicitHeight: contents.implicitHeight + topPadding + bottomPadding
    padding: 16
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape

    Overlay.modal: Rectangle {
        color: root.themeRef.alpha(root.themeRef.overlay, root.themeRef.isDark ? 0.62 : 0.38)
    }

    enter: Transition {
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: root.themeRef.transitionDuration
            easing.type: Easing.OutCubic
        }
    }

    background: Rectangle {
        color: root.themeRef.surface
        border.color: root.themeRef.border
        radius: root.themeRef.radiusLg
    }

    contentItem: ColumnLayout {
        id: contents
        spacing: 11
        Accessible.role: Accessible.Dialog
        Accessible.name: root.title

        Label {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            text: root.title
            textFormat: Text.PlainText
            color: root.themeRef.textPrimary
            font.pixelSize: 21
            font.weight: Font.DemiBold
            wrapMode: Text.Wrap
            Accessible.role: Accessible.Heading
        }

        Label {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            text: root.message
            textFormat: Text.PlainText
            color: root.themeRef.textSecondary
            font.pixelSize: 14
            wrapMode: Text.Wrap
        }

        GridLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            columns: cancel.implicitWidth + confirm.implicitWidth + 8 <= width ? 3 : 1
            columnSpacing: 8
            rowSpacing: 6

            Item {
                Layout.fillWidth: true
                visible: parent.columns === 3
            }

            AppButton {
                id: cancel
                themeRef: root.themeRef
                Layout.fillWidth: parent.columns === 1
                text: root.cancelText
                onClicked: root.close()
            }

            AppButton {
                id: confirm
                themeRef: root.themeRef
                Layout.fillWidth: parent.columns === 1
                text: root.confirmText
                destructive: true
                onClicked: {
                    root.close()
                    root.accepted()
                }
            }
        }
    }

    onOpened: cancel.forceActiveFocus()
}
