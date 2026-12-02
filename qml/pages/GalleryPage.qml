pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "../components"

Item {
    id: root

    required property QtObject themeRef
    signal imageClicked(string imageId, int index)
    signal loadMoreRequested(bool nsfw)
    signal clearRequested()

    readonly property bool searchNsfw: settingsManager.nsfwEnabled
    property bool showNsfwImages: false
    property int requestedCount: -1
    property bool pausedAfterClear: false

    readonly property bool loading: apiManager.isLoading
    readonly property bool hasFilters: imageModel.filterApi !== "" || imageModel.filterTags.length > 0
    readonly property bool canLoad: imageModel.filterApi === ""
        ? enabledSources.length > 0 : enabledSources.indexOf(imageModel.filterApi) !== -1
    property var enabledSources: settingsManager.getEnabledProviderIds()
    readonly property bool stalled: !loading && (pausedAfterClear || requestedCount === imageModel.count)
    readonly property string statusText: loading ? qsTr("Loading images…")
        : !canLoad ? qsTr("Enable an image source in Settings")
        : stalled && !pausedAfterClear ? qsTr("No new images in the last request")
        : ""

    function requestNext(manual) {
        if (!visible || loading || !canLoad
                || (!manual && (stalled || !grid.nearEnd)))
            return
        pausedAfterClear = false
        requestedCount = imageModel.count
        loadMoreRequested(searchNsfw)
    }

    function fillViewport() {
        requestNext(false)
    }

    onLoadingChanged: if (!loading) Qt.callLater(fillViewport)
    onVisibleChanged: {
        if (visible)
            Qt.callLater(fillViewport)
        else
            filters.close()
    }
    onSearchNsfwChanged: {
        requestedCount = -1
        Qt.callLater(fillViewport)
    }

    Connections {
        target: settingsManager
        function onProviderSettingsChanged() {
            root.updateSources()
        }
        function onCustomApisChanged() {
            root.updateSources()
        }
    }

    function updateSources() {
        enabledSources = settingsManager.getEnabledProviderIds()
        requestedCount = -1
        Qt.callLater(fillViewport)
    }

    Connections {
        target: imageModel
        function onModelReset() {
            root.requestedCount = -1
            grid.resetPosition()
            Qt.callLater(root.fillViewport)
        }
    }

    component GalleryButton: Button {
        id: control

        property bool selected: false
        property bool prominent: false
        property string symbol: ""
        property string hint: ""
        readonly property color ink: prominent ? root.themeRef.textOnAccent
            : selected ? root.themeRef.textPrimary : root.themeRef.textSecondary

        hoverEnabled: true
        implicitHeight: 38
        implicitWidth: Math.max(38, contentItem.implicitWidth + 20)
        padding: 0
        spacing: 7
        font.family: root.galleryFont
        font.pixelSize: 13
        font.weight: Font.DemiBold

        icon.source: symbol ? "qrc:/qt/qml/picapiApp/resources/icons/" + symbol + ".svg" : ""
        icon.width: 17
        icon.height: 17
        icon.color: ink
        palette.buttonText: ink

        background: Rectangle {
            radius: root.themeRef.radiusMd
            color: control.prominent ? (control.down ? root.themeRef.accentPressed : root.themeRef.accent)
                : control.down || control.selected ? root.themeRef.surfaceActive
                : control.hovered ? root.themeRef.surfaceHover : "transparent"
            border.width: control.activeFocus ? 2 : 0
            border.color: root.themeRef.borderFocus
        }

        ToolTip.text: hint
        ToolTip.visible: hint !== "" && hovered
        ToolTip.delay: 500
    }

    component PanelBackground: Rectangle {
        radius: root.themeRef.radiusXl
        color: root.themeRef.surface
        border.width: 1
        border.color: root.themeRef.border
    }

    component GalleryMenu: Menu {
        width: 200
        padding: 5
        margins: 8
        y: parent.height + 7
        x: parent.width - width
        background: PanelBackground { radius: root.themeRef.radiusLg }
    }

    component GalleryMenuItem: MenuItem {
        id: entry
        property bool destructive: false
        readonly property color ink: destructive ? root.themeRef.error : root.themeRef.textPrimary
        implicitHeight: 41
        leftPadding: 10
        rightPadding: 10
        spacing: 9
        hoverEnabled: true
        font.family: root.galleryFont
        font.pixelSize: 13
        icon.width: 16
        icon.height: 16
        icon.color: ink
        palette.windowText: ink

        indicator: Text {
            x: entry.leftPadding
            anchors.verticalCenter: parent.verticalCenter
            width: entry.checkable ? 16 : 0
            visible: entry.checked
            text: "✓"
            horizontalAlignment: Text.AlignHCenter
            color: root.themeRef.accent
            font.pixelSize: 16
        }

        background: Rectangle {
            radius: root.themeRef.radiusMd
            color: entry.down || entry.checked ? root.themeRef.surfaceActive
                : entry.highlighted || entry.hovered ? root.themeRef.surfaceHover : "transparent"
        }
    }

    component GalleryDialog: Dialog {
        id: panel
        parent: root
        anchors.centerIn: parent
        width: Math.min(root.width - 24, 360)
        modal: true
        padding: 18
        spacing: 12
        palette.window: root.themeRef.surface
        palette.base: root.themeRef.background
        palette.text: root.themeRef.textPrimary
        palette.windowText: root.themeRef.textPrimary
        palette.button: root.themeRef.surface
        palette.buttonText: root.themeRef.textPrimary
        palette.highlight: root.themeRef.accent
        palette.highlightedText: root.themeRef.textOnAccent

        background: Rectangle {
            radius: root.themeRef.radiusXl
            color: root.themeRef.surface
            border.width: 1
            border.color: root.themeRef.border
        }

        header: Item {
            implicitHeight: 53

            Text {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.leftMargin: panel.padding
                anchors.rightMargin: panel.padding
                text: panel.title
                color: root.themeRef.textPrimary
                font.family: root.galleryFont
                font.pixelSize: 21
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                Accessible.role: Accessible.Heading
            }
        }
    }

    component GalleryField: ComboBox {
        id: control
        readonly property int optionHeight: 36
        implicitHeight: 40
        leftPadding: 12
        rightPadding: 38
        font.family: root.galleryFont
        font.pixelSize: 13
        hoverEnabled: true
        enabled: count > 0

        contentItem: Text {
            text: control.displayText
            color: control.enabled ? root.themeRef.textPrimary : root.themeRef.textMuted
            font: control.font
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }

        indicator: ToolButton {
            x: control.width - width - 4
            y: Math.round((control.height - height) / 2)
            width: 30
            height: 30
            enabled: false
            Accessible.ignored: true
            background: null
            icon.source: "qrc:/qt/qml/picapiApp/resources/icons/chevron-down.svg"
            icon.color: root.themeRef.textSecondary
            icon.width: 15
            icon.height: 15
        }

        background: Rectangle {
            radius: root.themeRef.radiusMd
            color: control.hovered ? root.themeRef.surfaceHover : root.themeRef.background
            border.width: control.activeFocus ? 2 : 1
            border.color: control.activeFocus ? root.themeRef.borderFocus : root.themeRef.border
        }

        delegate: ItemDelegate {
            id: option
            required property int index
            required property var model
            width: ListView.view?.width ?? implicitWidth
            implicitHeight: control.optionHeight
            text: model[control.textRole] ?? ""
            highlighted: control.highlightedIndex === index
            hoverEnabled: true
            leftPadding: 10
            rightPadding: 10
            font: control.font

            contentItem: Text {
                text: option.text
                font: option.font
                color: root.themeRef.textPrimary
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                radius: root.themeRef.radiusSm
                color: option.index === control.currentIndex ? root.themeRef.surfaceActive
                    : option.highlighted || option.hovered ? root.themeRef.surfaceHover : "transparent"
            }
        }

        popup: Popup {
            y: control.height + 4
            width: control.width
            height: Math.min(180, control.count * control.optionHeight) + topPadding + bottomPadding
            padding: 4
            margins: 8
            focus: true
            contentItem: ListView {
                clip: true
                model: control.delegateModel
                currentIndex: control.highlightedIndex
                highlightMoveDuration: 0
                ScrollIndicator.vertical: ScrollIndicator {}
            }
            background: PanelBackground { radius: root.themeRef.radiusLg }
        }
    }

    component GallerySwitch: Switch {
        id: control
        padding: 0
        spacing: 10
        implicitHeight: Math.max(32, implicitContentHeight + 8)
        font.family: root.galleryFont
        font.pixelSize: 13

        indicator: Rectangle {
            id: track
            x: control.width - width
            y: Math.round((control.height - height) / 2)
            width: 38
            height: 22
            radius: height / 2
            color: control.checked ? root.themeRef.accent : root.themeRef.surfaceActive
            border.width: control.activeFocus ? 2 : 0
            border.color: root.themeRef.borderFocus

            Rectangle {
                x: 3 + (track.width - width - 6) * control.visualPosition
                anchors.verticalCenter: parent.verticalCenter
                width: 16
                height: 16
                radius: width / 2
                color: control.checked ? root.themeRef.textOnAccent : root.themeRef.textMuted
            }
        }

        contentItem: Text {
            text: control.text
            font: control.font
            color: control.enabled ? root.themeRef.textPrimary : root.themeRef.textMuted
            rightPadding: control.indicator.width + control.spacing
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.Wrap
        }
    }

    readonly property string galleryFont: "Inter"
    readonly property bool compactToolbar: width < 560
    readonly property int pageMargin: Math.min(32, Math.max(12, Math.round(width * 0.037)))

    Rectangle {
        anchors.fill: parent
        color: root.themeRef.background
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.pageMargin
        anchors.bottomMargin: 12
        spacing: root.compactToolbar ? 16 : 22

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 3

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Gallery")
                    color: root.themeRef.textPrimary
                    font.family: root.galleryFont
                    font.pixelSize: root.compactToolbar ? 27 : 36
                    font.weight: Font.DemiBold
                    font.letterSpacing: -0.7
                    elide: Text.ElideRight
                    Accessible.role: Accessible.Heading
                }

                Row {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 18
                    spacing: 6

                    Text {
                        width: Math.min(implicitWidth, Math.max(0, parent.width - 22))
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("%1 images").arg(Qt.locale().toString(imageModel.count))
                        color: root.themeRef.textSecondary
                        font.family: root.galleryFont
                        font.pixelSize: 13
                        elide: Text.ElideRight
                    }

                    BusyIndicator {
                        width: 16
                        height: 16
                        anchors.verticalCenter: parent.verticalCenter
                        padding: 0
                        visible: running
                        running: root.visible && (root.loading || grid.previewsLoading)
                        palette.dark: root.themeRef.accent
                        Accessible.name: qsTr("Loading images…")
                    }
                }
            }

            Rectangle {
                id: toolbar
                implicitWidth: tools.implicitWidth + 8
                implicitHeight: tools.implicitHeight + 8
                color: root.themeRef.surface
                radius: root.themeRef.radiusLg
                border.width: 1
                border.color: root.themeRef.border

                RowLayout {
                    id: tools
                    anchors.centerIn: parent
                    spacing: 2

                    GalleryButton {
                        id: filtersButton
                        text: root.compactToolbar ? "" : qsTr("Filters")
                        symbol: "sliders"
                        hint: root.hasFilters ? qsTr("Filters active") : qsTr("Filters")
                        Accessible.name: hint
                        selected: filters.opened || root.hasFilters
                        onClicked: filters.opened ? filters.close() : filters.open()

                        Rectangle {
                            anchors.top: parent.top
                            anchors.right: parent.right
                            anchors.margins: 5
                            visible: root.hasFilters
                            width: 6
                            height: 6
                            radius: 3
                            color: root.themeRef.accent
                        }
                    }

                    GalleryButton {
                        symbol: "layout-grid"
                        hint: qsTr("Tile size")
                        Accessible.name: hint
                        selected: density.opened
                        onClicked: density.open()

                        GalleryMenu {
                            id: density

                            GalleryMenuItem {
                                text: qsTr("Small tiles")
                                checkable: true
                                checked: settingsManager.imageSize === "small"
                                onTriggered: settingsManager.imageSize = "small"
                            }
                            GalleryMenuItem {
                                text: qsTr("Medium tiles")
                                checkable: true
                                checked: settingsManager.imageSize === "normal"
                                onTriggered: settingsManager.imageSize = "normal"
                            }
                            GalleryMenuItem {
                                text: qsTr("Large tiles")
                                checkable: true
                                checked: settingsManager.imageSize === "large"
                                onTriggered: settingsManager.imageSize = "large"
                            }
                        }
                    }

                    GalleryButton {
                        symbol: "more"
                        hint: qsTr("Gallery actions")
                        Accessible.name: hint
                        enabled: imageModel.count > 0 || root.hasFilters
                        selected: actions.opened
                        onClicked: actions.open()

                        GalleryMenu {
                            id: actions

                            GalleryMenuItem {
                                destructive: true
                                text: qsTr("Clear gallery")
                                icon.source: "qrc:/qt/qml/picapiApp/resources/icons/delete.svg"
                                onTriggered: clearDialog.open()
                            }
                        }
                    }
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ImageGrid {
                id: grid
                anchors.fill: parent
                themeRef: root.themeRef
                model: imageModel
                density: settingsManager.imageSize
                showNsfw: root.searchNsfw && root.showNsfwImages
                autoplay: settingsManager.autoplayGif
                onNearEndChanged: if (nearEnd) Qt.callLater(root.fillViewport)
                onCountChanged: Qt.callLater(root.fillViewport)
                onImageClicked: (imageId, index) => root.imageClicked(imageId, index)
            }

            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(320, parent.width)
                spacing: 12
                visible: imageModel.count === 0

                GalleryButton {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 52
                    Layout.preferredHeight: 52
                    symbol: root.hasFilters ? "search" : "image"
                    icon.width: 22
                    icon.height: 22
                    icon.color: root.themeRef.textSecondary
                    enabled: false
                    opacity: 1
                    Accessible.ignored: true
                    background: Rectangle {
                        radius: root.themeRef.radiusXl
                        color: root.themeRef.surface
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: root.loading ? qsTr("Loading images…")
                        : root.hasFilters ? qsTr("No matching images") : qsTr("No images yet")
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    color: root.themeRef.textPrimary
                    font.family: root.galleryFont
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                }

                Text {
                    Layout.fillWidth: true
                    visible: !root.loading && root.statusText !== ""
                    text: root.statusText
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    color: root.themeRef.textSecondary
                    font.family: root.galleryFont
                    font.pixelSize: 13
                }

                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    visible: !root.loading && (root.hasFilters || (root.stalled && root.canLoad))
                    spacing: 8

                    GalleryButton {
                        visible: root.hasFilters
                        selected: true
                        text: qsTr("Reset filters")
                        onClicked: imageModel.clearFilters()
                    }

                    GalleryButton {
                        visible: root.stalled && root.canLoad
                        prominent: true
                        text: qsTr("Load more")
                        onClicked: root.requestNext(true)
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: imageModel.count > 0 && (root.statusText !== "" || root.stalled)
            spacing: 8

            Text {
                Layout.fillWidth: true
                text: root.statusText
                wrapMode: Text.Wrap
                color: root.themeRef.textSecondary
                font.family: root.galleryFont
                font.pixelSize: 13
            }

            GalleryButton {
                visible: root.stalled && root.canLoad
                selected: true
                text: qsTr("Load more")
                onClicked: root.requestNext(true)
            }
        }

        ProgressBar {
            Layout.fillWidth: true
            visible: imageManager.isDownloading
            value: imageManager.downloadProgress
        }
    }

    Popup {
        id: filters
        parent: root
        x: root.width - width - root.pageMargin
        y: root.pageMargin + toolbar.y + toolbar.height + 8
        width: Math.min(334, root.width - 2 * root.pageMargin)
        height: Math.max(0, Math.min(contentItem.contentHeight + 2 * padding, root.height - y - 8))
        padding: 14
        focus: true
        modal: true
        dim: false
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: PanelBackground {}

        property var draftTags: []
        property bool draftMatchAll: false
        property var suggestions: []
        readonly property var suggestionSources: imageModel.filterApi
            ? [imageModel.filterApi] : Array.from(root.enabledSources)
        readonly property bool canSearchCombinations: suggestionSources.some(id =>
            root.enabledSources.indexOf(id) >= 0 && apiManager.getProviderInfo(id).supportsCombinedTagSearch)

        function refreshSuggestions() {
            if (!visible)
                return
            suggestions = tagModel.findTags(tagSearch.text, suggestionSources)
            tagResults.currentIndex = suggestions.length > 0 ? 0 : -1
        }

        function toggleTag(tag) {
            const next = draftTags.slice()
            const index = next.indexOf(tag)
            if (index >= 0)
                next.splice(index, 1)
            else if (next.length < 20)
                next.push(tag)
            draftTags = next
        }

        onOpened: {
            draftTags = Array.from(imageModel.filterTags)
            draftMatchAll = imageModel.matchAllTags
            tagSearch.clear()
            tagSearch.forceActiveFocus()
            refreshSuggestions()
        }

        Connections {
            target: tagModel
            function onCatalogueChanged() { Qt.callLater(filters.refreshSuggestions) }
        }
        Connections {
            target: imageModel
            function onFilterApiChanged() { Qt.callLater(filters.refreshSuggestions) }
        }

        onClosed: {
            sources.popup.close()
            if (root.visible)
                filtersButton.forceActiveFocus()
        }

        contentItem: ScrollView {
            id: filterScroll
            contentWidth: availableWidth
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

            ColumnLayout {
                width: filterScroll.availableWidth
                spacing: 8

                RowLayout {
                    spacing: 6
                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Filters")
                        color: root.themeRef.textPrimary
                        font.family: root.galleryFont
                        font.pixelSize: 18
                        font.weight: Font.DemiBold
                        Accessible.role: Accessible.Heading
                    }
                    GalleryButton {
                        visible: root.hasFilters
                        text: qsTr("Reset")
                        Accessible.name: qsTr("Reset filters")
                        onClicked: {
                            imageModel.clearFilters()
                            filters.draftTags = []
                            filters.draftMatchAll = false
                        }
                    }
                    GalleryButton {
                        symbol: "close"
                        hint: qsTr("Close filters")
                        Accessible.name: hint
                        onClicked: filters.close()
                    }
                }

                Label {
                    text: qsTr("Source")
                    color: root.themeRef.textSecondary
                    font.family: root.galleryFont
                }
                GalleryField {
                    id: sources
                    Layout.fillWidth: true
                    Accessible.name: qsTr("Source")
                    model: apiModel
                    textRole: "name"
                    valueRole: "apiId"
                    currentIndex: indexOfValue(imageModel.filterApi)
                    displayText: currentIndex < 0 ? qsTr("All sources") : currentText
                    onActivated: imageModel.filterApi = currentValue
                }

                Label {
                    text: qsTr("Tags")
                    color: root.themeRef.textSecondary
                    font.family: root.galleryFont
                }

                TextField {
                    id: tagSearch
                    Layout.fillWidth: true
                    implicitHeight: 38
                    leftPadding: 12
                    rightPadding: 12
                    maximumLength: 128
                    placeholderText: qsTr("Search tags")
                    Accessible.name: placeholderText
                    color: root.themeRef.textPrimary
                    placeholderTextColor: root.themeRef.textMuted
                    font.family: root.galleryFont
                    font.pixelSize: 13
                    selectByMouse: true
                    onTextChanged: filters.refreshSuggestions()
                    onAccepted: {
                        if (tagResults.currentIndex >= 0)
                            filters.toggleTag(filters.suggestions[tagResults.currentIndex])
                    }
                    Keys.onDownPressed: tagResults.incrementCurrentIndex()
                    Keys.onUpPressed: tagResults.decrementCurrentIndex()
                    background: Rectangle {
                        radius: root.themeRef.radiusMd
                        color: root.themeRef.background
                        border.width: 1
                        border.color: tagSearch.activeFocus ? root.themeRef.borderFocus : root.themeRef.border
                    }
                }

                Label {
                    visible: tagSearch.text.trim() !== "" && filters.suggestions.length === 0
                    text: qsTr("No matching tags")
                    color: root.themeRef.textSecondary
                    font.family: root.galleryFont
                }

                ListView {
                    id: tagResults
                    visible: filters.suggestions.length > 0
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.min(136, count * 34)
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    model: filters.suggestions
                    ScrollBar.vertical: ScrollBar {}

                    delegate: GalleryButton {
                        id: result
                        required property string modelData
                        required property int index
                        width: tagResults.width - 8
                        height: 34
                        text: modelData
                        symbol: selected ? "check" : "add"
                        selected: filters.draftTags.indexOf(modelData) >= 0
                        enabled: selected || filters.draftTags.length < 20
                        Accessible.name: selected ? qsTr("Remove tag %1").arg(text) : qsTr("Add tag %1").arg(text)
                        onClicked: filters.toggleTag(modelData)
                        background: Rectangle {
                            radius: root.themeRef.radiusMd
                            color: result.selected || result.down ? root.themeRef.surfaceActive
                                : result.hovered || tagResults.currentIndex === result.index
                                  ? root.themeRef.surfaceHover : "transparent"
                        }
                    }
                }

                Flow {
                    id: chosenTags
                    visible: filters.draftTags.length > 0
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    spacing: 4

                    Repeater {
                        model: filters.draftTags
                        delegate: GalleryButton {
                            required property string modelData
                            text: modelData
                            width: Math.min(chosenTags.width, implicitWidth)
                            height: 32
                            selected: true
                            symbol: "close"
                            Accessible.name: qsTr("Remove tag %1").arg(text)
                            onClicked: filters.toggleTag(modelData)
                        }
                    }
                }

                RowLayout {
                    visible: filters.draftTags.length > 1
                    spacing: 5

                    GalleryButton {
                        Layout.fillWidth: true
                        text: qsTr("Any tag")
                        selected: !filters.draftMatchAll
                        onClicked: filters.draftMatchAll = false
                    }
                    GalleryButton {
                        Layout.fillWidth: true
                        text: qsTr("All tags")
                        selected: filters.draftMatchAll
                        onClicked: filters.draftMatchAll = true
                    }
                }

                GalleryButton {
                    Layout.alignment: Qt.AlignRight
                    visible: filters.draftTags.length > 0 || imageModel.filterTags.length > 0
                    prominent: true
                    text: qsTr("Apply tags")
                    enabled: filters.draftTags.join("\n") !== Array.from(imageModel.filterTags).join("\n")
                        || (filters.draftTags.length > 1 && filters.draftMatchAll !== imageModel.matchAllTags)
                    onClicked: {
                        imageModel.setTagFilter(filters.draftTags, filters.draftTags.length > 1 && filters.draftMatchAll)
                        root.requestNext(true)
                        filters.close()
                    }
                }

                Label {
                    Layout.fillWidth: true
                    visible: filters.draftTags.length > 1 && filters.draftMatchAll && !filters.canSearchCombinations
                    text: qsTr("These sources can match all tags in loaded images only")
                    wrapMode: Text.Wrap
                    color: root.themeRef.textSecondary
                    font.family: root.galleryFont
                    font.pixelSize: 12
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.topMargin: 7
                    implicitHeight: 1
                    color: root.themeRef.border
                }

                GallerySwitch {
                    Layout.fillWidth: true
                    text: qsTr("Request NSFW images")
                    checked: root.searchNsfw
                    onToggled: settingsManager.nsfwEnabled = checked
                }

                GallerySwitch {
                    Layout.fillWidth: true
                    text: qsTr("Show NSFW previews")
                    enabled: root.searchNsfw
                    checked: root.searchNsfw && root.showNsfwImages
                    onToggled: root.showNsfwImages = checked
                }
            }
        }
    }

    GalleryDialog {
        id: clearDialog
        title: qsTr("Clear gallery?")

        contentItem: ColumnLayout {
            spacing: 16

            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("Remove all images from the current gallery?")
                color: root.themeRef.textSecondary
                font.family: root.galleryFont
                font.pixelSize: 13
            }

            RowLayout {
                Item { Layout.fillWidth: true }
                GalleryButton {
                    text: qsTr("Cancel")
                    onClicked: clearDialog.reject()
                }
                GalleryButton {
                    text: qsTr("Clear gallery")
                    prominent: true
                    onClicked: clearDialog.accept()
                }
            }
        }

        onAccepted: {
            root.pausedAfterClear = true
            root.clearRequested()
        }
    }
}
