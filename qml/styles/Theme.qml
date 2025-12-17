import QtQuick

QtObject {
    id: theme
    
    // Modern dark theme inspired by Spotify/YouTube Music
    readonly property color background: "#0a0a0a"
    readonly property color backgroundSecondary: "#121212"
    readonly property color backgroundTertiary: "#1a1a1a"
    readonly property color backgroundCard: "#181818"
    readonly property color backgroundHover: "#282828"
    readonly property color backgroundPressed: "#3a3a3a"
    readonly property color backgroundElevated: "#242424"
    
    // Glass effect colors
    readonly property color glass: Qt.rgba(0.1, 0.1, 0.1, 0.8)
    readonly property color glassLight: Qt.rgba(0.15, 0.15, 0.15, 0.9)
    
    // Accent colors - vibrant yellow/gold
    readonly property color accent: "#ffcc00"
    readonly property color accentHover: "#ffd633"
    readonly property color accentPressed: "#e6b800"
    readonly property color accentMuted: Qt.rgba(0.3, 0.24, 0, 0.4)
    readonly property color accentGlow: Qt.rgba(1, 0.8, 0, 0.15)
    
    // Secondary accent - purple/magenta gradient vibes
    readonly property color secondary: "#a855f7"
    readonly property color secondaryHover: "#c084fc"
    readonly property color secondaryMuted: Qt.rgba(0.24, 0.12, 0.36, 0.4)
    
    // Gradient colors
    readonly property color gradientStart: "#ffcc00"
    readonly property color gradientEnd: "#a855f7"
    
    // Text colors
    readonly property color textPrimary: "#ffffff"
    readonly property color textSecondary: "#b3b3b3"
    readonly property color textMuted: "#6a6a6a"
    readonly property color textOnAccent: "#0a0a0a"
    
    // Border and divider
    readonly property color border: "#2a2a2a"
    readonly property color borderLight: "#3a3a3a"
    readonly property color divider: "#1e1e1e"
    
    // Status colors
    readonly property color success: "#22c55e"
    readonly property color warning: "#f59e0b"
    readonly property color error: "#ef4444"
    readonly property color info: "#3b82f6"
    
    // Overlay
    readonly property color overlay: "#000000"
    readonly property real overlayOpacity: 0.85
    
    // Spacing
    readonly property int spacingXs: 4
    readonly property int spacingSm: 8
    readonly property int spacingMd: 12
    readonly property int spacingLg: 16
    readonly property int spacingXl: 24
    readonly property int spacingXxl: 32
    readonly property int spacing3xl: 48
    
    // Border radius
    readonly property int radiusXs: 4
    readonly property int radiusSm: 6
    readonly property int radiusMd: 10
    readonly property int radiusLg: 14
    readonly property int radiusXl: 18
    readonly property int radiusXxl: 24
    readonly property int radiusRound: 999
    
    // Font sizes
    readonly property int fontSizeXs: 10
    readonly property int fontSizeSm: 12
    readonly property int fontSizeMd: 14
    readonly property int fontSizeLg: 16
    readonly property int fontSizeXl: 20
    readonly property int fontSizeXxl: 28
    readonly property int fontSize3xl: 36
    readonly property int fontSizeDisplay: 48
    
    // Font family
    readonly property string fontFamily: "Segoe UI"
    
    // Animation durations
    readonly property int animFast: 120
    readonly property int animNormal: 200
    readonly property int animSlow: 350
    readonly property int animVerySlow: 500
    
    // Easing
    readonly property int easingType: Easing.OutCubic
    
    // Shadows
    readonly property color shadowColor: "#000000"
    readonly property real shadowOpacity: 0.4
    
    // Navigation bar
    readonly property int navBarWidth: 72
    readonly property int navBarWidthExpanded: 220
    
    // Card dimensions
    readonly property int cardMinWidth: 180
    readonly property int cardMaxWidth: 300
    readonly property real cardAspectRatio: 1.0
    readonly property int cardRadius: 12
    
    // Grid settings - image sizes
    readonly property int imageSizeSmall: 140   // ~8-10 per row
    readonly property int imageSizeNormal: 220  // ~5-6 per row
    readonly property int imageSizeLarge: 340   // ~3-4 per row
    
    // Scrollbar
    readonly property int scrollbarWidth: 8
    readonly property color scrollbarTrack: "#1a1a1a"
    readonly property color scrollbarHandle: "#3a3a3a"
    readonly property color scrollbarHandleHover: "#505050"
    
    // Filter panel
    readonly property int filterPanelWidth: 300
    
    // Blur settings
    readonly property int blurRadius: 32
}
