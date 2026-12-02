pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../styles"

Rectangle {
    id: root

    required property Theme themeRef
    required property int notificationType
    required property string title
    required property string message
    required property int duration

    signal dismissRequested()

    readonly property color statusColor: [themeRef.error, themeRef.warning, themeRef.info, themeRef.success][notificationType]
                                         ?? themeRef.accent
    readonly property string statusIcon: ["close", "warning", "info", "check"][notificationType] ?? "info"
    property bool dismissing: false

    implicitHeight: row.implicitHeight + 24
    radius: themeRef.radiusLg
    color: themeRef.backgroundElevated
    border.color: themeRef.border

    Accessible.role: Accessible.AlertMessage
    Accessible.name: title.length ? title + ". " + message : message

    function dismiss() {
        if (dismissing)
            return
        if (!themeRef.motionEnabled || !visible) {
            dismissRequested()
            return
        }
        dismissing = true
        appear.stop()
        disappear.start()
    }

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.margins: 11
        spacing: 9

        Icon {
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: 5
            size: 19
            source: "resources/icons/" + root.statusIcon + ".svg"
            color: root.statusColor
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 3

            Label {
                Layout.fillWidth: true
                visible: text.length > 0
                text: root.title
                color: root.themeRef.textPrimary
                font.weight: Font.DemiBold
                font.pixelSize: 14
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                visible: text.length > 0
                text: root.message
                color: root.themeRef.textSecondary
                font.pixelSize: 13
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
            }
        }

        AppButton {
            themeRef: root.themeRef
            Layout.alignment: Qt.AlignTop
            implicitWidth: 34
            implicitHeight: 34
            text: qsTr("Dismiss notification")
            iconName: "close"
            iconOnly: true
            quiet: true
            enabled: !root.dismissing
            onClicked: root.dismiss()
        }
    }

    Timer {
        interval: Math.max(1, root.duration)
        running: root.duration > 0 && !root.dismissing
        onTriggered: root.dismiss()
    }

    OpacityAnimator {
        id: appear
        target: root
        from: 0
        to: 1
        duration: root.themeRef.transitionDuration
        easing.type: Easing.OutCubic
    }
    OpacityAnimator {
        id: disappear
        target: root
        from: 1
        to: 0
        duration: 140
        easing.type: Easing.OutCubic
        onFinished: root.dismissRequested()
    }

    Component.onCompleted: {
        if (themeRef.motionEnabled && visible)
            appear.start()
    }
}
