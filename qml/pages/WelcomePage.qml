import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects
import "../components"

Item {
    id: root
    
    required property QtObject themeRef
    
    signal exploreClicked()
    signal refreshRequested()
    
    // Animated background with mesh gradient effect
    Rectangle {
        anchors.fill: parent
        color: themeRef.background
        
        // Animated gradient orbs (Endfield style) - GPU cached for performance
        Item {
            id: orbContainer
            anchors.fill: parent
            layer.enabled: true  // Rasterize entire layer to texture
            layer.smooth: true
            
            // Primary yellow orb
            Rectangle {
                id: orb1
                width: 500
                height: 500
                x: parent.width * 0.6
                y: -120
                radius: 250
                opacity: 0.05
                
                gradient: Gradient {
                    GradientStop { position: 0.0; color: themeRef.accent }
                    GradientStop { position: 0.6; color: themeRef.gradientPrimaryEnd }
                    GradientStop { position: 1.0; color: "transparent" }
                }
                
                // Single slow animation for minimal CPU usage
                SequentialAnimation on x {
                    loops: Animation.Infinite
                    NumberAnimation { to: parent.width * 0.65; duration: 25000; easing.type: Easing.InOutSine }
                    NumberAnimation { to: parent.width * 0.6; duration: 25000; easing.type: Easing.InOutSine }
                }
            }
            
            // Secondary cyan orb
            Rectangle {
                id: orb2
                width: 450
                height: 450
                x: -180
                y: parent.height * 0.5
                radius: 225
                opacity: 0.04
                
                gradient: Gradient {
                    GradientStop { position: 0.0; color: themeRef.secondary }
                    GradientStop { position: 0.6; color: themeRef.gradientSecondaryEnd }
                    GradientStop { position: 1.0; color: "transparent" }
                }
                
                SequentialAnimation on x {
                    loops: Animation.Infinite
                    NumberAnimation { to: -120; duration: 30000; easing.type: Easing.InOutSine }
                    NumberAnimation { to: -180; duration: 30000; easing.type: Easing.InOutSine }
                }
            }
            
            // Tertiary purple orb
            Rectangle {
                id: orb3
                width: 380
                height: 380
                x: parent.width * 0.3
                y: parent.height - 190
                radius: 190
                opacity: 0.03
                
                gradient: Gradient {
                    GradientStop { position: 0.0; color: themeRef.tertiary }
                    GradientStop { position: 1.0; color: "transparent" }
                }
                
                SequentialAnimation on y {
                    loops: Animation.Infinite
                    NumberAnimation { to: parent.height - 230; duration: 35000; easing.type: Easing.InOutSine }
                    NumberAnimation { to: parent.height - 190; duration: 35000; easing.type: Easing.InOutSine }
                }
            }
        }
        
        // Grid pattern overlay (tech feel) - optimized rendering
        Canvas {
            id: gridCanvas
            anchors.fill: parent
            opacity: themeRef.noiseOpacity
            renderStrategy: Canvas.Cooperative  // Non-blocking render
            renderTarget: Canvas.FramebufferObject  // GPU texture cache
            
            // Debounce repaints during window resize
            property bool pendingRepaint: false
            Timer {
                id: repaintDebounce
                interval: 150
                onTriggered: {
                    gridCanvas.pendingRepaint = false
                    gridCanvas.requestPaint()
                }
            }
            
            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                ctx.strokeStyle = root.themeRef.textPrimary
                ctx.lineWidth = 0.5
                
                var gridSize = themeRef.spacing4xl
                
                // Vertical lines
                for (var x = 0; x < width; x += gridSize) {
                    ctx.beginPath()
                    ctx.moveTo(x, 0)
                    ctx.lineTo(x, height)
                    ctx.stroke()
                }
                
                // Horizontal lines
                for (var y = 0; y < height; y += gridSize) {
                    ctx.beginPath()
                    ctx.moveTo(0, y)
                    ctx.lineTo(width, y)
                    ctx.stroke()
                }
            }
            
            Component.onCompleted: requestPaint()
            onWidthChanged: {
                if (!repaintDebounce.running) repaintDebounce.start()
            }
            onHeightChanged: {
                if (!repaintDebounce.running) repaintDebounce.start()
            }
        }
        
        // Floating particles - GPU cached, simplified animations
        Item {
            id: particleContainer
            anchors.fill: parent
            layer.enabled: true  // Cache all particles to single texture
            layer.smooth: true
            
            Repeater {
                model: Math.round((themeRef.particleCount + 20) / 2)  // Average for balance
                
                Rectangle {
                    property real startX: Math.random() * parent.width
                    property real startY: Math.random() * parent.height
                    property real particleSize: 2 + Math.random() * 2
                    property real animDuration: 20000 + Math.random() * 15000  // Slower = less CPU
                    
                    x: startX
                    y: startY
                    width: particleSize
                    height: particleSize
                    radius: particleSize / 2
                    color: index % 3 === 0 ? themeRef.accent : 
                           index % 3 === 1 ? themeRef.secondary : themeRef.tertiary
                    opacity: 0.2
                    
                    // Single Y animation only (no opacity animation)
                    SequentialAnimation on y {
                        loops: Animation.Infinite
                        NumberAnimation { 
                            to: startY - 80 - Math.random() * 100
                            duration: animDuration
                            easing.type: Easing.InOutSine 
                        }
                        NumberAnimation { 
                            to: startY
                            duration: animDuration
                            easing.type: Easing.InOutSine 
                        }
                    }
                }
            }
        }
    }
    
    // Main content
    ColumnLayout {
        anchors.centerIn: parent
        spacing: themeRef.spacingXl
        width: Math.min(parent.width * 0.85, themeRef.contentMaxWidth / 2)
        
        // Logo with glow effect
        Item {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: themeRef.spacing5xl + themeRef.spacingXl
            Layout.preferredHeight: themeRef.spacing5xl + themeRef.spacingXl
            
            // Outer glow
            Rectangle {
                anchors.centerIn: parent
                width: themeRef.spacing5xl + themeRef.spacing4xl
                height: themeRef.spacing5xl + themeRef.spacing4xl
                radius: width / 2
                color: "transparent"
                
                Rectangle {
                    anchors.fill: parent
                    radius: parent.radius
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: themeRef.accentGlow }
                        GradientStop { position: 0.5; color: themeRef.accentMuted }
                        GradientStop { position: 1.0; color: "transparent" }
                    }
                }
                
                SequentialAnimation on scale {
                    loops: Animation.Infinite
                    NumberAnimation { to: 1.1; duration: themeRef.animVerySlow * 5; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 1.0; duration: themeRef.animVerySlow * 5; easing.type: Easing.InOutSine }
                }
            }
            
            // Main logo
            Rectangle {
                anchors.centerIn: parent
                width: themeRef.spacing5xl + themeRef.spacingLg
                height: themeRef.spacing5xl + themeRef.spacingLg
                radius: themeRef.radiusXxl
                
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: themeRef.accent }
                    GradientStop { position: 1.0; color: themeRef.gradientPrimaryEnd }
                }
                
                // Inner border
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: themeRef.spacingXxs + 1
                    radius: themeRef.radiusXl
                    color: themeRef.background
                    
                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: themeRef.spacingXxs + 1
                        radius: themeRef.radiusLg
                        
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0.0; color: themeRef.accent }
                            GradientStop { position: 1.0; color: themeRef.gradientPrimaryEnd }
                        }
                        
                        Text {
                            anchors.centerIn: parent
                            text: "P"
                            color: themeRef.textOnAccent
                            font.pixelSize: themeRef.fontSize5xl
                            font.bold: true
                            font.family: themeRef.fontDisplay
                            font.letterSpacing: -2
                        }
                    }
                }
            }
        }
        
        Item { Layout.preferredHeight: themeRef.spacingSm }
        
        // Title with gradient text effect (simulated)
        Column {
            Layout.alignment: Qt.AlignHCenter
            spacing: themeRef.spacingXs
            
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "PICAPI"
                color: themeRef.textPrimary
                font.pixelSize: themeRef.fontSize5xl
                font.bold: true
                font.family: themeRef.fontDisplay
                font.letterSpacing: 8
            }
            
            // Subtitle with tech styling
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: themeRef.spacingMd
                
                Rectangle {
                    width: themeRef.spacingXxl
                    height: 1
                    color: themeRef.accent
                    opacity: 0.5
                    anchors.verticalCenter: parent.verticalCenter
                }
                
                Text {
                    text: qsTr("IMAGE GALLERY")
                    color: themeRef.accent
                    font.pixelSize: themeRef.fontSizeSm
                    font.family: themeRef.fontMono
                    font.letterSpacing: themeRef.spacingXs
                    opacity: 0.9
                }
                
                Rectangle {
                    width: themeRef.spacingXxl
                    height: 1
                    color: themeRef.accent
                    opacity: 0.5
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }
        
        // Description
        Text {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: parent.width * 0.8
            text: qsTr("Discover beautiful anime artwork from multiple sources")
            color: themeRef.textSecondary
            font.pixelSize: themeRef.fontSizeLg
            font.family: themeRef.fontSecondary
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            lineHeight: 1.4
        }
        
        Item { Layout.preferredHeight: themeRef.spacingXl }
        
        // Stats row with modern cards
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: themeRef.spacing5xl + themeRef.spacingXs
            spacing: themeRef.spacingMd
            
            StatCard {
                Layout.fillWidth: true
                Layout.fillHeight: true
                themeRef: root.themeRef
                value: imageModel.count
                label: qsTr("Images")
                iconSource: "resources/icons/file-image.svg"
                accentColor: themeRef.accent
            }
            
            StatCard {
                Layout.fillWidth: true
                Layout.fillHeight: true
                themeRef: root.themeRef
                value: imageManager.favoritesCount()
                label: qsTr("Favorites")
                iconSource: "resources/icons/star.svg"
                accentColor: themeRef.ruby
            }
            
            StatCard {
                Layout.fillWidth: true
                Layout.fillHeight: true
                themeRef: root.themeRef
                value: tagModel.count
                label: qsTr("Tags")
                iconSource: "resources/icons/sparkles.svg"
                accentColor: themeRef.secondary
            }
        }
        
        Item { Layout.preferredHeight: themeRef.spacingXxl }
        
        // Action buttons
        Row {
            Layout.alignment: Qt.AlignHCenter
            spacing: themeRef.spacingLg
            
            // Primary CTA - Explore Gallery
            Rectangle {
                id: exploreBtn
                width: exploreRow.width + themeRef.spacing3xl * 2
                height: themeRef.buttonHeightXl
                radius: themeRef.radiusLg
                
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: exploreHover.hovered ? themeRef.accentHover : themeRef.accent }
                    GradientStop { position: 1.0; color: exploreHover.hovered ? themeRef.accentHover : themeRef.gradientPrimaryEnd }
                }
                
                // Glow on hover
                layer.enabled: exploreHover.hovered
                layer.effect: MultiEffect {
                    shadowEnabled: true
                    shadowColor: themeRef.accent
                    shadowBlur: 0.6
                    shadowOpacity: 0.4
                    shadowVerticalOffset: 4
                }
                
                HoverHandler { id: exploreHover }
                TapHandler { onTapped: root.exploreClicked() }
                
                Row {
                    id: exploreRow
                    anchors.centerIn: parent
                    spacing: themeRef.spacingMd
                    
                    // Zap icon for quick action
                    Icon {
                        size: themeRef.iconSm
                        source: "resources/icons/zap.svg"
                        color: themeRef.textOnAccent
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: qsTr("Explore Gallery")
                        color: themeRef.textOnAccent
                        font.pixelSize: themeRef.fontSizeMd
                        font.weight: Font.DemiBold
                        font.family: themeRef.fontSecondary
                        font.letterSpacing: 0.5
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    // Arrow icon
                    Icon {
                        size: themeRef.iconMd
                        source: "resources/icons/chevron-right.svg"
                        color: themeRef.textOnAccent
                        anchors.verticalCenter: parent.verticalCenter
                        
                        x: exploreHover.hovered ? themeRef.spacingXxs + 1 : 0
                        Behavior on x { NumberAnimation { duration: themeRef.animFast } }
                    }
                }
                
                scale: exploreHover.hovered ? 1.02 : 1.0
                Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
            }
            
            // Secondary CTA - Load Images
            Rectangle {
                width: loadRow.width + themeRef.spacingXxl * 2
                height: themeRef.buttonHeightXl
                radius: themeRef.radiusLg
                color: loadHover.hovered ? themeRef.surfaceHover : themeRef.surface
                border.width: 1
                border.color: loadHover.hovered ? themeRef.accent : themeRef.border
                
                HoverHandler { id: loadHover }
                TapHandler { onTapped: root.refreshRequested() }
                
                Row {
                    id: loadRow
                    anchors.centerIn: parent
                    spacing: themeRef.spacingMd
                    
                    // Image plus icon
                    Icon {
                        size: themeRef.iconMd
                        source: apiManager.isLoading ? "resources/icons/loader.svg" : "resources/icons/image-plus.svg"
                        color: loadHover.hovered ? themeRef.accent : themeRef.textPrimary
                        anchors.verticalCenter: parent.verticalCenter
                        
                        rotation: apiManager.isLoading ? 360 : 0
                        
                        RotationAnimation on rotation {
                            running: apiManager.isLoading
                            from: 0
                            to: 360
                            duration: themeRef.animVerySlow * 2
                            loops: Animation.Infinite
                        }
                    }
                    
                    Text {
                        text: apiManager.isLoading ? qsTr("Loading...") : qsTr("Load Images")
                        color: loadHover.hovered ? themeRef.accent : themeRef.textPrimary
                        font.pixelSize: themeRef.fontSizeMd
                        font.family: themeRef.fontSecondary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                
                scale: loadHover.hovered ? 1.02 : 1.0
                Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
            }
        }
        
        Item { Layout.preferredHeight: themeRef.spacingXxl }
        
        // API status indicators
        Row {
            Layout.alignment: Qt.AlignHCenter
            spacing: themeRef.spacingMd
            
            Repeater {
                model: apiModel.count > 0 ? Math.min(apiModel.count, 4) : 0
                
                Rectangle {
                    width: apiLabel.width + themeRef.spacingLg * 2
                    height: themeRef.spacingXxl - themeRef.spacingXs
                    radius: themeRef.radiusRound
                    color: themeRef.surface
                    border.width: 1
                    border.color: themeRef.border
                    
                    Row {
                        anchors.centerIn: parent
                        spacing: themeRef.spacingSm
                        
                        Rectangle {
                            width: themeRef.spacingSm - themeRef.spacingXxs
                            height: themeRef.spacingSm - themeRef.spacingXxs
                            radius: width / 2
                            color: apiModel.getApi(index).enabled ? themeRef.success : themeRef.textMuted
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        
                        Text {
                            id: apiLabel
                            text: apiModel.getApi(index).name
                            color: themeRef.textSecondary
                            font.pixelSize: themeRef.fontSizeXs
                            font.family: themeRef.fontMono
                        }
                    }
                }
            }
        }
    }
    
    // Stat Card Component
    component StatCard: Rectangle {
        id: statCard
        color: themeRef.surface
        radius: themeRef.radiusMd
        border.width: 1
        border.color: statHover.hovered ? accentColor : themeRef.border
        
        required property QtObject themeRef
        property int value: 0
        property string label: ""
        property string iconSource: ""
        property color accentColor: themeRef.accent
        
        HoverHandler { id: statHover }
        
        Behavior on border.color {
            ColorAnimation { duration: themeRef.animFast }
        }
        
        // Top accent line
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 2
            radius: 1
            
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "transparent" }
                GradientStop { position: 0.5; color: statCard.accentColor }
                GradientStop { position: 1.0; color: "transparent" }
            }
            opacity: statHover.hovered ? 1 : 0.5
            
            Behavior on opacity { NumberAnimation { duration: themeRef.animFast } }
        }
        
        Row {
            anchors.centerIn: parent
            spacing: themeRef.spacingMd
            
            // Icon on the left
            Icon {
                size: themeRef.iconLg
                source: statCard.iconSource
                color: statCard.accentColor
                visible: statCard.iconSource.length > 0
                anchors.verticalCenter: parent.verticalCenter
                opacity: 0.9
            }
            
            // Value and label on the right
            Column {
                spacing: themeRef.spacingXxs
                anchors.verticalCenter: parent.verticalCenter
                
                Text {
                    text: statCard.value.toString()
                    color: statCard.accentColor
                    font.pixelSize: themeRef.fontSizeXxl
                    font.bold: true
                    font.family: themeRef.fontDisplay
                }
                
                Text {
                    text: statCard.label
                    color: themeRef.textSecondary
                    font.pixelSize: themeRef.fontSizeSm
                    font.family: themeRef.fontSecondary
                }
            }
        }
    }
}
