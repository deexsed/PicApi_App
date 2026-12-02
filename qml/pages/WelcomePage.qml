pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import "../components"
import "../styles"

Item {
    id: root

    required property Theme themeRef
    required property int imageCount
    required property int favoriteCount
    required property int tagCount
    required property int enabledSourceCount
    required property bool animateArtwork
    required property bool loadingImages
    required property var sourcesModel

    signal exploreClicked()
    signal refreshRequested()
    signal sourcesClicked()
    signal sourceClicked(string id)
    signal favoritesClicked()

    readonly property int gutter: themeRef.pagePadding(width)
    readonly property bool compact: width < 770
    readonly property bool prioritizeActions: compact && height < 640

    Flickable {
        id: viewport
        anchors.fill: parent
        contentWidth: width
        contentHeight: stack.height + 2 * root.gutter
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: stack
            width: Math.min(1380, Math.max(0, viewport.width - 2 * root.gutter))
            x: Math.round((viewport.width - width) / 2)
            y: root.gutter
            spacing: root.compact ? 20 : 30

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: hero.implicitHeight + 2 * inset
                readonly property int inset: root.width < 480 ? 13 : root.compact ? 19 : 30
                radius: root.themeRef.radiusXl
                color: root.themeRef.surface
                border.color: root.themeRef.border

                GridLayout {
                    id: hero
                    x: parent.inset
                    y: parent.inset
                    width: Math.max(0, parent.width - 2 * parent.inset)
                    columns: root.compact ? 1 : 2
                    columnSpacing: Math.max(20, root.gutter)
                    rowSpacing: 20

                    Item {
                        id: photograph
                        Layout.row: root.prioritizeActions ? 1 : 0
                        Layout.column: root.compact ? 0 : 1
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.preferredWidth: root.compact ? 1 : hero.width * 0.58
                        Layout.preferredHeight: root.compact ? Math.round(Math.min(width * 0.54, 250))
                                                            : Math.round(Math.min(510, Math.max(340, width * 0.78)))
                        clip: true
                        readonly property real contentTop: stack.y + hero.parent.y + hero.y + y

                        Rectangle { anchors.fill: parent; color: root.themeRef.mediaCanvas }

                        Image {
                            id: artwork
                            anchors.fill: parent
                            fillMode: Image.PreserveAspectCrop
                            source: "qrc:/qt/qml/picapiApp/resources/welcome-coast.jpg"
                            asynchronous: true
                            readonly property bool shouldPlay: root.animateArtwork && root.themeRef.motionEnabled
                                 && photograph.visible && photograph.Window.window?.active
                                 && viewport.contentY < photograph.contentTop + photograph.height
                                 && viewport.contentY + viewport.height > photograph.contentTop

                            onStatusChanged: {
                                if (status === Image.Ready && root.visible && root.themeRef.motionEnabled)
                                    reveal.start()
                            }

                            OpacityAnimator {
                                id: reveal
                                target: artwork
                                from: 0
                                to: 1
                                duration: root.themeRef.transitionDuration
                                easing.type: Easing.OutCubic
                            }

                            SequentialAnimation {
                                id: drift
                                running: artwork.shouldPlay
                                loops: Animation.Infinite
                                ScaleAnimator { target: artwork; from: 1; to: 1.07; duration: 9000; easing.type: Easing.InOutSine }
                                ScaleAnimator { target: artwork; from: 1.07; to: 1; duration: 9000; easing.type: Easing.InOutSine }
                                onRunningChanged: {
                                    if (running)
                                        paused = root.themeRef.windowGeometryChanging
                                    else
                                        artwork.scale = 1
                                }
                            }

                            Connections {
                                target: root.themeRef
                                function onWindowGeometryChangingChanged() {
                                    if (drift.running)
                                        drift.paused = root.themeRef.windowGeometryChanging
                                }
                            }
                        }

                        MediaCorners {
                            anchors.fill: parent
                            surround: root.themeRef.surface
                            cornerRadius: root.themeRef.radiusLg
                        }
                    }

                    ColumnLayout {
                        id: intro
                        Layout.row: root.compact && !root.prioritizeActions ? 1 : 0
                        Layout.column: 0
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.preferredWidth: root.compact ? 1 : hero.width * 0.42
                        Layout.alignment: Qt.AlignVCenter
                        spacing: root.prioritizeActions ? 8 : root.compact ? 11 : 17

                        Label {
                            readonly property int titleSize: root.prioritizeActions
                                ? Math.round(Math.max(30, Math.min(42, intro.width * 0.145)))
                                : Math.round(Math.max(34, Math.min(68, intro.width * 0.18)))
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            text: qsTr("Images\nin focus.")
                            color: root.themeRef.textPrimary
                            font.family: root.themeRef.fontDisplay
                            font.weight: Font.DemiBold
                            font.pixelSize: titleSize
                            font.letterSpacing: -titleSize * 0.045
                            lineHeight: 0.92
                            wrapMode: Text.Wrap
                            Accessible.role: Accessible.Heading
                        }

                        Label {
                            Layout.fillWidth: true
                            Layout.maximumWidth: 370
                            Layout.minimumWidth: 0
                            text: qsTr("Browse images from different sources, find them by tag, and save your favorites.")
                            color: root.themeRef.textSecondary
                            font.pixelSize: root.compact ? 14 : 16
                            lineHeight: 1.14
                            wrapMode: Text.Wrap
                        }

                        Flow {
                            Layout.fillWidth: true
                            Layout.topMargin: 3
                            spacing: 7

                            AppButton {
                                themeRef: root.themeRef
                                text: qsTr("Explore Gallery")
                                iconName: "layout-grid"
                                primary: true
                                onClicked: root.exploreClicked()
                            }

                            AppButton {
                                themeRef: root.themeRef
                                text: root.loadingImages ? qsTr("Loading...") : qsTr("Load Images")
                                iconName: "refresh"
                                enabled: !root.loadingImages
                                onClicked: root.refreshRequested()
                            }
                        }
                    }
                }
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 3
                uniformCellWidths: true
                columnSpacing: root.compact ? 6 : 10
                Metric {
                    title: qsTr("Images")
                    value: root.imageCount
                    symbol: "image"
                    opensPage: true
                    onActivated: root.exploreClicked()
                }
                Metric {
                    title: qsTr("Favorites")
                    value: root.favoriteCount
                    symbol: "heart"
                    opensPage: true
                    onActivated: root.favoritesClicked()
                }
                Metric {
                    title: qsTr("Tags")
                    value: root.tagCount
                    symbol: "tag"
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: sourceSection.implicitHeight + 2 * inset
                readonly property int inset: root.width < 480 ? 12 : 20
                radius: root.themeRef.radiusLg
                color: root.themeRef.surface
                border.color: root.themeRef.border

                ColumnLayout {
                    id: sourceSection
                    x: parent.inset
                    y: parent.inset
                    width: Math.max(0, parent.width - 2 * parent.inset)
                    spacing: 12

                    GridLayout {
                        Layout.fillWidth: true
                        columns: sourceSection.width < 410 ? 1 : 2
                        columnSpacing: 14
                        rowSpacing: 7

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            spacing: 3
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Image sources")
                                color: root.themeRef.textPrimary
                                font.pixelSize: 21
                                font.weight: Font.DemiBold
                                wrapMode: Text.Wrap
                                Accessible.role: Accessible.Heading
                            }
                            Label {
                                Layout.fillWidth: true
                                text: qsTr("%1 of %2 active").arg(root.enabledSourceCount).arg(apiRepeater.count)
                                color: root.themeRef.textSecondary
                                font.pixelSize: 13
                            }
                        }

                        AppButton {
                            themeRef: root.themeRef
                            text: qsTr("Manage sources")
                            iconName: "settings"
                            quiet: true
                            onClicked: root.sourcesClicked()
                        }
                    }

                    UsageBar {
                        Layout.fillWidth: true
                        themeRef: root.themeRef
                        to: Math.max(1, apiRepeater.count)
                        value: root.enabledSourceCount
                        Accessible.name: qsTr("Image sources")
                    }

                    Flow {
                        id: sourceChips
                        Layout.fillWidth: true
                        spacing: 6

                        Repeater {
                            id: apiRepeater
                            model: root.sourcesModel

                            AppButton {
                                required property var model
                                themeRef: root.themeRef
                                width: Math.min(implicitWidth, sourceChips.width)
                                implicitHeight: 35
                                iconName: model.enabled ? "check" : "circle"
                                text: model.name
                                Accessible.name: model.enabled ? text : qsTr("%1 (disabled)").arg(text)
                                selected: model.enabled
                                onClicked: root.sourceClicked(model.id)
                            }
                        }
                    }
                }
            }
        }
    }

    component Metric: Control {
        id: metric

        required property string title
        required property int value
        required property string symbol
        property bool opensPage: false
        signal activated()

        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.fillHeight: true
        padding: root.width < 480 ? 8 : 14
        implicitHeight: measurements.implicitHeight + 2 * padding

        background: Rectangle {
            radius: root.themeRef.radiusLg
            color: root.themeRef.surface
            border.color: root.themeRef.border
        }

        contentItem: ColumnLayout {
            id: measurements
            spacing: 5
            Icon {
                size: 17
                source: "resources/icons/" + metric.symbol + ".svg"
                color: root.themeRef.accent
            }
            Label {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                text: Number(metric.value).toLocaleString(Qt.locale(), "f", 0)
                color: root.themeRef.textPrimary
                font.family: root.themeRef.fontMono
                font.pixelSize: root.width < 480 ? 20 : 26
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                text: metric.title
                color: root.themeRef.textSecondary
                font.pixelSize: root.width < 480 ? 12 : 13
                elide: Text.ElideRight
            }
        }

        Button {
            anchors.fill: parent
            visible: metric.opensPage
            text: qsTr("Open %1").arg(metric.title)
            display: AbstractButton.IconOnly
            contentItem: Item {}
            background: Rectangle {
                radius: root.themeRef.radiusLg
                color: parent.down ? root.themeRef.accentMuted : "transparent"
                border.width: parent.hovered || parent.visualFocus ? 1 : 0
                border.color: root.themeRef.accent
            }
            onClicked: metric.activated()
        }
    }
}
