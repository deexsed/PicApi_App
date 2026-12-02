pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: root
    property color color: "white"
    property int size: 24
    property string source: ""

    width: size
    height: size
    implicitWidth: size
    implicitHeight: size

    Image {
        anchors.fill: parent
        source: root.source ? "image://icon/" + root.color.toString().slice(1) + "/" + root.source : ""
        sourceSize: Qt.size(root.size, root.size)
        fillMode: Image.PreserveAspectFit
    }
}
