pragma ComponentBehavior: Bound
import QtQuick
import "../styles"

Item {
    id: root
    required property Theme themeRef
    property int size: 32
    property bool running: true

    width: size
    height: size
    implicitWidth: size
    implicitHeight: size

    Icon {
        id: symbol
        anchors.centerIn: parent
        source: "resources/icons/loader.svg"
        color: root.themeRef.accent
        size: root.size
    }
    RotationAnimator {
        target: symbol
        from: 0
        to: 360
        duration: 850
        loops: Animation.Infinite
        running: root.visible && root.running && root.themeRef.motionEnabled
        onRunningChanged: {
            if (!running)
                symbol.rotation = 0
        }
    }
}
