pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes

Shape {
    id: root

    required property color surround
    required property real cornerRadius
    property bool topOnly: false

    readonly property real fittedRadius: Math.max(0, Math.min(cornerRadius, width / 2, height / 2))
    preferredRendererType: Shape.CurveRenderer

    ShapePath {
        strokeWidth: -1
        fillColor: root.surround
        fillRule: ShapePath.OddEvenFill
        PathRectangle { width: root.width; height: root.height }
        PathRectangle {
            width: root.width
            height: root.height
            topLeftRadius: root.fittedRadius
            topRightRadius: root.fittedRadius
            bottomLeftRadius: root.topOnly ? 0 : root.fittedRadius
            bottomRightRadius: root.topOnly ? 0 : root.fittedRadius
        }
    }
}
