pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../styles"

Rectangle {
    id: root

    required property Theme themeRef
    required property int currentIndex
    required property bool compact
    required property bool canExpand
    required property bool collapsed

    readonly property bool expanded: canExpand && !collapsed
    readonly property var destinations: [
        { index: 0, label: qsTr("Home"), icon: "home" },
        { index: 1, label: qsTr("Gallery"), icon: "layout-grid" },
        { index: 4, label: qsTr("History"), icon: "clock" },
        { index: 2, label: qsTr("Settings"), icon: "settings" }
    ]

    signal navigate(int index)
    signal collapseRequested(bool collapsed)

    implicitWidth: compact ? 0 : expanded ? themeRef.navBarWidthExpanded : themeRef.navBarWidth
    implicitHeight: layout.implicitHeight + 2 * themeRef.spacingSm
    color: themeRef.surface

    Rectangle {
        anchors.top: parent.top
        anchors.right: parent.right
        width: root.compact ? parent.width : root.themeRef.separatorWidth
        height: root.compact ? root.themeRef.separatorWidth : parent.height
        color: root.themeRef.surfaceBorder
    }

    ColumnLayout {
        id: layout
        anchors.fill: parent
        anchors.margins: root.themeRef.spacingSm
        spacing: root.themeRef.spacingSm

        GridLayout {
            Layout.fillWidth: true
            columns: root.compact ? root.destinations.length : 1
            uniformCellWidths: root.compact
            columnSpacing: root.themeRef.spacingXs
            rowSpacing: root.themeRef.spacingXs

            Repeater {
                model: root.destinations

                NavButton {
                    required property var modelData

                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Layout.preferredHeight: root.themeRef.navItemHeight
                    isDestination: true
                    selected: root.currentIndex === modelData.index
                    text: modelData.label
                    iconName: modelData.icon
                    onClicked: root.navigate(modelData.index)
                }
            }
        }

        Item {
            Layout.fillHeight: true
            visible: !root.compact
        }

        ColumnLayout {
            Layout.fillWidth: true
            visible: !root.compact
            spacing: root.themeRef.spacingXs

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: root.themeRef.separatorWidth
                color: root.themeRef.surfaceBorder
            }

            NavButton {
                Layout.fillWidth: true
                text: root.themeRef.isDark ? qsTr("Light Mode") : qsTr("Dark Mode")
                iconName: root.themeRef.isDark ? "sun" : "moon"
                onClicked: root.themeRef.toggleTheme()
            }

            NavButton {
                Layout.fillWidth: true
                visible: root.canExpand
                text: root.expanded ? qsTr("Collapse sidebar") : qsTr("Expand sidebar")
                iconName: root.expanded ? "chevron-left" : "chevron-right"
                onClicked: root.collapseRequested(!root.collapsed)
            }
        }
    }

    component NavButton: Button {
        id: control

        required property string iconName
        property bool isDestination: false
        property bool selected: false
        readonly property bool showsLabel: root.compact || root.expanded
        readonly property color ink: selected || hovered || down ? root.themeRef.textPrimary : root.themeRef.textSecondary

        implicitHeight: root.themeRef.navItemHeight
        leftPadding: root.expanded ? root.themeRef.spacingMd : root.themeRef.spacingXs
        rightPadding: leftPadding
        topPadding: root.themeRef.spacingXs
        bottomPadding: topPadding
        hoverEnabled: true
        focusPolicy: Qt.TabFocus

        Accessible.role: isDestination ? Accessible.PageTab : Accessible.Button
        Accessible.name: text
        Accessible.selected: selected
        Accessible.onPressAction: control.clicked()

        ToolTip.visible: !root.compact && (control.hovered || control.visualFocus)
                         && (!control.showsLabel || label.truncated)
        ToolTip.text: text
        ToolTip.delay: root.themeRef.animSlow

        contentItem: GridLayout {
            columns: root.expanded ? 2 : 1
            columnSpacing: root.themeRef.spacingSm
            rowSpacing: root.themeRef.spacingXxs

            Icon {
                Layout.alignment: root.expanded ? Qt.AlignVCenter : Qt.AlignCenter
                size: root.themeRef.iconMd
                source: "resources/icons/" + control.iconName + ".svg"
                color: control.selected ? root.themeRef.accent : control.ink
            }

            Label {
                id: label
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                visible: control.showsLabel
                text: control.text
                color: control.ink
                font.family: root.themeRef.fontSecondary
                font.pixelSize: root.compact ? root.themeRef.fontSizeXs : root.themeRef.fontSizeMd
                font.weight: control.selected ? Font.DemiBold : Font.Normal
                horizontalAlignment: root.compact ? Text.AlignHCenter : Text.AlignLeft
                elide: Text.ElideRight
            }
        }

        background: Rectangle {
            radius: root.themeRef.radiusMd
            color: control.down ? root.themeRef.surfaceActive
                                : control.selected ? root.themeRef.accentMuted
                                                   : control.hovered ? root.themeRef.surfaceHover : root.themeRef.transparent
            border.width: control.visualFocus ? root.themeRef.borderWidthThin : 0
            border.color: root.themeRef.borderFocus

            Rectangle {
                visible: control.selected && !root.compact
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                width: root.themeRef.spacingXxs
                height: root.themeRef.iconSm
                radius: width / 2
                color: root.themeRef.accent
            }
        }
    }
}
