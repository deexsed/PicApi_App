import QtQuick
import QtQuick.Effects

Item {
    id: root
    
    property string source: ""
    property color color: Qt.rgba(1, 1, 1, 1)  // Default white, should be overridden with themeRef
    property int size: 24
    
    width: size
    height: size
    
    Image {
        id: iconImage
        anchors.fill: parent
        source: root.source ? ("qrc:/qt/qml/picapiApp/" + root.source) : ""
        sourceSize: Qt.size(root.size, root.size)
        fillMode: Image.PreserveAspectFit
        visible: false
        cache: true
        asynchronous: false
    }
    
    // Color overlay using MultiEffect
    MultiEffect {
        anchors.fill: parent
        source: iconImage
        colorization: 1.0
        colorizationColor: root.color
        visible: iconImage.status === Image.Ready
    }
}

