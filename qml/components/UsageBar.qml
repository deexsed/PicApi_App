pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import "../styles"

ProgressBar {
    id: root

    required property Theme themeRef
    implicitHeight: 5

    background: Rectangle {
        color: root.themeRef.surfaceActive
        radius: 3
    }

    contentItem: Item {
        Rectangle {
            anchors.left: root.mirrored ? undefined : parent.left
            anchors.right: root.mirrored ? parent.right : undefined
            width: root.position * parent.width
            height: parent.height
            radius: 3
            color: root.themeRef.accent
        }
    }
}
