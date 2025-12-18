import QtQuick
import ".."

// Premium Light Theme - Warm cream with gold accents
ThemeColors {
    themeName: "Premium Light"
    themeId: "light"
    isDark: false
    
    // Backgrounds - warm cream/ivory tones
    background: "#faf8f5"
    backgroundSecondary: "#f5f2ed"
    backgroundTertiary: "#efe9e0"
    backgroundCard: "#ffffff"
    backgroundHover: "#f0ebe3"
    backgroundPressed: "#e8e2d8"
    backgroundElevated: "#ffffff"
    
    // Surfaces
    surface: "#ffffff"
    surfaceHover: "#f8f5f0"
    surfaceActive: "#f0ebe3"
    surfaceBorder: "#e5ddd0"
    
    // Glass effects - lighter for light theme
    glass: Qt.rgba(1, 1, 1, 0.85)
    glassLight: Qt.rgba(1, 1, 1, 0.95)
    glassBorder: Qt.rgba(0.83, 0.63, 0.07, 0.2)
    
    // Primary accent - Deeper Gold for contrast
    accent: "#b8890e"
    accentHover: "#d4a012"
    accentPressed: "#9a7008"
    accentMuted: Qt.rgba(0.83, 0.63, 0.07, 0.12)
    accentGlow: Qt.rgba(0.83, 0.63, 0.07, 0.2)
    accentSoft: "#e8b830"
    
    // Secondary - Deeper Blue for contrast
    secondary: "#1a7ab8"
    secondaryHover: "#2d9cdb"
    secondaryPressed: "#145a8a"
    secondaryMuted: Qt.rgba(0.18, 0.61, 0.86, 0.1)
    secondaryGlow: Qt.rgba(0.18, 0.61, 0.86, 0.15)
    
    // Tertiary - Deeper Purple
    tertiary: "#8e44ad"
    tertiaryHover: "#9b59b6"
    tertiaryMuted: Qt.rgba(0.61, 0.35, 0.71, 0.1)
    
    // Ruby - Deeper Red for favorites
    ruby: "#a93226"
    rubyHover: "#c0392b"
    rubyMuted: Qt.rgba(0.75, 0.22, 0.17, 0.1)
    
    // Gradients - adjusted for light theme
    gradientPrimaryStart: "#b8890e"
    gradientPrimaryEnd: "#8a5e00"
    gradientSecondaryStart: "#1a7ab8"
    gradientSecondaryEnd: "#0d3a52"
    gradientAccentStart: "#b8890e"
    gradientAccentEnd: "#8e44ad"
    gradientDarkStart: "#f5f2ed"
    gradientDarkEnd: "#faf8f5"
    
    // Mesh colors - subtler for light theme
    meshColor1: Qt.rgba(0.83, 0.63, 0.07, 0.05)
    meshColor2: Qt.rgba(0.18, 0.61, 0.86, 0.04)
    meshColor3: Qt.rgba(0.61, 0.35, 0.71, 0.03)
    
    // Text - dark text on light background
    textPrimary: "#1a1424"
    textSecondary: "#5a5068"
    textMuted: "#8a8098"
    textDisabled: "#b8b0c0"
    textOnAccent: "#ffffff"
    textOnSecondary: "#ffffff"
    textLink: "#1a7ab8"
    textHighlight: "#b8890e"
    
    // Borders - subtle warm tones
    border: "#e0d8cc"
    borderLight: "#ebe5da"
    borderFocus: "#b8890e"
    divider: "#ebe5da"
    dividerLight: "#f5f0e8"
    
    // Status - slightly muted for light theme
    success: "#1e8449"
    successMuted: Qt.rgba(0.15, 0.68, 0.38, 0.1)
    warning: "#b8890e"
    warningMuted: Qt.rgba(0.83, 0.63, 0.07, 0.1)
    error: "#a93226"
    errorMuted: Qt.rgba(0.75, 0.22, 0.17, 0.1)
    info: "#1a7ab8"
    infoMuted: Qt.rgba(0.18, 0.61, 0.86, 0.1)
    
    // Overlay - darker overlay for light theme
    overlay: "#1a1424"
    overlayOpacity: 0.6
    overlayLight: Qt.rgba(0, 0, 0, 0.4)
    overlayDark: Qt.rgba(0, 0, 0, 0.7)
    
    // Scrollbar - light track, darker handle
    scrollbarTrack: "#f0ebe3"
    scrollbarHandle: "#c8c0b8"
    scrollbarHandleHover: "#a8a098"
    scrollbarHandleActive: "#b8890e"
    
    // Shadows - lighter shadows
    shadowColor: "#1a1424"
    shadowOpacity: 0.15
    shadowAccent: Qt.rgba(0.83, 0.63, 0.07, 0.25)
    shadowSecondary: Qt.rgba(0.18, 0.61, 0.86, 0.2)
    shadowTertiary: Qt.rgba(0.61, 0.35, 0.71, 0.15)
    shadowRuby: Qt.rgba(0.75, 0.22, 0.17, 0.2)
    
    // Particles - subtler for light theme
    particleOpacity: 0.2
    particleColor: "#b8890e"
    particleColorSecondary: "#1a7ab8"
    particleColorTertiary: "#8e44ad"
    
    // Effects
    noiseOpacity: 0.02
    
    // System
    closeButtonHover: "#e81123"
    closeButtonIcon: "#ffffff"
}

