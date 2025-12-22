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
            layer.enabled: true
            layer.smooth: true
            
            // Primary yellow orb
            Rectangle {
                id: orb1
                width: themeRef.spacing5xl * 5
                height: themeRef.spacing5xl * 5
                x: parent.width * 0.6
                y: -themeRef.spacingXxl * 6
                radius: width / 2
                opacity: themeRef.particleOpacity * 0.2
                
                gradient: Gradient {
                    GradientStop { position: 0.0; color: themeRef.accent }
                    GradientStop { position: 0.6; color: themeRef.gradientPrimaryEnd }
                    GradientStop { position: 1.0; color: themeRef.transparent }
                }
                
                SequentialAnimation on x {
                    loops: Animation.Infinite
                    NumberAnimation { 
                        to: parent.width * 0.65
                        duration: themeRef.animAmbientSlow
                        easing.type: Easing.InOutSine
                    }
                    NumberAnimation { 
                        to: parent.width * 0.6
                        duration: themeRef.animAmbientSlow
                        easing.type: Easing.InOutSine
                    }
                }
            }
            
            // Secondary cyan orb
            Rectangle {
                id: orb2
                width: themeRef.spacing5xl * 4.5
                height: themeRef.spacing5xl * 4.5
                x: -themeRef.spacingXxl * 9
                y: parent.height * 0.5
                radius: width / 2
                opacity: themeRef.particleOpacity * 0.15
                
                gradient: Gradient {
                    GradientStop { position: 0.0; color: themeRef.secondary }
                    GradientStop { position: 0.6; color: themeRef.gradientSecondaryEnd }
                    GradientStop { position: 1.0; color: themeRef.transparent }
                }
                
                SequentialAnimation on x {
                    loops: Animation.Infinite
                    NumberAnimation { 
                        to: -themeRef.spacingXxl * 6
                        duration: themeRef.animAmbientMedium
                        easing.type: Easing.InOutSine
                    }
                    NumberAnimation { 
                        to: -themeRef.spacingXxl * 9
                        duration: themeRef.animAmbientMedium
                        easing.type: Easing.InOutSine
                    }
                }
            }
            
            // Tertiary purple orb
            Rectangle {
                id: orb3
                width: themeRef.spacing5xl * 3.8
                height: themeRef.spacing5xl * 3.8
                x: parent.width * 0.3
                y: parent.height - themeRef.spacingXxl * 9.5
                radius: width / 2
                opacity: themeRef.particleOpacity * 0.1
                
                gradient: Gradient {
                    GradientStop { position: 0.0; color: themeRef.tertiary }
                    GradientStop { position: 1.0; color: themeRef.transparent }
                }
                
                SequentialAnimation on y {
                    loops: Animation.Infinite
                    NumberAnimation { 
                        to: parent.height - themeRef.spacingXxl * 11.5
                        duration: themeRef.animAmbientVerySlow
                        easing.type: Easing.InOutSine
                    }
                    NumberAnimation { 
                        to: parent.height - themeRef.spacingXxl * 9.5
                        duration: themeRef.animAmbientVerySlow
                        easing.type: Easing.InOutSine
                    }
                }
            }
        }
        
        // Grid pattern overlay (tech feel) - optimized rendering
        Canvas {
            id: gridCanvas
            anchors.fill: parent
            opacity: themeRef.noiseOpacity
            renderStrategy: Canvas.Cooperative
            renderTarget: Canvas.FramebufferObject
            
            property bool pendingRepaint: false
            Timer {
                id: repaintDebounce
                interval: themeRef.animNormal + themeRef.animFast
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
            layer.enabled: true
            layer.smooth: true
            
            Repeater {
                model: Math.round((themeRef.particleCount + themeRef.spacingXl) / 2)
                
                Rectangle {
                    property real startX: Math.random() * parent.width
                    property real startY: Math.random() * parent.height
                    property real particleSize: themeRef.spacingXxs + Math.random() * themeRef.spacingXxs
                    property real animDuration: themeRef.animAmbientSlow + Math.random() * themeRef.animAmbientFast
                    
                    x: startX
                    y: startY
                    width: particleSize
                    height: particleSize
                    radius: particleSize / 2
                    color: index % 3 === 0 ? themeRef.particleColor : 
                           index % 3 === 1 ? themeRef.particleColorSecondary : themeRef.particleColorTertiary
                    opacity: themeRef.particleOpacity
                    
                    SequentialAnimation on y {
                        loops: Animation.Infinite
                        NumberAnimation { 
                            to: startY - themeRef.spacingXxl * 4 - Math.random() * themeRef.spacing5xl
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
    Flickable {
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: contentColumn.height + themeRef.spacing5xl * 2
        
        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
            width: themeRef.scrollbarWidth
            contentItem: Rectangle {
                implicitWidth: themeRef.scrollbarWidth
                radius: themeRef.spacingXs
                color: themeRef.scrollbarHandle
            }
        }
        
        Column {
            id: contentColumn
            width: Math.min(parent.width * 0.9, themeRef.contentMaxWidth)
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: themeRef.spacing5xl
            spacing: themeRef.spacingXxl
            
            // Hero section with logo
            Column {
                width: parent.width
                spacing: themeRef.spacingXl
                
                // Logo with glow effect
                Item {
                    width: themeRef.spacing5xl + themeRef.spacingXl
                    height: themeRef.spacing5xl + themeRef.spacingXl
                    anchors.horizontalCenter: parent.horizontalCenter
                    
                    // Outer glow
                    Rectangle {
                        anchors.centerIn: parent
                        width: themeRef.spacing5xl + themeRef.spacing4xl
                        height: themeRef.spacing5xl + themeRef.spacing4xl
                        radius: width / 2
                        color: themeRef.transparent
                        
                        Rectangle {
                            anchors.fill: parent
                            radius: parent.radius
                            gradient: Gradient {
                                GradientStop { position: 0.0; color: themeRef.accentGlow }
                                GradientStop { position: 0.5; color: themeRef.accentMuted }
                                GradientStop { position: 1.0; color: themeRef.transparent }
                            }
                        }
                        
                        SequentialAnimation on scale {
                            loops: Animation.Infinite
                            NumberAnimation { 
                                to: 1.1
                                duration: themeRef.animVerySlow * 5
                                easing.type: Easing.InOutSine
                            }
                            NumberAnimation { 
                                to: 1.0
                                duration: themeRef.animVerySlow * 5
                                easing.type: Easing.InOutSine
                            }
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
                            GradientStop { position: 0.0; color: themeRef.gradientPrimaryStart }
                            GradientStop { position: 1.0; color: themeRef.gradientPrimaryEnd }
                        }
                        
                        // Shadow effect
                        layer.enabled: true
                        layer.effect: MultiEffect {
                            shadowEnabled: true
                            shadowColor: themeRef.shadowAccent
                            shadowBlur: themeRef.shadowGlow.blur * 0.5
                            shadowOpacity: themeRef.shadowGlow.opacity * 0.6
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
                                    GradientStop { position: 0.0; color: themeRef.gradientPrimaryStart }
                                    GradientStop { position: 1.0; color: themeRef.gradientPrimaryEnd }
                                }
                                
                                Text {
                                    anchors.centerIn: parent
                                    text: "P"
                                    color: themeRef.textOnAccent
                                    font.pixelSize: themeRef.fontSize5xl
                                    font.weight: themeRef.fontWeightBold
                                    font.family: themeRef.fontDisplay
                                    font.letterSpacing: themeRef.trackingTighter * 2
                                }
                            }
                        }
                    }
                }
                
                // Title section
                Column {
                    spacing: themeRef.spacingXs
                    anchors.horizontalCenter: parent.horizontalCenter
                    
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: "PICAPI"
                        color: themeRef.textPrimary
                        font.pixelSize: themeRef.fontSize5xl
                        font.weight: themeRef.fontWeightBold
                        font.family: themeRef.fontDisplay
                        font.letterSpacing: themeRef.trackingWide * 8
                    }
                    
                    // Subtitle with tech styling
                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: themeRef.spacingMd
                        
                        Rectangle {
                            width: themeRef.spacingXxl
                            height: themeRef.separatorWidth
                            color: themeRef.accent
                            opacity: themeRef.overlayOpacity * 0.5
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        
                        Text {
                            text: qsTr("IMAGE GALLERY")
                            color: themeRef.accent
                            font.pixelSize: themeRef.fontSizeSm
                            font.family: themeRef.fontMono
                            font.letterSpacing: themeRef.spacingXs
                            opacity: themeRef.opacityHigh
                        }
                        
                        Rectangle {
                            width: themeRef.spacingXxl
                            height: themeRef.separatorWidth
                            color: themeRef.accent
                            opacity: themeRef.overlayOpacity * 0.5
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                }
                
                // Description
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(implicitWidth, parent.width * 0.8)
                    text: qsTr("Discover beautiful anime artwork from multiple sources. Browse, search, and organize your favorite images.")
                    color: themeRef.textSecondary
                    font.pixelSize: themeRef.fontSizeLg
                    font.family: themeRef.fontSecondary
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    lineHeight: themeRef.lineHeightRelaxed
                }
            }
            
            // Stats row with modern cards
            RowLayout {
                width: parent.width
                height: themeRef.spacing5xl + themeRef.spacingXs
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
            
            // Features section
            Column {
                width: parent.width
                spacing: themeRef.spacingLg
                
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Features")
                    color: themeRef.textPrimary
                    font.pixelSize: themeRef.fontSizeXl
                    font.weight: themeRef.fontWeightSemibold
                    font.family: themeRef.fontDisplay
                    font.letterSpacing: themeRef.trackingWide * 2
                }
                
                GridLayout {
                    width: parent.width
                    anchors.horizontalCenter: parent.horizontalCenter
                    columns: 2
                    columnSpacing: themeRef.spacingLg
                    rowSpacing: themeRef.spacingMd
                    
                    FeatureCard {
                        Layout.fillWidth: true
                        themeRef: root.themeRef
                        iconSource: "resources/icons/layout-grid.svg"
                        title: qsTr("Multiple APIs")
                        description: qsTr("Connect to various image sources")
                        accentColor: themeRef.accent
                    }
                    
                    FeatureCard {
                        Layout.fillWidth: true
                        themeRef: root.themeRef
                        iconSource: "resources/icons/search.svg"
                        title: qsTr("Smart Search")
                        description: qsTr("Find images by tags and filters")
                        accentColor: themeRef.secondary
                    }
                    
                    FeatureCard {
                        Layout.fillWidth: true
                        themeRef: root.themeRef
                        iconSource: "resources/icons/star.svg"
                        title: qsTr("Favorites")
                        description: qsTr("Save your favorite images")
                        accentColor: themeRef.ruby
                    }
                    
                    FeatureCard {
                        Layout.fillWidth: true
                        themeRef: root.themeRef
                        iconSource: "resources/icons/clock.svg"
                        title: qsTr("History")
                        description: qsTr("Track your viewing history")
                        accentColor: themeRef.tertiary
                    }
                }
            }
            
            // Action buttons
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: themeRef.spacingLg
                
                // Primary CTA - Explore Gallery
                Rectangle {
                    id: exploreBtn
                    width: exploreRow.width + themeRef.spacing3xl * 2
                    height: themeRef.buttonHeightXl
                    radius: themeRef.radiusLg
                    
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { 
                            position: 0.0
                            color: exploreHover.hovered ? themeRef.accentHover : themeRef.gradientPrimaryStart
                        }
                        GradientStop { 
                            position: 1.0
                            color: exploreHover.hovered ? themeRef.accentHover : themeRef.gradientPrimaryEnd
                        }
                    }
                    
                    // Glow on hover
                    layer.enabled: exploreHover.hovered
                    layer.effect: MultiEffect {
                        shadowEnabled: true
                        shadowColor: themeRef.shadowAccent
                        shadowBlur: themeRef.shadowGlow.blur * 0.6
                        shadowOpacity: themeRef.shadowGlow.opacity * 0.4
                        shadowVerticalOffset: themeRef.shadowSm.y * 2
                    }
                    
                    HoverHandler { id: exploreHover }
                    TapHandler { onTapped: root.exploreClicked() }
                    
                    Row {
                        id: exploreRow
                        anchors.centerIn: parent
                        spacing: themeRef.spacingMd
                        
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
                            font.weight: themeRef.fontWeightSemibold
                            font.family: themeRef.fontSecondary
                            font.letterSpacing: themeRef.trackingWide * 0.5
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        
                        Icon {
                            size: themeRef.iconMd
                            source: "resources/icons/chevron-right.svg"
                            color: themeRef.textOnAccent
                            anchors.verticalCenter: parent.verticalCenter
                            
                            x: exploreHover.hovered ? themeRef.spacingXxs + 1 : 0
                            Behavior on x { 
                                NumberAnimation { 
                                    duration: themeRef.animFast
                                    easing.type: themeRef.easingSmooth
                                }
                            }
                        }
                    }
                    
                    scale: exploreHover.hovered ? 1.02 : 1.0
                    Behavior on scale { 
                        NumberAnimation { 
                            duration: themeRef.animFast
                            easing.type: themeRef.easingSmooth
                        }
                    }
                }
                
                // Secondary CTA - Load Images
                Rectangle {
                    width: loadRow.width + themeRef.spacingXxl * 2
                    height: themeRef.buttonHeightXl
                    radius: themeRef.radiusLg
                    color: loadHover.hovered ? themeRef.surfaceHover : themeRef.surface
                    border.width: themeRef.borderWidthThin
                    border.color: loadHover.hovered ? themeRef.accent : themeRef.border
                    
                    HoverHandler { id: loadHover }
                    TapHandler { onTapped: root.refreshRequested() }
                    
                    Row {
                        id: loadRow
                        anchors.centerIn: parent
                        spacing: themeRef.spacingMd
                        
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
                    Behavior on scale { 
                        NumberAnimation { 
                            duration: themeRef.animFast
                            easing.type: themeRef.easingSmooth
                        }
                    }
                }
            }
            
            // API status indicators
            Column {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: themeRef.spacingMd
                visible: apiModel.count > 0
                
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Connected APIs")
                    color: themeRef.textMuted
                    font.pixelSize: themeRef.fontSizeSm
                    font.family: themeRef.fontMono
                }
                
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: themeRef.spacingMd
                    
                    Repeater {
                        model: apiModel.count > 0 ? Math.min(apiModel.count, 4) : 0
                        
                        Rectangle {
                            width: apiLabel.width + themeRef.spacingLg * 2
                            height: themeRef.spacingXxl - themeRef.spacingXs
                            radius: themeRef.radiusRound
                            color: themeRef.surface
                            border.width: themeRef.borderWidthThin
                            border.color: themeRef.surfaceBorder
                            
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
            
            // Bottom spacing
            Item { height: themeRef.spacing5xl; width: themeRef.separatorWidth }
        }
    }
    
    // Stat Card Component
    component StatCard: Rectangle {
        id: statCard
        color: themeRef.surface
        radius: themeRef.radiusMd
        border.width: themeRef.borderWidthThin
        border.color: statHover.hovered ? accentColor : themeRef.surfaceBorder
        
        required property QtObject themeRef
        property int value: 0
        property string label: ""
        property string iconSource: ""
        property color accentColor: themeRef.accent
        
        HoverHandler { id: statHover }
        
        Behavior on border.color {
            ColorAnimation { 
                duration: themeRef.animFast
                easing.type: themeRef.easingSmooth
            }
        }
        
        // Top accent line
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: themeRef.borderWidthNormal
            radius: themeRef.radiusXs
            
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: themeRef.transparent }
                GradientStop { position: 0.5; color: statCard.accentColor }
                GradientStop { position: 1.0; color: themeRef.transparent }
            }
            opacity: statHover.hovered ? 1 : themeRef.overlayOpacity * 0.5
            
            Behavior on opacity { 
                NumberAnimation { 
                    duration: themeRef.animFast
                    easing.type: themeRef.easingSmooth
                }
            }
        }
        
        Row {
            anchors.centerIn: parent
            spacing: themeRef.spacingMd
            
            Icon {
                size: themeRef.iconLg
                source: statCard.iconSource
                color: statCard.accentColor
                visible: statCard.iconSource.length > 0
                anchors.verticalCenter: parent.verticalCenter
                opacity: themeRef.opacityHigh
            }
            
            Column {
                spacing: themeRef.spacingXxs
                anchors.verticalCenter: parent.verticalCenter
                
                Text {
                    text: statCard.value.toString()
                    color: statCard.accentColor
                    font.pixelSize: themeRef.fontSizeXxl
                    font.weight: themeRef.fontWeightBold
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
    
    // Feature Card Component
    component FeatureCard: Rectangle {
        id: featureCard
        height: featureColumn.height + themeRef.spacingLg * 2
        radius: themeRef.radiusMd
        color: themeRef.surface
        border.width: themeRef.borderWidthThin
        border.color: featureHover.hovered ? accentColor : themeRef.surfaceBorder
        
        required property QtObject themeRef
        property string iconSource: ""
        property string title: ""
        property string description: ""
        property color accentColor: themeRef.accent
        
        HoverHandler { id: featureHover }
        
        Behavior on border.color {
            ColorAnimation { 
                duration: themeRef.animFast
                easing.type: themeRef.easingSmooth
            }
        }
        
        Behavior on scale {
            NumberAnimation { 
                duration: themeRef.animFast
                easing.type: themeRef.easingSmooth
            }
        }
        
        scale: featureHover.hovered ? 1.02 : 1.0
        
        Column {
            id: featureColumn
            anchors.centerIn: parent
            spacing: themeRef.spacingMd
            width: parent.width - themeRef.spacingLg * 2
            
            Icon {
                size: themeRef.iconXl
                source: featureCard.iconSource
                color: featureCard.accentColor
                anchors.horizontalCenter: parent.horizontalCenter
            }
            
            Text {
                text: featureCard.title
                color: themeRef.textPrimary
                font.pixelSize: themeRef.fontSizeMd
                font.weight: themeRef.fontWeightSemibold
                font.family: themeRef.fontSecondary
                anchors.horizontalCenter: parent.horizontalCenter
            }
            
            Text {
                text: featureCard.description
                color: themeRef.textSecondary
                font.pixelSize: themeRef.fontSizeSm
                font.family: themeRef.fontSecondary
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                width: parent.width
            }
        }
    }
}
