pragma ComponentBehavior: Bound
import QtQuick

GridView {
    id: grid

    required property bool freezeGeometry

    clip: true

    // Keep the virtualized layout stable while the native window changes around it.
    function updateViewport() {
        if (freezeGeometry)
            return
        width = parent?.width ?? 0
        height = parent?.height ?? 0
    }

    onFreezeGeometryChanged: updateViewport()
    onParentChanged: updateViewport()
    Component.onCompleted: updateViewport()

    Connections {
        target: grid.parent
        enabled: !grid.freezeGeometry
        function onWidthChanged() { grid.updateViewport() }
        function onHeightChanged() { grid.updateViewport() }
    }
}
