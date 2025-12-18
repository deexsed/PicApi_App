import QtQuick

// Base component for theme color sets
// This structure can be serialized to/from JSON for user themes
QtObject {
    id: root
    
    // Theme metadata
    property string themeName: "Unnamed"
    property string themeId: "unnamed"
    property bool isDark: true
    
    // ═══════════════════════════════════════════════════════════════════════════
    // BACKGROUND COLORS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color background: "#06050a"
    property color backgroundSecondary: "#0c0a12"
    property color backgroundTertiary: "#14101c"
    property color backgroundCard: "#1a1424"
    property color backgroundHover: "#221a2e"
    property color backgroundPressed: "#2a2238"
    property color backgroundElevated: "#1e1828"
    
    // ═══════════════════════════════════════════════════════════════════════════
    // SURFACE COLORS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color surface: "#181220"
    property color surfaceHover: "#241c30"
    property color surfaceActive: "#2e243c"
    property color surfaceBorder: "#2a2236"
    
    // ═══════════════════════════════════════════════════════════════════════════
    // GLASS EFFECTS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color glass: Qt.rgba(0.1, 0.06, 0.14, 0.88)
    property color glassLight: Qt.rgba(0.14, 0.1, 0.18, 0.92)
    property color glassBorder: Qt.rgba(1, 0.85, 0.4, 0.1)
    
    // ═══════════════════════════════════════════════════════════════════════════
    // ACCENT COLORS - Primary (Gold)
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color accent: "#d4a012"
    property color accentHover: "#e8b830"
    property color accentPressed: "#b8890e"
    property color accentMuted: Qt.rgba(0.83, 0.63, 0.07, 0.15)
    property color accentGlow: Qt.rgba(0.83, 0.63, 0.07, 0.3)
    property color accentSoft: "#f0c850"
    
    // ═══════════════════════════════════════════════════════════════════════════
    // ACCENT COLORS - Secondary (Blue)
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color secondary: "#2d9cdb"
    property color secondaryHover: "#4db5f0"
    property color secondaryPressed: "#1a7ab8"
    property color secondaryMuted: Qt.rgba(0.18, 0.61, 0.86, 0.15)
    property color secondaryGlow: Qt.rgba(0.18, 0.61, 0.86, 0.25)
    
    // ═══════════════════════════════════════════════════════════════════════════
    // ACCENT COLORS - Tertiary (Purple)
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color tertiary: "#9b59b6"
    property color tertiaryHover: "#b370d0"
    property color tertiaryMuted: Qt.rgba(0.61, 0.35, 0.71, 0.15)
    
    // ═══════════════════════════════════════════════════════════════════════════
    // ACCENT COLORS - Ruby (Red for favorites)
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color ruby: "#c0392b"
    property color rubyHover: "#e74c3c"
    property color rubyMuted: Qt.rgba(0.75, 0.22, 0.17, 0.15)
    
    // ═══════════════════════════════════════════════════════════════════════════
    // GRADIENTS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color gradientPrimaryStart: "#d4a012"
    property color gradientPrimaryEnd: "#a67c00"
    property color gradientSecondaryStart: "#2d9cdb"
    property color gradientSecondaryEnd: "#1a5276"
    property color gradientAccentStart: "#d4a012"
    property color gradientAccentEnd: "#9b59b6"
    property color gradientDarkStart: "#14101c"
    property color gradientDarkEnd: "#06050a"
    
    // Mesh gradient colors
    property color meshColor1: Qt.rgba(0.83, 0.63, 0.07, 0.08)
    property color meshColor2: Qt.rgba(0.18, 0.61, 0.86, 0.06)
    property color meshColor3: Qt.rgba(0.61, 0.35, 0.71, 0.05)
    
    // ═══════════════════════════════════════════════════════════════════════════
    // TEXT COLORS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color textPrimary: "#f5f0e8"
    property color textSecondary: "#a8a0b8"
    property color textMuted: "#685878"
    property color textDisabled: "#484058"
    property color textOnAccent: "#0a0808"
    property color textOnSecondary: "#ffffff"
    property color textLink: "#2d9cdb"
    property color textHighlight: "#d4a012"
    
    // ═══════════════════════════════════════════════════════════════════════════
    // BORDER & DIVIDER
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color border: "#2a2236"
    property color borderLight: "#3a3048"
    property color borderFocus: "#d4a012"
    property color divider: "#1a1424"
    property color dividerLight: "#282030"
    
    // ═══════════════════════════════════════════════════════════════════════════
    // STATUS COLORS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color success: "#27ae60"
    property color successMuted: Qt.rgba(0.15, 0.68, 0.38, 0.15)
    property color warning: "#d4a012"
    property color warningMuted: Qt.rgba(0.83, 0.63, 0.07, 0.15)
    property color error: "#c0392b"
    property color errorMuted: Qt.rgba(0.75, 0.22, 0.17, 0.15)
    property color info: "#2d9cdb"
    property color infoMuted: Qt.rgba(0.18, 0.61, 0.86, 0.15)
    
    // ═══════════════════════════════════════════════════════════════════════════
    // OVERLAY
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color overlay: "#06050a"
    property real overlayOpacity: 0.9
    property color overlayLight: Qt.rgba(0.02, 0.02, 0.04, 0.7)
    property color overlayDark: Qt.rgba(0.02, 0.02, 0.04, 0.95)
    
    // ═══════════════════════════════════════════════════════════════════════════
    // SCROLLBAR
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color scrollbarTrack: "#14101c"
    property color scrollbarHandle: "#3a3048"
    property color scrollbarHandleHover: "#5a4868"
    property color scrollbarHandleActive: "#d4a012"
    
    // ═══════════════════════════════════════════════════════════════════════════
    // SHADOWS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color shadowColor: "#000000"
    property real shadowOpacity: 0.5
    property color shadowAccent: Qt.rgba(0.83, 0.63, 0.07, 0.35)
    property color shadowSecondary: Qt.rgba(0.18, 0.61, 0.86, 0.3)
    property color shadowTertiary: Qt.rgba(0.61, 0.35, 0.71, 0.25)
    property color shadowRuby: Qt.rgba(0.75, 0.22, 0.17, 0.3)
    
    // ═══════════════════════════════════════════════════════════════════════════
    // PARTICLES
    // ═══════════════════════════════════════════════════════════════════════════
    
    property real particleOpacity: 0.3
    property color particleColor: "#d4a012"
    property color particleColorSecondary: "#2d9cdb"
    property color particleColorTertiary: "#9b59b6"
    
    // ═══════════════════════════════════════════════════════════════════════════
    // EFFECTS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property real noiseOpacity: 0.03
    
    // ═══════════════════════════════════════════════════════════════════════════
    // SYSTEM COLORS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color closeButtonHover: "#e81123"
    property color closeButtonIcon: "#ffffff"
    
    // ═══════════════════════════════════════════════════════════════════════════
    // UTILITY: Convert to JSON for saving
    // ═══════════════════════════════════════════════════════════════════════════
    
    function toJson() {
        return {
            "themeName": themeName,
            "themeId": themeId,
            "isDark": isDark,
            "colors": {
                "background": background.toString(),
                "backgroundSecondary": backgroundSecondary.toString(),
                "backgroundTertiary": backgroundTertiary.toString(),
                "backgroundCard": backgroundCard.toString(),
                "backgroundHover": backgroundHover.toString(),
                "backgroundPressed": backgroundPressed.toString(),
                "backgroundElevated": backgroundElevated.toString(),
                "surface": surface.toString(),
                "surfaceHover": surfaceHover.toString(),
                "surfaceActive": surfaceActive.toString(),
                "surfaceBorder": surfaceBorder.toString(),
                "accent": accent.toString(),
                "accentHover": accentHover.toString(),
                "accentPressed": accentPressed.toString(),
                "accentSoft": accentSoft.toString(),
                "secondary": secondary.toString(),
                "secondaryHover": secondaryHover.toString(),
                "secondaryPressed": secondaryPressed.toString(),
                "tertiary": tertiary.toString(),
                "tertiaryHover": tertiaryHover.toString(),
                "ruby": ruby.toString(),
                "rubyHover": rubyHover.toString(),
                "gradientPrimaryStart": gradientPrimaryStart.toString(),
                "gradientPrimaryEnd": gradientPrimaryEnd.toString(),
                "gradientSecondaryStart": gradientSecondaryStart.toString(),
                "gradientSecondaryEnd": gradientSecondaryEnd.toString(),
                "gradientAccentStart": gradientAccentStart.toString(),
                "gradientAccentEnd": gradientAccentEnd.toString(),
                "gradientDarkStart": gradientDarkStart.toString(),
                "gradientDarkEnd": gradientDarkEnd.toString(),
                "textPrimary": textPrimary.toString(),
                "textSecondary": textSecondary.toString(),
                "textMuted": textMuted.toString(),
                "textDisabled": textDisabled.toString(),
                "textOnAccent": textOnAccent.toString(),
                "textOnSecondary": textOnSecondary.toString(),
                "textLink": textLink.toString(),
                "textHighlight": textHighlight.toString(),
                "border": border.toString(),
                "borderLight": borderLight.toString(),
                "borderFocus": borderFocus.toString(),
                "divider": divider.toString(),
                "dividerLight": dividerLight.toString(),
                "success": success.toString(),
                "warning": warning.toString(),
                "error": error.toString(),
                "info": info.toString(),
                "overlay": overlay.toString(),
                "scrollbarTrack": scrollbarTrack.toString(),
                "scrollbarHandle": scrollbarHandle.toString(),
                "scrollbarHandleHover": scrollbarHandleHover.toString(),
                "scrollbarHandleActive": scrollbarHandleActive.toString(),
                "shadowColor": shadowColor.toString(),
                "particleColor": particleColor.toString(),
                "particleColorSecondary": particleColorSecondary.toString(),
                "particleColorTertiary": particleColorTertiary.toString()
            },
            "values": {
                "overlayOpacity": overlayOpacity,
                "shadowOpacity": shadowOpacity,
                "particleOpacity": particleOpacity,
                "noiseOpacity": noiseOpacity
            }
        }
    }
    
    // Load from JSON object
    function fromJson(json) {
        if (json.themeName) themeName = json.themeName
        if (json.themeId) themeId = json.themeId
        if (json.isDark !== undefined) isDark = json.isDark
        
        if (json.colors) {
            var c = json.colors
            if (c.background) background = c.background
            if (c.backgroundSecondary) backgroundSecondary = c.backgroundSecondary
            if (c.backgroundTertiary) backgroundTertiary = c.backgroundTertiary
            if (c.backgroundCard) backgroundCard = c.backgroundCard
            if (c.backgroundHover) backgroundHover = c.backgroundHover
            if (c.backgroundPressed) backgroundPressed = c.backgroundPressed
            if (c.backgroundElevated) backgroundElevated = c.backgroundElevated
            if (c.surface) surface = c.surface
            if (c.surfaceHover) surfaceHover = c.surfaceHover
            if (c.surfaceActive) surfaceActive = c.surfaceActive
            if (c.surfaceBorder) surfaceBorder = c.surfaceBorder
            if (c.accent) accent = c.accent
            if (c.accentHover) accentHover = c.accentHover
            if (c.accentPressed) accentPressed = c.accentPressed
            if (c.accentSoft) accentSoft = c.accentSoft
            if (c.secondary) secondary = c.secondary
            if (c.secondaryHover) secondaryHover = c.secondaryHover
            if (c.secondaryPressed) secondaryPressed = c.secondaryPressed
            if (c.tertiary) tertiary = c.tertiary
            if (c.tertiaryHover) tertiaryHover = c.tertiaryHover
            if (c.ruby) ruby = c.ruby
            if (c.rubyHover) rubyHover = c.rubyHover
            if (c.gradientPrimaryStart) gradientPrimaryStart = c.gradientPrimaryStart
            if (c.gradientPrimaryEnd) gradientPrimaryEnd = c.gradientPrimaryEnd
            if (c.gradientSecondaryStart) gradientSecondaryStart = c.gradientSecondaryStart
            if (c.gradientSecondaryEnd) gradientSecondaryEnd = c.gradientSecondaryEnd
            if (c.gradientAccentStart) gradientAccentStart = c.gradientAccentStart
            if (c.gradientAccentEnd) gradientAccentEnd = c.gradientAccentEnd
            if (c.gradientDarkStart) gradientDarkStart = c.gradientDarkStart
            if (c.gradientDarkEnd) gradientDarkEnd = c.gradientDarkEnd
            if (c.textPrimary) textPrimary = c.textPrimary
            if (c.textSecondary) textSecondary = c.textSecondary
            if (c.textMuted) textMuted = c.textMuted
            if (c.textDisabled) textDisabled = c.textDisabled
            if (c.textOnAccent) textOnAccent = c.textOnAccent
            if (c.textOnSecondary) textOnSecondary = c.textOnSecondary
            if (c.textLink) textLink = c.textLink
            if (c.textHighlight) textHighlight = c.textHighlight
            if (c.border) border = c.border
            if (c.borderLight) borderLight = c.borderLight
            if (c.borderFocus) borderFocus = c.borderFocus
            if (c.divider) divider = c.divider
            if (c.dividerLight) dividerLight = c.dividerLight
            if (c.success) success = c.success
            if (c.warning) warning = c.warning
            if (c.error) error = c.error
            if (c.info) info = c.info
            if (c.overlay) overlay = c.overlay
            if (c.scrollbarTrack) scrollbarTrack = c.scrollbarTrack
            if (c.scrollbarHandle) scrollbarHandle = c.scrollbarHandle
            if (c.scrollbarHandleHover) scrollbarHandleHover = c.scrollbarHandleHover
            if (c.scrollbarHandleActive) scrollbarHandleActive = c.scrollbarHandleActive
            if (c.shadowColor) shadowColor = c.shadowColor
            if (c.particleColor) particleColor = c.particleColor
            if (c.particleColorSecondary) particleColorSecondary = c.particleColorSecondary
            if (c.particleColorTertiary) particleColorTertiary = c.particleColorTertiary
        }
        
        if (json.values) {
            var v = json.values
            if (v.overlayOpacity !== undefined) overlayOpacity = v.overlayOpacity
            if (v.shadowOpacity !== undefined) shadowOpacity = v.shadowOpacity
            if (v.particleOpacity !== undefined) particleOpacity = v.particleOpacity
            if (v.noiseOpacity !== undefined) noiseOpacity = v.noiseOpacity
        }
    }
}

