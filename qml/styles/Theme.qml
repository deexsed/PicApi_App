pragma ComponentBehavior: Bound
import QtQuick

QtObject {
    id: theme

    property bool windowGeometryChanging: false
    readonly property string currentThemeId: settingsManager.theme
    readonly property bool isDark: currentThemeId !== "light"
    readonly property var availableThemes: [{ id: "dark", isDark: true }, { id: "light", isDark: false }]
    readonly property bool systemReducedMotion: settingsManager.systemReducedMotion
    readonly property bool motionEnabled: !settingsManager.reducedMotion && !systemReducedMotion
    readonly property var easeOut: [0.22, 1, 0.36, 1, 1, 1]
    readonly property int transitionDuration: motionEnabled ? 180 : 0

    function setTheme(id: string) {
        if (id === "dark" || id === "light")
            settingsManager.theme = id
    }

    function toggleTheme() {
        setTheme(isDark ? "light" : "dark")
    }

    function pagePadding(width: real): int {
        return width < 500 ? 14 : width < 960 ? 24 : width < 1500 ? 36 : 48
    }

    function headingSize(width: real): int {
        return Math.round(Math.max(29, Math.min(50, 24 + width / 38)))
    }

    function alpha(color: color, opacity: real): color {
        return Qt.rgba(color.r, color.g, color.b, opacity)
    }

    readonly property color background: isDark ? "#131918" : "#f6f5ef"
    readonly property color backgroundSecondary: isDark ? "#18201f" : "#eeeee5"
    readonly property color backgroundTertiary: isDark ? "#0e1413" : "#e7eae0"
    readonly property color backgroundElevated: isDark ? "#212c29" : "#fffefa"
    readonly property color surface: isDark ? "#1c2523" : "#fffefa"
    readonly property color surfaceHover: isDark ? "#26332f" : "#edf2e9"
    readonly property color surfaceActive: isDark ? "#313f3b" : "#dfe9df"
    readonly property color navigationSurface: backgroundSecondary
    readonly property color mediaCanvas: backgroundTertiary

    readonly property color accent: isDark ? "#94e1cc" : "#126758"
    readonly property color accentHover: isDark ? "#b3f0df" : "#0b584a"
    readonly property color accentPressed: isDark ? "#73c5af" : "#0a453b"
    readonly property color accentSoft: accentHover
    readonly property color accentMuted: alpha(accent, 0.12)
    readonly property color secondary: isDark ? "#a2c9ee" : "#286587"
    readonly property color secondaryHover: isDark ? "#b7dcf9" : "#205a7d"
    readonly property color ruby: isDark ? "#f38c9e" : "#a93652"
    readonly property color success: isDark ? "#77d1a1" : "#246946"
    readonly property color warning: isDark ? "#e7bd75" : "#80510d"
    readonly property color error: ruby
    readonly property color errorMuted: alpha(error, 0.12)
    readonly property color info: secondary

    readonly property color textPrimary: isDark ? "#f2f5f1" : "#1b2c27"
    readonly property color textSecondary: isDark ? "#bccac4" : "#465a51"
    readonly property color textMuted: isDark ? "#a5b5ae" : "#52685e"
    readonly property color textOnAccent: isDark ? "#102e27" : "#ffffff"
    readonly property color textLink: accent
    readonly property color border: isDark ? "#35433f" : "#d0d9d0"
    readonly property color borderFocus: accent
    readonly property color surfaceBorder: border
    readonly property color divider: isDark ? "#35433f" : "#d8dfd5"
    readonly property color overlay: isDark ? "#0b100f" : "#142620"
    readonly property color scrollbarHandle: isDark ? "#4e625b" : "#a0b3a6"
    readonly property color scrollbarHandleHover: isDark ? "#627c73" : "#7f9b8c"
    readonly property color closeButtonHover: "#b4233e"
    readonly property color closeButtonIcon: "#ffffff"
    readonly property color transparent: "transparent"

    readonly property string fontPrimary: Qt.platform.os === "windows" ? "Segoe UI"
                                          : Qt.platform.os === "osx" ? "Helvetica Neue" : "sans-serif"
    readonly property string fontFamily: fontPrimary
    readonly property string fontSecondary: fontPrimary
    readonly property string fontDisplay: fontPrimary
    readonly property string fontMono: Qt.platform.os === "windows" ? "Consolas"
                                       : Qt.platform.os === "osx" ? "Menlo" : "monospace"
    readonly property int fontSizeXs: 11
    readonly property int fontSizeSm: 12
    readonly property int fontSizeMd: 14
    readonly property int fontSizeLg: 16
    readonly property real letterSpacingTight: 0.5

    readonly property int spacingXxs: 2
    readonly property int spacingXs: 4
    readonly property int spacingSm: 8
    readonly property int spacingMd: 12
    readonly property int spacingLg: 16
    readonly property int spacingXl: 24
    readonly property int radiusSm: 6
    readonly property int radiusMd: 8
    readonly property int radiusLg: 12
    readonly property int radiusXl: 16
    readonly property int iconSm: 16
    readonly property int buttonIconSizeSm: 32
    readonly property int buttonIconSize: 36
    readonly property int inputHeightSm: 36
    readonly property int inputHeight: 44
    readonly property int inputHeightXl: 80
    readonly property int borderWidthThin: 1
    readonly property int separatorWidth: 1
    readonly property real opacityDisabled: 0.5

    readonly property int imageSizeSmall: 140
    readonly property int imageSizeNormal: 200
    readonly property int imageSizeLarge: 280
    readonly property int navBottomBreakpoint: 720
    readonly property int navExpandedBreakpoint: 1000
    readonly property int windowWidth: 1400
    readonly property int windowHeight: 900
    readonly property int windowMinWidth: 320
    readonly property int windowMinHeight: 400
    readonly property int windowControlWidth: 46
    readonly property int resizeHandleSize: 5
    readonly property int zNotification: 80
}
