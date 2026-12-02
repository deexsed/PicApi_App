pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components" as Components
import "../styles" as Styles

Item {
    id: root

    required property Styles.Theme themeRef
    required property int imageCount
    required property int favoriteCount
    required property int tagCount
    required property bool loadingImages
    required property var sourcesModel

    signal exploreClicked()
    signal refreshRequested()
    signal sourcesClicked()

    readonly property bool stacked: width < 760
    readonly property bool narrow: width < 480
    readonly property bool shortPortrait: narrow && height < 560
    readonly property int gutter: narrow ? 16 : stacked ? 24 : 44
    property bool motionPaused: false

    Rectangle {
        anchors.fill: parent
        color: root.themeRef.background
    }

    Flickable {
        id: viewport
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: content.y + content.height + root.gutter
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

        ColumnLayout {
            id: content
            width: Math.max(0, Math.min(1440, viewport.width - 2 * root.gutter))
            x: (viewport.width - width) / 2
            y: root.gutter
            spacing: root.narrow ? 20 : 26

            Rectangle {
                id: hero
                readonly property int inset: root.narrow ? 22 : root.stacked ? 30 : Math.round(Math.min(66, width * 0.056))
                readonly property int artHeight: !artwork.available ? inset : root.shortPortrait
                                                 ? Math.round(Math.max(84, Math.min(136, viewport.height * 0.31)))
                                                 : root.narrow ? 194 : 245
                readonly property bool artVisible: root.visible && Window.window
                                                   && Window.window.visibility !== Window.Minimized
                                                   && y + artwork.height > viewport.contentY - content.y

                Layout.fillWidth: true
                implicitHeight: root.stacked
                                ? artHeight + copy.implicitHeight + inset
                                : Math.max(Math.min(535, width * 0.47), copy.implicitHeight + 2 * inset)
                radius: 22
                gradient: Gradient {
                    orientation: root.stacked ? Gradient.Vertical : Gradient.Horizontal
                    GradientStop { position: 0.0; color: root.stacked && !artwork.visible ? root.themeRef.heroTint : root.themeRef.heroBackground }
                    GradientStop { position: 0.5; color: root.themeRef.heroBackground }
                    GradientStop { position: 1.0; color: !root.stacked && !artwork.visible ? root.themeRef.heroTint : root.themeRef.heroBackground }
                }

                ShaderEffect {
                    id: artwork
                    width: parent.width
                    height: root.stacked ? hero.artHeight + 40 : parent.height
                    readonly property bool available: GraphicsInfo.api !== GraphicsInfo.Software
                                                      && status !== ShaderEffect.Error
                    visible: available
                    fragmentShader: "qrc:/shaders/welcome.frag.qsb"

                    property real phase: 0
                    readonly property real compact: root.stacked ? 1 : 0
                    readonly property size viewport: Qt.size(width, height)
                    readonly property color backgroundColor: root.themeRef.heroBackground
                    readonly property color glowColor: root.themeRef.heroTint
                    readonly property real lightMode: root.themeRef.isDark ? 0 : 1

                    NumberAnimation on phase {
                        from: 0
                        to: 2 * Math.PI
                        duration: 22000
                        loops: Animation.Infinite
                        running: artwork.available
                        paused: running && (root.motionPaused || !hero.artVisible || !hero.Window.window.active)
                    }
                }

                ColumnLayout {
                    id: copy
                    x: hero.inset
                    y: root.stacked ? hero.artHeight : (parent.height - height) / 2
                    width: root.stacked ? parent.width - 2 * x : Math.min(560, parent.width * 0.53 - x)
                    height: implicitHeight
                    spacing: root.shortPortrait ? 8 : root.narrow ? 12 : 16

                    Label {
                        readonly property int titlePixelSize: root.shortPortrait ? 34 : root.narrow ? 42 : root.stacked ? 54
                                                               : Math.round(Math.min(88, copy.width * 0.155))
                        Layout.fillWidth: true
                        text: qsTr("Images\nin focus.")
                        color: root.themeRef.textPrimary
                        font.weight: Font.DemiBold
                        font.letterSpacing: -titlePixelSize * 0.04
                        font.pixelSize: titlePixelSize
                        lineHeight: 0.92
                        wrapMode: Text.Wrap
                    }

                    Label {
                        Layout.fillWidth: true
                        Layout.maximumWidth: 380
                        text: qsTr("Browse images from different sources, find them by tag, and save your favorites.")
                        color: root.themeRef.textSecondary
                        font.pixelSize: root.narrow ? 15 : 17
                        lineHeight: 1.24
                        wrapMode: Text.Wrap
                    }

                    GridLayout {
                        id: actions
                        readonly property bool vertical: copy.width < 350
                        Layout.fillWidth: vertical
                        Layout.topMargin: 5
                        columns: vertical ? 1 : 2
                        columnSpacing: 10
                        rowSpacing: 8

                        HeroButton {
                            Layout.fillWidth: actions.vertical
                            primary: true
                            text: qsTr("Explore Gallery")
                            iconName: "chevron-right"
                            onClicked: root.exploreClicked()
                        }

                        HeroButton {
                            Layout.fillWidth: actions.vertical
                            text: qsTr("Load Images")
                            iconName: "refresh"
                            onClicked: root.refreshRequested()
                        }
                    }
                }

                HeroButton {
                    anchors.top: parent.top
                    anchors.right: parent.right
                    anchors.margins: 12
                    visible: artwork.visible
                    iconOnly: true
                    text: root.motionPaused ? qsTr("Play animation") : qsTr("Pause animation")
                    iconName: root.motionPaused ? "play" : "pause"
                    onClicked: root.motionPaused = !root.motionPaused
                }

                Rectangle {
                    anchors.fill: parent
                    radius: hero.radius
                    color: "transparent"
                    border.color: root.themeRef.border
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: root.narrow ? 8 : 14

                Metric { number: root.imageCount; label: qsTr("Images"); iconName: "file-image" }
                Metric { number: root.favoriteCount; label: qsTr("Favorites"); iconName: "star" }
                Metric { number: root.tagCount; label: qsTr("Tags"); iconName: "tag" }
            }

            ColumnLayout {
                Layout.fillWidth: true
                visible: apiRepeater.count > 0
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Image sources")
                        color: root.themeRef.textPrimary
                        font.pixelSize: root.narrow ? 16 : 19
                        font.weight: Font.DemiBold
                        wrapMode: Text.Wrap
                    }

                    Button {
                        id: manageSources
                        text: qsTr("Manage sources")
                        implicitHeight: 44
                        onClicked: root.sourcesClicked()

                        contentItem: Label {
                            text: manageSources.text
                            color: root.themeRef.textSecondary
                            font.pixelSize: 13
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }

                        background: Rectangle {
                            radius: 8
                            color: manageSources.down || manageSources.hovered
                                   ? root.themeRef.surfaceHover : "transparent"
                            border.width: manageSources.visualFocus ? 2 : 0
                            border.color: root.themeRef.textPrimary
                        }
                    }
                }

                Flow {
                    id: sources
                    Layout.fillWidth: true
                    spacing: 8

                    Repeater {
                        id: apiRepeater
                        model: root.sourcesModel

                        delegate: Rectangle {
                            id: sourceChip
                            required property var model
                            readonly property bool sourceEnabled: model.enabled
                            width: Math.min(sources.width, sourceName.implicitWidth + 38)
                            height: 34
                            radius: 8
                            color: root.themeRef.surface
                            border.color: root.themeRef.border
                            Accessible.role: Accessible.StaticText
                            Accessible.name: sourceEnabled ? sourceName.text
                                             : qsTr("%1 (disabled)").arg(sourceName.text)

                            Rectangle {
                                x: 12
                                anchors.verticalCenter: parent.verticalCenter
                                width: 6
                                height: 6
                                radius: 3
                                color: sourceChip.sourceEnabled ? root.themeRef.success : "transparent"
                                border.color: sourceChip.sourceEnabled ? root.themeRef.success : root.themeRef.textMuted
                            }

                            Label {
                                id: sourceName
                                x: 24
                                width: Math.max(0, parent.width - x - 12)
                                anchors.verticalCenter: parent.verticalCenter
                                text: sourceChip.model.name
                                color: sourceChip.sourceEnabled ? root.themeRef.textPrimary : root.themeRef.textSecondary
                                font.pixelSize: 13
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }
    }

    component HeroButton: Button {
        id: action
        property bool primary: false
        property bool iconOnly: false
        required property string iconName
        readonly property color foreground: primary ? root.themeRef.textOnAccent : root.themeRef.textPrimary

        implicitWidth: iconOnly ? 44 : contentItem.implicitWidth + 36
        implicitHeight: iconOnly ? 44 : 50
        opacity: enabled ? 1 : 0.62
        padding: iconOnly ? 8 : 14
        ToolTip.visible: iconOnly && (hovered || visualFocus)
        ToolTip.text: text

        contentItem: Item {
            implicitWidth: buttonContent.implicitWidth
            implicitHeight: buttonContent.implicitHeight

            RowLayout {
                id: buttonContent
                anchors.centerIn: parent
                width: Math.min(implicitWidth, parent.width)
                spacing: 8

                Label {
                    visible: !action.iconOnly
                    text: action.text
                    color: action.foreground
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    Layout.maximumWidth: Math.max(0, action.availableWidth - 26)
                }

                Components.Icon {
                    source: "resources/icons/" + action.iconName + ".svg"
                    color: action.foreground
                    size: 16
                }
            }
        }

        background: Rectangle {
            radius: 11
            color: action.primary
                   ? action.down ? root.themeRef.accentPressed : action.hovered ? root.themeRef.accentHover : root.themeRef.accent
                   : action.down ? root.themeRef.surfaceActive : action.hovered ? root.themeRef.surfaceHover : root.themeRef.surface
            border.width: action.visualFocus ? 2 : 1
            border.color: action.visualFocus ? root.themeRef.borderFocus : action.primary ? "transparent" : root.themeRef.border
        }
    }

    component Metric: Rectangle {
        id: metric
        required property int number
        required property string label
        required property string iconName

        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredWidth: 1
        implicitHeight: Math.max(root.narrow ? 100 : 104, metricContent.implicitHeight + 24)
        color: root.themeRef.surface
        border.color: root.themeRef.border
        radius: 14

        GridLayout {
            id: metricContent
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: root.narrow ? 8 : 18
            anchors.rightMargin: anchors.leftMargin
            columns: root.narrow ? 1 : 2
            columnSpacing: 12
            rowSpacing: 3

            Components.Icon {
                size: root.narrow ? 15 : 20
                color: root.themeRef.accent
                source: "resources/icons/" + metric.iconName + ".svg"
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1

                Label {
                    Layout.fillWidth: true
                    text: Number(metric.number).toLocaleString(Qt.locale(), "f", 0)
                    color: root.themeRef.textPrimary
                    font.pixelSize: root.narrow ? 22 : 30
                    font.weight: Font.DemiBold
                    wrapMode: Text.WrapAnywhere
                }

                Label {
                    Layout.fillWidth: true
                    text: metric.label
                    color: root.themeRef.textSecondary
                    font.pixelSize: root.width < 350 ? 11 : root.narrow ? 12 : 14
                    wrapMode: Text.Wrap
                }
            }
        }
    }
}
