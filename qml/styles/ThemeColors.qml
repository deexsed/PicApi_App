import QtQuick

// Base component for theme color sets
// This structure can be serialized to/from JSON for user themes
QtObject {
    function alpha(color: color, opacity: real): color {
        return Qt.rgba(color.r, color.g, color.b, opacity)
    }
    
    // Theme metadata
    property string themeName: "Unnamed"
    property string themeId: "unnamed"
    property bool isDark: true
    
    // ═══════════════════════════════════════════════════════════════════════════
    // BACKGROUND COLORS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color background: "#17191e"
    property color backgroundSecondary: "#1b1e24"
    property color backgroundTertiary: "#14161b"
    property color backgroundCard: "#20232a"
    property color backgroundHover: "#252931"
    property color backgroundPressed: "#2e333d"
    property color backgroundElevated: "#242830"
    
    // ═══════════════════════════════════════════════════════════════════════════
    // SURFACE COLORS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color surface: "#20232a"
    property color surfaceHover: "#2b3039"
    property color surfaceActive: "#343a45"
    property color surfaceBorder: "#343944"
    
    // ═══════════════════════════════════════════════════════════════════════════
    // GLASS EFFECTS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color glass: surface
    property color glassLight: backgroundElevated
    property color glassBorder: border
    
    // ═══════════════════════════════════════════════════════════════════════════
    // ACCENT COLORS - Primary
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color accent: "#a9baff"
    property color accentHover: "#c0cdff"
    property color accentPressed: "#90a5f7"
    property color accentMuted: alpha(accent, 0.12)
    property color accentGlow: alpha(accent, 0.16)
    property color accentSoft: accentHover
    
    // ═══════════════════════════════════════════════════════════════════════════
    // ACCENT COLORS - Secondary
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color secondary: "#84c4f3"
    property color secondaryHover: "#a2d4f7"
    property color secondaryPressed: "#68addd"
    property color secondaryMuted: alpha(secondary, 0.12)
    property color secondaryGlow: alpha(secondary, 0.15)
    
    // ═══════════════════════════════════════════════════════════════════════════
    // ACCENT COLORS - Tertiary
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color tertiary: "#bca9ee"
    property color tertiaryHover: "#d0befa"
    property color tertiaryMuted: alpha(tertiary, 0.12)
    
    // ═══════════════════════════════════════════════════════════════════════════
    // ACCENT COLORS - Favorites
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color ruby: "#f38c9e"
    property color rubyHover: "#ffa5b3"
    property color rubyMuted: alpha(ruby, 0.12)
    
    // ═══════════════════════════════════════════════════════════════════════════
    // GRADIENTS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color gradientPrimaryStart: accent
    property color gradientPrimaryEnd: accentPressed
    property color gradientSecondaryStart: secondary
    property color gradientSecondaryEnd: secondaryPressed
    property color gradientAccentStart: accent
    property color gradientAccentEnd: secondary
    property color gradientDarkStart: backgroundSecondary
    property color gradientDarkEnd: background
    
    // Mesh gradient colors
    property color meshColor1: alpha(accent, 0.03)
    property color meshColor2: alpha(secondary, 0.02)
    property color meshColor3: alpha(tertiary, 0.02)
    
    // ═══════════════════════════════════════════════════════════════════════════
    // TEXT COLORS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color textPrimary: "#f1f3f8"
    property color textSecondary: "#b7becb"
    property color textMuted: "#9da6b7"
    property color textDisabled: "#777f8f"
    property color textOnAccent: "#141e3f"
    property color textOnSecondary: "#142430"
    property color textLink: accent
    property color textHighlight: accent
    
    // ═══════════════════════════════════════════════════════════════════════════
    // BORDER & DIVIDER
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color border: "#343944"
    property color borderLight: "#414855"
    property color borderFocus: accent
    property color divider: "#343944"
    property color dividerLight: "#2d323b"
    
    // ═══════════════════════════════════════════════════════════════════════════
    // STATUS COLORS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color success: "#77d1a1"
    property color successMuted: alpha(success, 0.12)
    property color warning: "#e7bd75"
    property color warningMuted: alpha(warning, 0.12)
    property color error: "#f38c9e"
    property color errorMuted: alpha(error, 0.12)
    property color info: secondary
    property color infoMuted: secondaryMuted
    
    // ═══════════════════════════════════════════════════════════════════════════
    // OVERLAY
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color overlay: "#0d0f13"
    property real overlayOpacity: 0.72
    property color overlayLight: alpha(overlay, 0.40)
    property color overlayDark: alpha(overlay, 0.84)
    
    // ═══════════════════════════════════════════════════════════════════════════
    // SCROLLBAR
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color scrollbarTrack: backgroundSecondary
    property color scrollbarHandle: "#4c5564"
    property color scrollbarHandleHover: "#657183"
    property color scrollbarHandleActive: accent
    
    // ═══════════════════════════════════════════════════════════════════════════
    // SHADOWS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color shadowColor: "#101522"
    property real shadowOpacity: 0.34
    property color shadowAccent: alpha(accent, 0.15)
    property color shadowSecondary: alpha(secondary, 0.12)
    property color shadowTertiary: alpha(tertiary, 0.12)
    property color shadowRuby: alpha(ruby, 0.12)
    
    // ═══════════════════════════════════════════════════════════════════════════
    // PARTICLES
    // ═══════════════════════════════════════════════════════════════════════════
    
    property real particleOpacity: 0.10
    property color particleColor: accent
    property color particleColorSecondary: secondary
    property color particleColorTertiary: tertiary
    
    // ═══════════════════════════════════════════════════════════════════════════
    // EFFECTS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property real noiseOpacity: 0
    
    // ═══════════════════════════════════════════════════════════════════════════
    // SYSTEM COLORS
    // ═══════════════════════════════════════════════════════════════════════════
    
    property color closeButtonHover: "#b4233e"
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

