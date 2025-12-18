import QtQuick
import ".."

// Premium Dark Theme - Deep Gold, Royal Purple, Sapphire Blue, Ruby Red
ThemeColors {
    themeName: "Premium Dark"
    themeId: "dark"
    isDark: true
    
    // Backgrounds - deep blacks with purple undertones
    background: "#06050a"
    backgroundSecondary: "#0c0a12"
    backgroundTertiary: "#14101c"
    backgroundCard: "#1a1424"
    backgroundHover: "#221a2e"
    backgroundPressed: "#2a2238"
    backgroundElevated: "#1e1828"
    
    // Surfaces
    surface: "#181220"
    surfaceHover: "#241c30"
    surfaceActive: "#2e243c"
    surfaceBorder: "#2a2236"
    
    // Glass effects
    glass: Qt.rgba(0.1, 0.06, 0.14, 0.88)
    glassLight: Qt.rgba(0.14, 0.1, 0.18, 0.92)
    glassBorder: Qt.rgba(1, 0.85, 0.4, 0.1)
    
    // Primary accent - Deep Gold
    accent: "#d4a012"
    accentHover: "#e8b830"
    accentPressed: "#b8890e"
    accentMuted: Qt.rgba(0.83, 0.63, 0.07, 0.15)
    accentGlow: Qt.rgba(0.83, 0.63, 0.07, 0.3)
    accentSoft: "#f0c850"
    
    // Secondary - Sapphire Blue
    secondary: "#2d9cdb"
    secondaryHover: "#4db5f0"
    secondaryPressed: "#1a7ab8"
    secondaryMuted: Qt.rgba(0.18, 0.61, 0.86, 0.15)
    secondaryGlow: Qt.rgba(0.18, 0.61, 0.86, 0.25)
    
    // Tertiary - Royal Purple
    tertiary: "#9b59b6"
    tertiaryHover: "#b370d0"
    tertiaryMuted: Qt.rgba(0.61, 0.35, 0.71, 0.15)
    
    // Ruby - Red for favorites
    ruby: "#c0392b"
    rubyHover: "#e74c3c"
    rubyMuted: Qt.rgba(0.75, 0.22, 0.17, 0.15)
    
    // Gradients
    gradientPrimaryStart: "#d4a012"
    gradientPrimaryEnd: "#a67c00"
    gradientSecondaryStart: "#2d9cdb"
    gradientSecondaryEnd: "#1a5276"
    gradientAccentStart: "#d4a012"
    gradientAccentEnd: "#9b59b6"
    gradientDarkStart: "#14101c"
    gradientDarkEnd: "#06050a"
    
    // Mesh colors
    meshColor1: Qt.rgba(0.83, 0.63, 0.07, 0.08)
    meshColor2: Qt.rgba(0.18, 0.61, 0.86, 0.06)
    meshColor3: Qt.rgba(0.61, 0.35, 0.71, 0.05)
    
    // Text
    textPrimary: "#f5f0e8"
    textSecondary: "#a8a0b8"
    textMuted: "#685878"
    textDisabled: "#484058"
    textOnAccent: "#0a0808"
    textOnSecondary: "#ffffff"
    textLink: "#2d9cdb"
    textHighlight: "#d4a012"
    
    // Borders
    border: "#2a2236"
    borderLight: "#3a3048"
    borderFocus: "#d4a012"
    divider: "#1a1424"
    dividerLight: "#282030"
    
    // Status
    success: "#27ae60"
    successMuted: Qt.rgba(0.15, 0.68, 0.38, 0.15)
    warning: "#d4a012"
    warningMuted: Qt.rgba(0.83, 0.63, 0.07, 0.15)
    error: "#c0392b"
    errorMuted: Qt.rgba(0.75, 0.22, 0.17, 0.15)
    info: "#2d9cdb"
    infoMuted: Qt.rgba(0.18, 0.61, 0.86, 0.15)
    
    // Overlay
    overlay: "#06050a"
    overlayOpacity: 0.9
    overlayLight: Qt.rgba(0.02, 0.02, 0.04, 0.7)
    overlayDark: Qt.rgba(0.02, 0.02, 0.04, 0.95)
    
    // Scrollbar
    scrollbarTrack: "#14101c"
    scrollbarHandle: "#3a3048"
    scrollbarHandleHover: "#5a4868"
    scrollbarHandleActive: "#d4a012"
    
    // Shadows
    shadowColor: "#000000"
    shadowOpacity: 0.5
    shadowAccent: Qt.rgba(0.83, 0.63, 0.07, 0.35)
    shadowSecondary: Qt.rgba(0.18, 0.61, 0.86, 0.3)
    shadowTertiary: Qt.rgba(0.61, 0.35, 0.71, 0.25)
    shadowRuby: Qt.rgba(0.75, 0.22, 0.17, 0.3)
    
    // Particles
    particleOpacity: 0.3
    particleColor: "#d4a012"
    particleColorSecondary: "#2d9cdb"
    particleColorTertiary: "#9b59b6"
    
    // Effects
    noiseOpacity: 0.03
    
    // System
    closeButtonHover: "#e81123"
    closeButtonIcon: "#ffffff"
}

