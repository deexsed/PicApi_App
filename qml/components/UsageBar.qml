pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import "../styles"

ProgressBar {
    id: root

    required property Theme themeRef
    property real cornerRadius: 3
    implicitHeight: 5
    padding: 0

    background: Rectangle {
        color: root.themeRef.surfaceActive
        radius: Math.min(root.cornerRadius, height / 2)
    }

    contentItem: Item {
        id: track

        readonly property bool animate: root.indeterminate && root.themeRef.motionEnabled
        property real travel: 0

        clip: true

        NumberAnimation on travel {
            from: 0
            to: 1
            duration: 1600
            loops: Animation.Infinite
            running: root.visible && track.animate
        }

        Rectangle {
            width: root.indeterminate ? Math.min(track.width * 0.3, 160) : root.position * track.width
            height: track.height
            radius: Math.min(root.cornerRadius, height / 2)
            color: root.themeRef.accent

            x: {
                if (!root.indeterminate)
                    return root.mirrored ? track.width - width : 0
                if (!track.animate)
                    return (track.width - width) / 2
                const phase = root.mirrored ? 1 - track.travel : track.travel
                return phase * (track.width + width) - width
            }
        }
    }
}
