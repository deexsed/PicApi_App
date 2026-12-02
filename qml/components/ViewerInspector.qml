pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as Basic
import QtQuick.Layouts
import "../styles" as Styles

Rectangle {
    id: root

    required property Styles.Theme themeRef
    required property string imageId
    required property string imageUrl
    required property string sourceName
    required property string format
    required property string dimensions
    required property string statusText
    required property bool restricted
    required property double imageTimestamp
    required property var tags

    signal closeRequested()

    color: root.themeRef.surface
    radius: root.themeRef.radiusLg
    border.color: root.themeRef.border

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 8
            Layout.topMargin: 8
            Layout.bottomMargin: 8
            spacing: 4

            Basic.Label {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                text: qsTr("Image Information")
                wrapMode: Text.Wrap
                color: root.themeRef.textPrimary
                font.family: root.themeRef.fontDisplay
                font.pixelSize: 16
                font.weight: Font.DemiBold
                Accessible.role: Accessible.Heading
            }

            InspectorButton {
                iconName: "close"
                text: qsTr("Close information")
                onClicked: root.closeRequested()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: root.themeRef.divider
        }

        Flickable {
            id: detailsScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: metadata.height + 32
            flickableDirection: Flickable.VerticalFlick
            boundsBehavior: Flickable.StopAtBounds
            Basic.ScrollBar.vertical: Basic.ScrollBar { policy: Basic.ScrollBar.AsNeeded }

            ColumnLayout {
                id: metadata
                x: 16
                y: 16
                width: Math.max(0, detailsScroll.width - 32)
                spacing: 14

                MetadataValue { label: qsTr("Source"); value: root.sourceName }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 12
                    rowSpacing: 14

                    MetadataValue { label: qsTr("Format"); value: root.format }
                    MetadataValue { label: qsTr("Dimensions"); value: root.dimensions }
                    MetadataValue {
                        label: qsTr("Status")
                        value: root.statusText
                    }
                    MetadataValue {
                        label: qsTr("Age rating")
                        value: root.restricted ? "18+" : ""
                    }
                }

                MetadataValue {
                    label: qsTr("Loaded")
                    value: root.imageTimestamp > 0
                         ? new Date(root.imageTimestamp).toLocaleString(Qt.locale(), Locale.ShortFormat) : ""
                }

                MetadataValue { label: qsTr("Image ID"); value: root.imageId }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    visible: !!root.imageUrl
                    color: root.themeRef.divider
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: root.tags.length > 0
                    spacing: 8

                    InspectorLabel { text: qsTr("Tags") }

                    Flow {
                        id: tagFlow
                        Layout.fillWidth: true
                        Layout.preferredHeight: implicitHeight
                        spacing: 6

                        Repeater {
                            model: root.tags

                            delegate: Rectangle {
                                id: tagChip
                                required property string modelData
                                width: Math.min(tagLabel.implicitWidth + 16, tagFlow.width)
                                height: 25
                                radius: 6
                                color: root.themeRef.accentMuted

                                Basic.Label {
                                    id: tagLabel
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 8
                                    verticalAlignment: Text.AlignVCenter
                                    elide: Text.ElideRight
                                    text: tagChip.modelData
                                    textFormat: Text.PlainText
                                    color: root.themeRef.textPrimary
                                    font.pixelSize: 12
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: !!root.imageUrl
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true

                        InspectorLabel {
                            Layout.fillWidth: true
                            text: qsTr("URL")
                        }

                        InspectorButton {
                            iconName: copyFeedback.running ? "check" : "copy"
                            text: copyFeedback.running ? qsTr("URL copied") : qsTr("Copy URL")
                            onClicked: {
                                urlText.selectAll()
                                urlText.copy()
                                urlText.deselect()
                                copyFeedback.restart()
                            }

                            Timer { id: copyFeedback; interval: 1400 }
                            Connections {
                                target: root
                                function onImageIdChanged() { copyFeedback.stop() }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: urlText.implicitHeight + 20
                        radius: root.themeRef.radiusMd
                        color: root.themeRef.background
                        border.color: root.themeRef.border

                        TextEdit {
                            id: urlText
                            x: 10
                            y: 10
                            width: Math.max(0, parent.width - 20)
                            text: root.imageUrl
                            textFormat: TextEdit.PlainText
                            readOnly: true
                            selectByMouse: true
                            wrapMode: TextEdit.WrapAnywhere
                            color: root.themeRef.textSecondary
                            selectionColor: root.themeRef.accent
                            selectedTextColor: root.themeRef.textOnAccent
                            font.family: root.themeRef.fontMono
                            font.pixelSize: 11
                            Accessible.name: qsTr("URL")
                        }
                    }
                }
            }
        }
    }

    component InspectorButton: AppButton {
        themeRef: root.themeRef
        iconOnly: true
        quiet: true
        implicitHeight: 40
    }

    component InspectorLabel: Basic.Label {
        color: root.themeRef.textSecondary
        font.family: root.themeRef.fontFamily
        font.pixelSize: 12
        wrapMode: Text.Wrap
    }

    component MetadataValue: ColumnLayout {
        id: row
        required property string label
        required property string value
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredWidth: 1
        Layout.alignment: Qt.AlignTop
        visible: !!value
        spacing: 3

        InspectorLabel {
            Layout.fillWidth: true
            text: row.label
        }

        Basic.Label {
            Layout.fillWidth: true
            text: row.value
            textFormat: Text.PlainText
            color: root.themeRef.textPrimary
            font.family: root.themeRef.fontFamily
            font.pixelSize: 14
            wrapMode: Text.Wrap
        }
    }
}
