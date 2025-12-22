import QtQuick

Item {
    id: root
    width: size
    height: size
    
    property int size: 48
    property bool running: true
    property QtObject themeRef: null
    property color indicatorColor: themeRef ? themeRef.accent : "#d4a012"
    property color secondaryColor: themeRef ? themeRef.secondary : "#2d9cdb"
    property bool showGlow: size >= 32
    
    // Glow effect behind the spinner
    Rectangle {
        anchors.centerIn: parent
        width: parent.width * 1.5
        height: parent.height * 1.5
        radius: width / 2
        visible: root.showGlow && root.running
        
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(indicatorColor.r, indicatorColor.g, indicatorColor.b, 0.15) }
            GradientStop { position: 1.0; color: root.themeRef ? root.themeRef.transparent : "transparent" }
        }
        
        opacity: glowOpacity
        property real glowOpacity: root.themeRef ? root.themeRef.opacityDisabled : 0.5
        
        SequentialAnimation on glowOpacity {
            running: root.running && root.showGlow
            loops: Animation.Infinite
            NumberAnimation { to: 1.0; duration: root.themeRef ? root.themeRef.animVerySlow + root.themeRef.animNormal : 800; easing.type: Easing.InOutSine }
            NumberAnimation { to: 0.5; duration: root.themeRef ? root.themeRef.animVerySlow + root.themeRef.animNormal : 800; easing.type: Easing.InOutSine }
        }
    }
    
    // Primary spinning arc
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
            var radius = Math.min(width, height) / 2 - Math.max(2, root.size / 12)
            var lineWidth = Math.max(2, root.size / 12)
            
            ctx.lineCap = "round"
            ctx.lineWidth = lineWidth
            
            // Main arc with gradient-like effect
            var startAngle = rotationAngle * Math.PI / 180 - Math.PI / 2
            var endAngle = startAngle + arcLength * 2 * Math.PI
            
            // Draw main arc
            ctx.strokeStyle = root.indicatorColor
            ctx.beginPath()
            ctx.arc(centerX, centerY, radius, startAngle, endAngle)
            ctx.stroke()
            
            // Draw secondary trailing arc (dimmer)
            if (root.size >= 24) {
                ctx.strokeStyle = Qt.rgba(root.indicatorColor.r, root.indicatorColor.g, root.indicatorColor.b, 0.3)
                ctx.beginPath()
                ctx.arc(centerX, centerY, radius, endAngle, startAngle + 2 * Math.PI)
                ctx.stroke()
            }
        }
        
        NumberAnimation on rotationAngle {
            running: root.running
            from: 0
            to: 360
            duration: root.themeRef ? root.themeRef.animVerySlow * 1.5 : 900
            loops: Animation.Infinite
        }
        
        SequentialAnimation on arcLength {
            running: root.running
            loops: Animation.Infinite
            
            NumberAnimation {
                from: 0.1
                to: 0.75
                duration: root.themeRef ? root.themeRef.animSlow + root.themeRef.animInstant : 450
                easing.type: Easing.InOutQuad
            }
            NumberAnimation {
                from: 0.75
                to: 0.1
                duration: root.themeRef ? root.themeRef.animSlow + root.themeRef.animInstant : 450
                easing.type: Easing.InOutQuad
            }
        }
        
        onRotationAngleChanged: requestPaint()
        onArcLengthChanged: requestPaint()
    }
    
    // Secondary spinning arc (counter-rotating) for larger sizes
    Canvas {
        id: secondaryCanvas
        anchors.fill: parent
        visible: root.size >= 40
        
        property real rotationAngle: 0
        
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            
            var centerX = width / 2
            var centerY = height / 2
            var radius = Math.min(width, height) / 2 - Math.max(2, root.size / 12) - Math.max(4, root.size / 8)
            var lineWidth = Math.max(1, root.size / 24)
            
            ctx.strokeStyle = root.secondaryColor
            ctx.lineWidth = lineWidth
            ctx.lineCap = "round"
            
            var startAngle = -rotationAngle * Math.PI / 180 - Math.PI / 2
            var endAngle = startAngle + 0.4 * 2 * Math.PI
            
            ctx.beginPath()
            ctx.arc(centerX, centerY, radius, startAngle, endAngle)
            ctx.stroke()
        }
        
        NumberAnimation on rotationAngle {
            running: root.running && secondaryCanvas.visible
            from: 0
            to: 360
            duration: root.themeRef ? root.themeRef.animVerySlow * 2 : 1200
            loops: Animation.Infinite
        }
        
        onRotationAngleChanged: requestPaint()
    }
}
