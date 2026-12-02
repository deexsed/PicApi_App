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

    signal navigate(int index)
    signal collapseRequested(bool collapsed)

    readonly property bool expanded: !compact && canExpand && !collapsed
    readonly property var destinations: [
        { index: 0, label: qsTr("Home"), symbol: "home" },
        { index: 1, label: qsTr("Gallery"), symbol: "layout-grid" },
        { index: 5, label: qsTr("Favorites"), symbol: "heart" },
        { index: 4, label: qsTr("History"), symbol: "clock" },
        { index: 2, label: qsTr("Settings"), symbol: "settings" }
    ]

    implicitWidth: compact ? 0 : expanded ? 188 : 62
    implicitHeight: compact ? 59 : 0
    color: themeRef.navigationSurface

    Rectangle {
        anchors.top: parent.top
        anchors.right: parent.right
        width: root.compact ? parent.width : 1
        height: root.compact ? 1 : parent.height
        color: root.themeRef.border
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.compact ? 5 : 8
        anchors.topMargin: root.compact ? 5 : 14
        spacing: 6

        GridLayout {
            Layout.fillWidth: true
            columns: root.compact ? root.destinations.length : 1
            uniformCellWidths: root.compact
            columnSpacing: 4
            rowSpacing: 5

            Repeater {
                model: root.destinations

                AppButton {
                    required property var modelData
                    themeRef: root.themeRef
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Layout.preferredHeight: 45
                    text: modelData.label
                    iconName: modelData.symbol
                    iconOnly: !root.compact && !root.expanded
                    display: root.compact ? AbstractButton.TextUnderIcon : iconOnly ? AbstractButton.IconOnly
                                                                                   : AbstractButton.TextBesideIcon
                    horizontalPadding: root.expanded ? 9 : 0
                    alignLeft: root.expanded
                    spacing: root.compact ? 2 : 8
                    font.pixelSize: root.compact && root.width < 470 ? 10 : 13
                    selected: root.currentIndex === modelData.index
                    quiet: true
                    Accessible.role: Accessible.PageTab
                    Accessible.selected: selected
                    onClicked: root.navigate(modelData.index)
                }
            }
        }

        Item {
            Layout.fillHeight: true
            visible: !root.compact
        }

        AppButton {
            themeRef: root.themeRef
            visible: !root.compact
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            text: root.themeRef.isDark ? qsTr("Light Mode") : qsTr("Dark Mode")
            iconName: root.themeRef.isDark ? "sun" : "moon"
            iconOnly: !root.expanded
            alignLeft: root.expanded
            quiet: true
            onClicked: root.themeRef.toggleTheme()
        }

        AppButton {
            themeRef: root.themeRef
            visible: !root.compact && root.canExpand
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            text: root.expanded ? qsTr("Collapse sidebar") : qsTr("Expand sidebar")
            iconName: root.expanded ? "chevron-left" : "chevron-right"
            iconOnly: !root.expanded
            alignLeft: root.expanded
            quiet: true
            onClicked: root.collapseRequested(!root.collapsed)
        }
    }
}
