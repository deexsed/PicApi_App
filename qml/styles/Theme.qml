import QtQuick
import "themes"

QtObject {
    id: theme
    
    // ═══════════════════════════════════════════════════════════════════════════
    // THEME SYSTEM v3.0
    // Supports: Dark, Light, and future custom themes
    // Architecture ready for user-created themes (create, edit, save, load, delete)
    // ═══════════════════════════════════════════════════════════════════════════
    
    // ─────────────────────────────────────────────────────────────────────────────
    // THEME MANAGEMENT
    // ─────────────────────────────────────────────────────────────────────────────
    
    // Current theme ID (persisted in settings)
    property string currentThemeId: settingsManager ? settingsManager.theme : "dark"
    
    // Built-in themes
    property var darkTheme: DarkTheme {}
    property var lightTheme: LightTheme {}
    
    // Current active colors (points to active theme)
    property var colors: currentThemeId === "light" ? lightTheme : darkTheme
    
    // Theme metadata
    readonly property string themeName: colors.themeName
    readonly property bool isDark: colors.isDark
    
    // Available built-in themes
    readonly property var availableThemes: [
        { id: "dark", name: "Premium Dark", isDark: true },
        { id: "light", name: "Premium Light", isDark: false }
    ]
    
    // Switch theme function
    function setTheme(themeId) {
        if (themeId === "dark" || themeId === "light") {
            currentThemeId = themeId
            if (settingsManager) {
                settingsManager.theme = themeId
            }
        }
    }
    
    // Toggle between dark and light
    function toggleTheme() {
        setTheme(currentThemeId === "dark" ? "light" : "dark")
    }
    
    // ═══════════════════════════════════════════════════════════════════════════
    // COLOR PROPERTIES (read from current theme)
    // ═══════════════════════════════════════════════════════════════════════════
    
    // Background colors
    readonly property color background: colors.background
    readonly property color backgroundSecondary: colors.backgroundSecondary
    readonly property color backgroundTertiary: colors.backgroundTertiary
    readonly property color backgroundCard: colors.backgroundCard
    readonly property color backgroundHover: colors.backgroundHover
    readonly property color backgroundPressed: colors.backgroundPressed
    readonly property color backgroundElevated: colors.backgroundElevated
    
    // Surface colors
    readonly property color surface: colors.surface
    readonly property color surfaceHover: colors.surfaceHover
    readonly property color surfaceActive: colors.surfaceActive
    readonly property color surfaceBorder: colors.surfaceBorder
    
    // Glass effects
    readonly property color glass: colors.glass
    readonly property color glassLight: colors.glassLight
    readonly property color glassBorder: colors.glassBorder
    
    // Primary accent - Gold
    readonly property color accent: colors.accent
    readonly property color accentHover: colors.accentHover
    readonly property color accentPressed: colors.accentPressed
    readonly property color accentMuted: colors.accentMuted
    readonly property color accentGlow: colors.accentGlow
    readonly property color accentSoft: colors.accentSoft
    
    // Secondary - Blue
    readonly property color secondary: colors.secondary
    readonly property color secondaryHover: colors.secondaryHover
    readonly property color secondaryPressed: colors.secondaryPressed
    readonly property color secondaryMuted: colors.secondaryMuted
    readonly property color secondaryGlow: colors.secondaryGlow
    
    // Tertiary - Purple
    readonly property color tertiary: colors.tertiary
    readonly property color tertiaryHover: colors.tertiaryHover
    readonly property color tertiaryMuted: colors.tertiaryMuted
    
    // Ruby - Red
    readonly property color ruby: colors.ruby
    readonly property color rubyHover: colors.rubyHover
    readonly property color rubyMuted: colors.rubyMuted
    
    // Gradients
    readonly property color gradientPrimaryStart: colors.gradientPrimaryStart
    readonly property color gradientPrimaryEnd: colors.gradientPrimaryEnd
    readonly property color gradientSecondaryStart: colors.gradientSecondaryStart
    readonly property color gradientSecondaryEnd: colors.gradientSecondaryEnd
    readonly property color gradientAccentStart: colors.gradientAccentStart
    readonly property color gradientAccentEnd: colors.gradientAccentEnd
    readonly property color gradientDarkStart: colors.gradientDarkStart
    readonly property color gradientDarkEnd: colors.gradientDarkEnd
    
    // Mesh colors
    readonly property color meshColor1: colors.meshColor1
    readonly property color meshColor2: colors.meshColor2
    readonly property color meshColor3: colors.meshColor3
    
    // Text
    readonly property color textPrimary: colors.textPrimary
    readonly property color textSecondary: colors.textSecondary
    readonly property color textMuted: colors.textMuted
    readonly property color textDisabled: colors.textDisabled
    readonly property color textOnAccent: colors.textOnAccent
    readonly property color textOnSecondary: colors.textOnSecondary
    readonly property color textLink: colors.textLink
    readonly property color textHighlight: colors.textHighlight
    
    // Borders
    readonly property color border: colors.border
    readonly property color borderLight: colors.borderLight
    readonly property color borderFocus: colors.borderFocus
    readonly property color divider: colors.divider
    readonly property color dividerLight: colors.dividerLight
    
    // Status
    readonly property color success: colors.success
    readonly property color successMuted: colors.successMuted
    readonly property color warning: colors.warning
    readonly property color warningMuted: colors.warningMuted
    readonly property color error: colors.error
    readonly property color errorMuted: colors.errorMuted
    readonly property color info: colors.info
    readonly property color infoMuted: colors.infoMuted
    
    // Overlay
    readonly property color overlay: colors.overlay
    readonly property real overlayOpacity: colors.overlayOpacity
    readonly property color overlayLight: colors.overlayLight
    readonly property color overlayDark: colors.overlayDark
    
    // Scrollbar
    readonly property color scrollbarTrack: colors.scrollbarTrack
    readonly property color scrollbarHandle: colors.scrollbarHandle
    readonly property color scrollbarHandleHover: colors.scrollbarHandleHover
    readonly property color scrollbarHandleActive: colors.scrollbarHandleActive
    
    // Shadows
    readonly property color shadowColor: colors.shadowColor
    readonly property real shadowOpacity: colors.shadowOpacity
    readonly property color shadowAccent: colors.shadowAccent
    readonly property color shadowSecondary: colors.shadowSecondary
    readonly property color shadowTertiary: colors.shadowTertiary
    readonly property color shadowRuby: colors.shadowRuby
    
    // Particles
    readonly property real particleOpacity: colors.particleOpacity
    readonly property color particleColor: colors.particleColor
    readonly property color particleColorSecondary: colors.particleColorSecondary
    readonly property color particleColorTertiary: colors.particleColorTertiary
    
    // Effects
    readonly property real noiseOpacity: colors.noiseOpacity
    
    // System
    readonly property color closeButtonHover: colors.closeButtonHover
    readonly property color closeButtonIcon: colors.closeButtonIcon
    
    // ═══════════════════════════════════════════════════════════════════════════
    // CONSTANTS (same for all themes)
    // ═══════════════════════════════════════════════════════════════════════════
    
    // ─────────────────────────────────────────────────────────────────────────────
    // SPACING SYSTEM - 4px base unit
    // ─────────────────────────────────────────────────────────────────────────────
    
    readonly property int spacingUnit: 4
    readonly property int spacingXxs: 2
    readonly property int spacingXs: 4
    readonly property int spacingSm: 8
    readonly property int spacingMd: 12
    readonly property int spacingLg: 16
    readonly property int spacingXl: 24
    readonly property int spacingXxl: 32
    readonly property int spacing3xl: 48
    readonly property int spacing4xl: 64
    readonly property int spacing5xl: 96
    
    // ─────────────────────────────────────────────────────────────────────────────
    // BORDER RADIUS
    // ─────────────────────────────────────────────────────────────────────────────
    
    readonly property int radiusNone: 0
    readonly property int radiusXs: 4
    readonly property int radiusSm: 6
    readonly property int radiusMd: 8
    readonly property int radiusLg: 12
    readonly property int radiusXl: 16
    readonly property int radiusXxl: 20
    readonly property int radius3xl: 24
    readonly property int radiusRound: 9999
    
    // ─────────────────────────────────────────────────────────────────────────────
    // TYPOGRAPHY
    // ─────────────────────────────────────────────────────────────────────────────
    
    readonly property string fontPrimary: "JetBrains Mono, Consolas, SF Mono, monospace"
    readonly property string fontSecondary: "Inter, Segoe UI, sans-serif"
    readonly property string fontDisplay: "Orbitron, JetBrains Mono, monospace"
    readonly property string fontMono: "JetBrains Mono, Consolas, Courier New, monospace"
    readonly property string fontFamily: fontSecondary
    
    readonly property int fontSizeXxs: 10
    readonly property int fontSizeXs: 11
    readonly property int fontSizeSm: 12
    readonly property int fontSizeMd: 14
    readonly property int fontSizeLg: 16
    readonly property int fontSizeXl: 20
    readonly property int fontSizeXxl: 24
    readonly property int fontSize3xl: 30
    readonly property int fontSize4xl: 36
    readonly property int fontSize5xl: 48
    readonly property int fontSizeDisplay: 60
    readonly property int fontSizeHero: 72
    
    readonly property int fontWeightLight: 300
    readonly property int fontWeightNormal: 400
    readonly property int fontWeightMedium: 500
    readonly property int fontWeightSemibold: 600
    readonly property int fontWeightBold: 700
    readonly property int fontWeightExtrabold: 800
    
    readonly property real lineHeightTight: 1.1
    readonly property real lineHeightSnug: 1.25
    readonly property real lineHeightNormal: 1.5
    readonly property real lineHeightRelaxed: 1.625
    readonly property real lineHeightLoose: 2.0
    
    readonly property real trackingTighter: -0.05
    readonly property real trackingTight: -0.025
    readonly property real trackingNormal: 0
    readonly property real trackingWide: 0.025
    readonly property real trackingWider: 0.05
    readonly property real trackingWidest: 0.1
    
    // ─────────────────────────────────────────────────────────────────────────────
    // ANIMATION
    // ─────────────────────────────────────────────────────────────────────────────
    
    readonly property int animInstant: 50
    readonly property int animFast: 100
    readonly property int animNormal: 200
    readonly property int animMedium: 300
    readonly property int animSlow: 400
    readonly property int animVerySlow: 600
    readonly property int animPage: 500
    
    readonly property int easingSmooth: Easing.OutCubic
    readonly property int easingSnap: Easing.OutExpo
    readonly property int easingBounce: Easing.OutBack
    readonly property int easingElastic: Easing.OutElastic
    readonly property int easingLinear: Easing.Linear
    readonly property int easingType: Easing.OutCubic
    
    readonly property real springMass: 1.0
    readonly property real springStiffness: 200
    readonly property real springDamping: 20
    
    readonly property int animAmbientSlow: 12000
    readonly property int animAmbientMedium: 15000
    readonly property int animAmbientFast: 18000
    readonly property int animAmbientVerySlow: 20000
    
    // ─────────────────────────────────────────────────────────────────────────────
    // SHADOW DEFINITIONS
    // ─────────────────────────────────────────────────────────────────────────────
    
    readonly property var shadowSm: ({ blur: 4, spread: 0, x: 0, y: 2, opacity: 0.2 })
    readonly property var shadowMd: ({ blur: 8, spread: -2, x: 0, y: 4, opacity: 0.3 })
    readonly property var shadowLg: ({ blur: 16, spread: -4, x: 0, y: 8, opacity: 0.4 })
    readonly property var shadowXl: ({ blur: 24, spread: -6, x: 0, y: 12, opacity: 0.5 })
    readonly property var shadowGlow: ({ blur: 32, spread: 0, x: 0, y: 0, opacity: 0.4 })
    
    // ─────────────────────────────────────────────────────────────────────────────
    // LAYOUT DIMENSIONS
    // ─────────────────────────────────────────────────────────────────────────────
    
    readonly property int pageMargin: 24
    readonly property int pageMarginSm: 16
    readonly property int contentMaxWidth: 1400
    
    readonly property int navBarWidth: 64
    readonly property int navBarWidthExpanded: 240
    readonly property int navItemHeight: 48
    
    readonly property int headerHeight: 64
    readonly property int titleBarHeight: 32
    readonly property int pageHeaderHeight: 72
    
    readonly property int sidebarWidth: 320
    readonly property int filterPanelWidth: 280
    
    readonly property int cardMinWidth: 160
    readonly property int cardMaxWidth: 320
    readonly property real cardAspectRatio: 1.0
    readonly property int cardRadius: 12
    
    readonly property int imageSizeSmall: 140
    readonly property int imageSizeNormal: 200
    readonly property int imageSizeLarge: 280
    
    readonly property int buttonHeightSm: 32
    readonly property int buttonHeightMd: 40
    readonly property int buttonHeightLg: 48
    readonly property int buttonHeightXl: 56
    
    readonly property int inputHeight: 44
    readonly property int inputHeightSm: 36
    readonly property int inputHeightLg: 52
    
    readonly property int windowWidth: 1400
    readonly property int windowHeight: 900
    readonly property int windowMinWidth: 1000
    readonly property int windowMinHeight: 700
    readonly property int windowControlWidth: 46
    readonly property int resizeHandleSize: 5
    readonly property int resizeCornerSize: 10
    
    readonly property int scrollbarWidth: 6
    readonly property int scrollbarWidthHover: 10
    
    readonly property int blurNone: 0
    readonly property int blurSm: 8
    readonly property int blurMd: 16
    readonly property int blurLg: 24
    readonly property int blurXl: 32
    readonly property int blurRadius: 32
    
    readonly property int zBase: 0
    readonly property int zDropdown: 10
    readonly property int zSticky: 20
    readonly property int zFixed: 30
    readonly property int zModalBackdrop: 40
    readonly property int zModal: 50
    readonly property int zPopover: 60
    readonly property int zTooltip: 70
    readonly property int zNotification: 80
    readonly property int zMax: 100
    
    readonly property int breakpointSm: 640
    readonly property int breakpointMd: 768
    readonly property int breakpointLg: 1024
    readonly property int breakpointXl: 1280
    readonly property int breakpointXxl: 1536
    
    readonly property int iconXs: 12
    readonly property int iconSm: 16
    readonly property int iconMd: 20
    readonly property int iconLg: 24
    readonly property int iconXl: 32
    readonly property int iconXxl: 48
    
    readonly property int particleCount: 50
    readonly property real particleSpeed: 0.5
}
