pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "../components"
import "../styles"

Item {
    id: root

    required property Theme themeRef
    signal imageClicked(string imageId, int index)
    signal clearRequested()
    signal settingsRequested()

    readonly property bool searchNsfw: settingsManager.nsfwEnabled
    property bool showNsfwImages: false
    property int requestedCount: -1
    property bool pausedAfterClear: false

    readonly property bool loading: apiManager.isLoading
    readonly property bool favoritesOnly: imageModel.favoritesOnly
    readonly property bool hasFilters: imageModel.filterApi !== "" || imageModel.filterTags.length > 0
    readonly property bool canLoad: imageModel.filterApi === ""
        ? enabledSources.length > 0 : enabledSources.indexOf(imageModel.filterApi) !== -1
    property var enabledSources: settingsManager.getEnabledProviderIds()
    readonly property var sourceOptions: {
        const options = [{ apiId: "", name: qsTr("All sources") }]
        const count = apiModel.count
        for (let index = 0; index < count; ++index) {
            const source = apiModel.getApi(index)
            options.push({ apiId: source.id, name: source.name })
        }
        return options
    }
    readonly property bool stalled: !loading && (pausedAfterClear || requestedCount === imageModel.count)
    readonly property string statusText: favoritesOnly ? ""
        : !canLoad ? (imageModel.filterApi === "" ? qsTr("Enable an image source in Settings")
                                                    : qsTr("The selected source is disabled"))
        : stalled && !pausedAfterClear ? qsTr("No new images in the last request")
        : ""

    function requestNext(manual) {
        if (!visible || favoritesOnly || !canLoad || themeRef.windowGeometryChanging
                || (!manual && (pausedAfterClear || !grid.needsVisibleImages)))
            return
        pausedAfterClear = false
        if (imageModel.publishPrefetchedImages(Math.max(4, Math.min(8, grid.columns * 2))) > 0) {
            requestedCount = -1
            return
        }
        if (!manual && stalled)
            return
        const enqueued = apiManager.replenishGallery(grid.prefetchImagesPerSource, searchNsfw,
                                                     imageModel.filterApi, imageModel.filterTags, imageModel.matchAllTags)
        if (enqueued || !loading)
            requestedCount = imageModel.count
        if (enqueued) {
            userActionTracker?.recordUserAction("More images loaded",
                { nsfwEnabled: searchNsfw, currentCount: imageModel.count, type: "ImageLoadMore" })
        }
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
        if (!searchNsfw)
            showNsfwImages = false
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

    Timer {
        interval: 2400
        repeat: true
        running: root.visible && root.canLoad && !root.favoritesOnly && !root.pausedAfterClear
            && !root.loading && !root.themeRef.windowGeometryChanging && imageModel.count > 0
            && (!grid.needsVisibleImages || root.stalled) && imageModel.prefetchedCount < imageModel.prefetchCapacity
        onTriggered: apiManager.prefetchGallery(root.searchNsfw, imageModel.filterApi,
                                              imageModel.filterTags, imageModel.matchAllTags)
    }

    Connections {
        target: imageModel
        function onPrefetchChanged() {
            if (grid.needsVisibleImages)
                Qt.callLater(root.fillViewport)
        }
        function onModelReset() {
            root.requestedCount = -1
            grid.resetPosition()
            Qt.callLater(root.fillViewport)
        }
    }

    component GalleryButton: AppButton {
        id: control
        themeRef: root.themeRef
        quiet: !primary
        implicitHeight: 38

        property string hint: ""
        ToolTip.text: hint || text
        ToolTip.visible: (iconOnly || hint !== "") && (hovered || visualFocus)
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
            required property var modelData
            width: ListView.view?.width ?? implicitWidth
            implicitHeight: control.optionHeight
            text: modelData[control.textRole]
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
                radius: root.themeRef.radiusMd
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

    component GallerySwitch: ToggleSwitch {
        themeRef: root.themeRef
        labeled: true
    }

    readonly property string galleryFont: themeRef.fontPrimary
    readonly property int pageMargin: themeRef.pagePadding(width)
    readonly property bool compact: width < 640 || height < 460
    readonly property bool iconOnlyToolbar: width < 460

    Rectangle {
        anchors.fill: parent
        color: root.themeRef.background
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: root.pageMargin
        anchors.rightMargin: root.pageMargin
        anchors.topMargin: root.compact ? 10 : 22
        anchors.bottomMargin: root.compact ? 8 : 14
        spacing: root.compact ? 10 : 15

        SectionHeading {
            Layout.fillWidth: true
            themeRef: root.themeRef
            compact: root.height < 410
            title: root.favoritesOnly ? qsTr("Favorites") : qsTr("Gallery")
        }

        Rectangle {
            id: toolbar
            Layout.fillWidth: true
            implicitHeight: tools.implicitHeight + 10
            radius: root.themeRef.radiusLg
            color: root.themeRef.surface
            border.width: 1
            border.color: root.themeRef.border

            RowLayout {
                id: tools
                anchors.fill: parent
                anchors.margins: 5
                spacing: root.compact ? 2 : 5

                BusyIndicator {
                    Layout.leftMargin: 5
                    Layout.preferredWidth: 18
                    Layout.preferredHeight: 18
                    padding: 0
                    visible: running
                    running: root.themeRef.motionEnabled && root.visible && (root.loading || grid.previewsLoading)
                    palette.dark: root.themeRef.accent
                    Accessible.name: qsTr("Loading images…")
                }

                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Layout.leftMargin: 7
                    text: qsTr("%1 images").arg(Qt.locale().toString(imageModel.count))
                    color: root.themeRef.textSecondary
                    font.family: root.themeRef.fontMono
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }

                GalleryButton {
                    visible: root.searchNsfw
                    text: qsTr("NSFW")
                    iconOnly: root.iconOnlyToolbar
                    iconName: root.showNsfwImages ? "eye" : "eye-off"
                    hint: root.showNsfwImages ? qsTr("Hide NSFW previews") : qsTr("Show NSFW previews")
                    Accessible.name: hint
                    checkable: true
                    checked: root.showNsfwImages
                    selected: root.showNsfwImages
                    onToggled: root.showNsfwImages = checked
                }

                GalleryButton {
                    text: qsTr("Favorites")
                    iconName: "heart"
                    iconOnly: true
                    checkable: true
                    checked: root.favoritesOnly
                    selected: checked
                    onToggled: imageModel.favoritesOnly = checked
                }

                GalleryButton {
                    id: filtersButton
                    text: qsTr("Filters")
                    iconOnly: root.iconOnlyToolbar
                    iconName: "sliders"
                    hint: root.hasFilters ? qsTr("Filters active") : qsTr("Filters")
                    Accessible.name: hint
                    selected: filters.opened || root.hasFilters
                    onClicked: filters.opened ? filters.close() : filters.open()

                    Rectangle {
                        anchors.top: parent.top
                        anchors.right: parent.right
                        anchors.margins: 4
                        visible: root.hasFilters
                        width: 6
                        height: 6
                        radius: 3
                        color: root.themeRef.accent
                    }
                }

                GalleryButton {
                    iconName: "layout-grid"
                    iconOnly: true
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
                    iconName: "more"
                    iconOnly: true
                    hint: qsTr("Gallery actions")
                    Accessible.name: hint
                    enabled: imageModel.count > 0 || root.hasFilters || root.favoritesOnly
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

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0
            clip: true

            ImageGrid {
                id: grid
                visible: imageModel.count > 0
                themeRef: root.themeRef
                model: imageModel
                density: settingsManager.imageSize
                sourceTitles: apiModel.sourceNames
                showNsfw: root.searchNsfw && root.showNsfwImages
                autoplay: settingsManager.autoplayGif
                onNeedsVisibleImagesChanged: if (needsVisibleImages) Qt.callLater(root.fillViewport)
                onCountChanged: Qt.callLater(root.fillViewport)
                onImageClicked: (imageId, index) => root.imageClicked(imageId, index)
            }

            Flickable {
                id: emptyViewport
                anchors.fill: parent
                clip: true
                visible: imageModel.count === 0
                contentWidth: width
                contentHeight: Math.max(height, emptyContent.implicitHeight + 16)
                flickableDirection: Flickable.VerticalFlick
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}

                ColumnLayout {
                    id: emptyContent
                    width: Math.min(emptyViewport.width, 360)
                    x: (emptyViewport.width - width) / 2
                    y: (emptyViewport.contentHeight - height) / 2
                    height: implicitHeight
                    spacing: 10

                    GalleryButton {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 62
                        Layout.preferredHeight: 62
                        iconName: root.hasFilters ? "search" : root.favoritesOnly ? "heart" : "image"
                        iconOnly: true
                        icon.width: 24
                        icon.height: 24
                        enabled: false
                        opacity: 1
                        Accessible.ignored: true
                        background: Rectangle {
                            radius: root.themeRef.radiusLg
                            color: root.themeRef.accentSoft
                            border.width: 1
                            border.color: root.themeRef.surfaceBorder
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        Layout.topMargin: 5
                        text: root.hasFilters ? qsTr("No matching images")
                            : root.favoritesOnly ? qsTr("No favorite images")
                            : root.loading ? qsTr("Loading images…") : qsTr("No images yet")
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        color: root.themeRef.textPrimary
                        font.family: root.themeRef.fontDisplay
                        font.pixelSize: 22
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

                    GalleryButton {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.maximumWidth: emptyContent.width
                        visible: !root.loading && root.hasFilters
                        selected: true
                        text: qsTr("Reset filters")
                        onClicked: imageModel.clearFilters()
                    }

                    GalleryButton {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.maximumWidth: emptyContent.width
                        visible: root.favoritesOnly || (!root.loading && (!root.canLoad || root.stalled))
                        primary: true
                        text: root.favoritesOnly ? qsTr("Show all images")
                            : root.canLoad ? qsTr("Load more") : qsTr("Open settings")
                        onClicked: {
                            if (root.favoritesOnly)
                                imageModel.favoritesOnly = false
                            else if (root.canLoad)
                                root.requestNext(true)
                            else
                                root.settingsRequested()
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: !root.favoritesOnly && imageModel.count > 0 && (root.statusText !== "" || root.stalled)
            spacing: 8

            Text {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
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

        UsageBar {
            Layout.fillWidth: true
            implicitHeight: 3
            themeRef: root.themeRef
            visible: imageManager.isDownloading
            value: imageManager.downloadProgress
        }
    }

    Popup {
        id: filters
        parent: root
        x: root.width - width - root.pageMargin
        y: root.height < 540 ? 8 : toolbar.y + toolbar.parent.y + toolbar.height + 8
        width: Math.max(0, Math.min(360, root.width - 2 * root.pageMargin))
        height: Math.max(0, Math.min(filterColumn.implicitHeight + 2 * padding, root.height - y - 8))
        padding: 14
        focus: true
        modal: true
        dim: false
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: PanelBackground {}
        enter: Transition {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: root.themeRef.motionEnabled ? 150 : 0 }
        }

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
            searchDelay.stop()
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
            searchDelay.stop()
            sources.popup.close()
            if (root.visible)
                filtersButton.forceActiveFocus()
        }

        Timer {
            id: searchDelay
            interval: 110
            onTriggered: filters.refreshSuggestions()
        }

        contentItem: ScrollView {
            id: filterScroll
            contentWidth: availableWidth
            contentHeight: filterColumn.implicitHeight
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

            ColumnLayout {
                id: filterColumn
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
                        iconName: "close"
                        iconOnly: true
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
                    model: root.sourceOptions
                    textRole: "name"
                    valueRole: "apiId"
                    currentIndex: model.findIndex(option => option.apiId === imageModel.filterApi)
                    displayText: currentIndex < 0 ? imageModel.filterApi : model[currentIndex].name
                    onActivated: index => imageModel.filterApi = model[index].apiId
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
                    onTextChanged: if (filters.visible) searchDelay.restart()
                    onAccepted: {
                        if (searchDelay.running)
                            filters.refreshSuggestions()
                        if (tagResults.currentIndex >= 0)
                            filters.toggleTag(filters.suggestions[tagResults.currentIndex])
                    }
                    Keys.onDownPressed: {
                        if (searchDelay.running)
                            filters.refreshSuggestions()
                        else
                            tagResults.incrementCurrentIndex()
                    }
                    Keys.onUpPressed: {
                        if (searchDelay.running)
                            filters.refreshSuggestions()
                        else
                            tagResults.decrementCurrentIndex()
                    }
                    background: Rectangle {
                        radius: root.themeRef.radiusMd
                        color: root.themeRef.background
                        border.width: 1
                        border.color: tagSearch.activeFocus ? root.themeRef.borderFocus : root.themeRef.border
                    }
                }

                Label {
                    visible: !searchDelay.running && tagSearch.text.trim() !== ""
                        && filters.suggestions.length === 0
                    text: qsTr("No matching tags")
                    color: root.themeRef.textSecondary
                    font.family: root.galleryFont
                }

                ListView {
                    id: tagResults
                    visible: filters.suggestions.length > 0
                    enabled: !searchDelay.running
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
                        iconName: selected ? "check" : "add"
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
                            iconName: "close"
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
                    primary: true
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

    ConfirmDialog {
        id: clearDialog
        themeRef: root.themeRef
        title: qsTr("Clear gallery?")
        message: qsTr("Remove all images from the current gallery?")
        cancelText: qsTr("Cancel")
        confirmText: qsTr("Clear gallery")

        onAccepted: {
            root.pausedAfterClear = true
            root.clearRequested()
        }
    }
}
