import QtQuick

Item {
    id: root
    width: size
    height: size
    
    property int size: 48
    property bool running: true
    property QtObject themeRef: null
    property color indicatorColor: themeRef ? themeRef.accent : "#ffcc00"
    
    // Spinning arc
    Canvas {
        id: canvas
        anchors.fill: parent
        
        property real rotationAngle: 0
        property real arcLength: 0.7
        
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            
            var centerX = width / 2
            var centerY = height / 2
            var radius = Math.min(width, height) / 2 - 4
            var lineWidth = 4
            
            ctx.strokeStyle = root.indicatorColor
            ctx.lineWidth = lineWidth
            ctx.lineCap = "round"
            
            ctx.beginPath()
            var startAngle = rotationAngle * Math.PI / 180 - Math.PI / 2
            var endAngle = startAngle + arcLength * 2 * Math.PI
            ctx.arc(centerX, centerY, radius, startAngle, endAngle)
            ctx.stroke()
        }
        
        NumberAnimation on rotationAngle {
            running: root.running
            from: 0
            to: 360
            duration: 1000
            loops: Animation.Infinite
        }
        
        SequentialAnimation on arcLength {
            running: root.running
            loops: Animation.Infinite
            
            NumberAnimation {
                from: 0.1
                to: 0.7
                duration: 500
                easing.type: Easing.InOutQuad
            }
            NumberAnimation {
                from: 0.7
                to: 0.1
                duration: 500
                easing.type: Easing.InOutQuad
            }
        }
        
        onRotationAngleChanged: requestPaint()
        onArcLengthChanged: requestPaint()
    }
}
