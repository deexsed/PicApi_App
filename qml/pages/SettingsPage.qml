pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import "../components" as Components
import "../styles" as Styles

Item {
    id: root

    required property Styles.Theme themeRef

    property string currentSection: "general"
    property string sourceId: ""
    property string editorId: ""
    property bool editorOpen: false
    property var provider: ({})
    property var categories: []
    property var selectedCategories: []
    property double lastScan: 0
    property var pendingTags: []
    property var bulkTags: []
    enum Confirmation { ClearSaved, ClearTemporary, RemoveSource, ClearAll }
    property int confirmationAction: SettingsPage.ClearSaved

    readonly property bool wide: width >= 900
    readonly property bool short: height < 410
    readonly property int gutter: themeRef.pagePadding(width)
    readonly property var sections: [
        { id: "general", name: qsTr("General"), icon: "sliders" },
        { id: "sources", name: qsTr("Sources"), icon: "layers" },
        { id: "storage", name: qsTr("Storage"), icon: "cache" }
    ]

    function openSection(section) {
        if (editorOpen)
            closeEditor()
        currentSection = section
        sourceId = ""
        pageScroll.contentY = 0
    }

    function selectSource(id) {
        sourceId = id
        refreshSource()
        pageScroll.contentY = 0
    }

    function refreshSource() {
        if (!sourceId)
            return
        provider = apiManager.getProviderInfo(sourceId)
        if (!provider.id) {
            selectSource("")
            return
        }
        categories = apiManager.getCategories(sourceId)
        selectedCategories = settingsManager.getEnabledCategories(sourceId)
        lastScan = settingsManager.lastTagsScanTime(sourceId)
        allowNsfw = settingsManager.isApiNsfwEnabled(sourceId)
    }

    function startScan(ids, bulk) {
        const requested = ids.filter(id => !pendingTags.includes(id))
        if (bulk)
            bulkTags = ids
        pendingTags = pendingTags.concat(requested)
        for (const id of requested)
            apiManager.fetchTags(id)
    }

    function openEditor(id) {
        editorId = id
        editorOpen = true
    }

    function closeEditor() {
        apiManager.cancelTagsDiscovery()
        editorOpen = false
        editorId = ""
        refreshSource()
    }

    Keys.onEscapePressed: event => {
        if (editorOpen)
            closeEditor()
        else if (sourceId)
            selectSource("")
        else
            event.accepted = false
    }

    onVisibleChanged: {
        if (!visible && editorOpen)
            closeEditor()
    }

    Connections {
        target: settingsManager
        function onCustomApisChanged() { root.refreshSource() }
        function onProviderSettingsChanged() { root.refreshSource() }
        function onApiNsfwChanged(apiId) {
            if (apiId === root.sourceId)
                root.refreshSource()
        }
        function onCategoriesChanged(apiId) {
            if (apiId === root.sourceId)
                root.refreshSource()
        }
    }

    Connections {
        target: apiManager
        function onTagsRequestFinished(apiId) {
            root.pendingTags = root.pendingTags.filter(id => id !== apiId)
            root.bulkTags = root.bulkTags.filter(id => id !== apiId)
            if (apiId === root.sourceId)
                root.refreshSource()
        }
    }

    Rectangle {
        anchors.fill: parent
        color: root.themeRef.background
    }

    ColumnLayout {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.topMargin: root.short ? 10 : root.gutter
        anchors.bottomMargin: root.short ? 6 : root.gutter
        width: Math.min(1136, parent.width - 2 * root.gutter)
        spacing: root.wide ? 22 : root.short ? 8 : 12

        Components.SectionHeading {
            Layout.fillWidth: true
            themeRef: root.themeRef
            title: qsTr("Settings")
            compact: root.short
            description: root.short ? "" : qsTr("Manage appearance, image sources, and local storage.")
        }

        GridLayout {
            id: workspace
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: root.wide ? 2 : 1
            columnSpacing: 24
            rowSpacing: root.short ? 8 : 14

            Rectangle {
                Layout.alignment: Qt.AlignTop
                Layout.fillWidth: !root.wide
                Layout.preferredWidth: root.wide ? 204 : 1
                implicitHeight: navigation.implicitHeight + 12
                color: root.themeRef.surface
                radius: root.themeRef.radiusLg
                border.color: root.themeRef.border

                GridLayout {
                    id: navigation
                    x: 6
                    y: 6
                    width: parent.width - 12
                    columns: root.wide ? 1 : root.sections.length
                    columnSpacing: 4
                    rowSpacing: 3

                    Repeater {
                        model: root.sections
                        ActionButton {
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredWidth: root.wide ? implicitWidth : 1
                            alignLeft: root.wide
                            leftPadding: root.wide ? 10 : 4
                            rightPadding: leftPadding
                            iconName: root.wide || root.width >= 540 ? modelData.icon : ""
                            text: modelData.name
                            selected: root.currentSection === modelData.id
                            onClicked: {
                                if (root.currentSection !== modelData.id || root.sourceId || root.editorOpen)
                                    root.openSection(modelData.id)
                            }
                        }
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 0

                Flickable {
                    id: pageScroll
                    anchors.fill: parent
                    visible: !root.editorOpen
                    clip: true
                    contentWidth: width
                    contentHeight: content.height
                    boundsBehavior: Flickable.StopAtBounds
                    flickableDirection: Flickable.VerticalFlick

                    Controls.ScrollBar.vertical: Controls.ScrollBar {
                        policy: Controls.ScrollBar.AsNeeded
                    }

                    ColumnLayout {
                        id: content
                        width: Math.min(820, Math.max(0, pageScroll.width - 10))
                        spacing: 18

                        Controls.Label {
                            Layout.fillWidth: true
                            text: root.sections.find(section => section.id === root.currentSection).name
                            visible: root.wide && !root.sourceId
                            color: root.themeRef.textPrimary
                            font.pixelSize: 22
                            font.weight: Font.DemiBold
                            Accessible.role: Accessible.Heading
                        }

                        Components.ProgressIndicator {
                            Layout.fillWidth: true
                            themeRef: root.themeRef
                            isActive: progressManager.isActive
                            progress: progressManager.progress
                            operationName: progressManager.currentOperation
                            statusText: progressManager.statusText
                        }

                        Loader {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            sourceComponent: root.currentSection === "general" ? generalPage
                                             : root.currentSection === "storage" ? storagePage
                                             : root.sourceId ? sourcePage : sourcesPage
                        }

                        Item { Layout.preferredHeight: 5 }
                    }
                }

                Rectangle {
                    anchors.fill: parent
                    visible: root.editorOpen
                    color: root.themeRef.surface
                    border.color: root.themeRef.border
                    radius: root.themeRef.radiusLg

                    Loader {
                        anchors.fill: parent
                        active: root.editorOpen

                        sourceComponent: Components.ApiEditor {
                            themeRef: root.themeRef
                            apiManager: root.apiManagerRef

                            Component.onCompleted: {
                                const entry = root.editorId ? root.apiManagerRef.getProviderInfo(root.editorId) : null
                                if (entry)
                                    startEditing(root.editorId, entry.name, entry.baseUrl)
                                else
                                    startAdding()
                            }

                            onSaveRequested: config => {
                                root.track(root.editorId ? "API updated" : "API added",
                                           { apiId: root.editorId, apiName: config.name })
                                root.closeEditor()
                            }
                            onCancelRequested: root.closeEditor()
                        }
                    }
                }
            }
        }
    }

    readonly property var apiManagerRef: apiManager

    function track(action, fields) {
        userActionTracker?.recordUserAction(action, Object.assign({ type: "SettingsChange" }, fields))
    }

    Component {
        id: generalPage

        ColumnLayout {
            spacing: 18

            SettingsGroup {
                title: qsTr("Appearance")

                SettingRow {
                    title: qsTr("Theme")
                    control: GridLayout {
                        columns: 2
                        columnSpacing: 6

                        Repeater {
                            model: root.themeRef.availableThemes
                            ActionButton {
                                required property var modelData
                                Layout.fillWidth: true
                                iconName: modelData.isDark ? "moon" : "sun"
                                text: modelData.isDark ? qsTr("Dark") : qsTr("Light")
                                outlined: true
                                selected: root.themeRef.currentThemeId === modelData.id
                                onClicked: {
                                    root.track("Theme changed", { theme: modelData.id })
                                    root.themeRef.setTheme(modelData.id)
                                }
                            }
                        }
                    }
                }

                SettingRow {
                    id: reduceMotion
                    title: qsTr("Reduce motion")
                    subtitle: root.themeRef.systemReducedMotion ? qsTr("Reduced motion is enabled in your system settings.")
                              : qsTr("Limit interface animation and automatic GIF playback.")
                    alignCompactRight: true
                    control: SwitchControl {
                        text: reduceMotion.title
                        checked: settingsManager.reducedMotion
                        onToggled: settingsManager.reducedMotion = checked
                    }
                }

                SettingRow {
                    id: animateHome
                    title: qsTr("Animate home artwork")
                    subtitle: qsTr("Slowly zoom the cover while Home is visible.")
                    alignCompactRight: true
                    control: SwitchControl {
                        text: animateHome.title
                        checked: settingsManager.animateHomeArtwork
                        enabled: root.themeRef.motionEnabled
                        onToggled: settingsManager.animateHomeArtwork = checked
                    }
                }

                SettingRow {
                    title: qsTr("Language")
                    control: ChoiceBox {
                        Accessible.name: qsTr("Language")
                        model: settingsManager.getAvailableLanguages().map(code => ({
                            value: code, label: code === "auto" ? qsTr("Auto") : settingsManager.getLanguageName(code)
                        }))
                        settingValue: settingsManager.language
                        onActivated: {
                            root.track("Language changed", { language: currentValue })
                            settingsManager.language = currentValue
                        }
                    }
                }
            }

            SettingsGroup {
                title: qsTr("Display")

                SettingRow {
                    title: qsTr("Image size")
                    subtitle: qsTr("Size of images in gallery")
                    control: ChoiceBox {
                        Accessible.name: qsTr("Image size")
                        model: [
                            { value: "small", label: qsTr("Small") },
                            { value: "medium", label: qsTr("Medium") },
                            { value: "large", label: qsTr("Large") }
                        ]
                        settingValue: settingsManager.imageSize
                        onActivated: {
                            root.track("Image size changed", { size: currentValue })
                            settingsManager.imageSize = currentValue
                        }
                    }
                }

                SettingRow {
                    id: autoplay
                    title: qsTr("Autoplay GIF")
                    subtitle: qsTr("Automatically play GIF animations")
                    alignCompactRight: true
                    control: SwitchControl {
                        text: autoplay.title
                        checked: settingsManager.autoplayGif
                        onToggled: settingsManager.autoplayGif = checked
                    }
                }

                SettingRow {
                    id: slideshow
                    title: qsTr("Slideshow")
                    subtitle: qsTr("Automatically switch images")
                    alignCompactRight: true
                    control: SwitchControl {
                        text: slideshow.title
                        checked: settingsManager.slideshowEnabled
                        onToggled: settingsManager.slideshowEnabled = checked
                    }
                }

                SettingRow {
                    visible: settingsManager.slideshowEnabled
                    title: qsTr("Slideshow Interval")
                    control: ChoiceBox {
                        Accessible.name: qsTr("Slideshow Interval")
                        model: [3, 5, 10, 15, 30].map(value => ({ value: value, label: qsTr("%1 s").arg(value) }))
                        settingValue: settingsManager.slideshowInterval
                        fallbackLabel: qsTr("%1 s").arg(settingValue)
                        onActivated: {
                            root.track("Slideshow interval changed", { interval: currentValue })
                            settingsManager.slideshowInterval = currentValue
                        }
                    }
                }
            }
        }
    }

    Component {
        id: sourcesPage

        ColumnLayout {
            spacing: 18

            SettingsGroup {
                title: qsTr("API Sources")
                action: ActionButton {
                    iconName: "add"
                    text: qsTr("Add")
                    primary: true
                    onClicked: root.openEditor("")
                }

                Repeater {
                    model: apiModel

                    SourceRow {
                        required property var model
                        required property int index
                        title: model.name
                        subtitle: model.url
                        providerEnabled: model.enabled
                        onOpenRequested: root.selectSource(model.apiId)
                        onEnabledChangedByUser: enabled => {
                            root.track("API enabled state changed", { apiId: model.apiId, enabled: enabled })
                            apiModel.setEnabled(index, enabled)
                        }
                    }
                }
            }

            SettingsGroup {
                title: qsTr("Tag Auto-Scan")

                SettingRow {
                    id: autoScan
                    title: qsTr("Enable Auto-Scan")
                    subtitle: qsTr("Periodically check APIs for new tags")
                    alignCompactRight: true
                    control: SwitchControl {
                        text: autoScan.title
                        checked: settingsManager.autoScanTags
                        onToggled: {
                            root.track("Tag auto-scan toggled", { enabled: checked })
                            settingsManager.autoScanTags = checked
                        }
                    }
                }

                SettingRow {
                    visible: settingsManager.autoScanTags
                    title: qsTr("Scan interval")
                    control: ChoiceBox {
                        Accessible.name: qsTr("Scan interval")
                        model: [6, 12, 24, 48, 72].map(value => ({ value: value, label: qsTr("%1 h").arg(value) }))
                        settingValue: settingsManager.autoScanTagsInterval
                        fallbackLabel: qsTr("%1 h").arg(settingValue)
                        onActivated: {
                            root.track("Tag scan interval changed", { interval: currentValue })
                            settingsManager.autoScanTagsInterval = currentValue
                        }
                    }
                }

                SettingRow {
                    title: qsTr("Manual scan")
                    subtitle: qsTr("Checks enabled sources that support tag discovery.")
                    control: ActionButton {
                        readonly property var scanIds: {
                            if (!apiModel.count)
                                return []
                            return settingsManager.getAllProviders()
                                .filter(entry => entry.enabled && entry.supportsTagsFetch)
                                .map(entry => entry.id)
                        }
                        text: root.bulkTags.length ? qsTr("Scanning...") : qsTr("Scan all")
                        iconName: "refresh"
                        outlined: true
                        enabled: scanIds.length > 0 && !root.bulkTags.length
                        onClicked: {
                            root.track("Manual tags scan for all providers started", { type: "ApiRequest" })
                            root.startScan(scanIds, true)
                        }
                    }
                }
            }
        }
    }

    Component {
        id: sourcePage

        ColumnLayout {
            spacing: 18

            ActionButton {
                iconName: "back"
                text: qsTr("All sources")
                alignLeft: true
                onClicked: root.selectSource("")
            }

            Controls.Label {
                Layout.fillWidth: true
                text: root.provider.name ?? ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: root.themeRef.textPrimary
                font.pixelSize: 22
                font.weight: Font.DemiBold
                Accessible.role: Accessible.Heading
            }

            SettingsGroup {
                title: qsTr("Connection")
                showAction: !root.provider.isBuiltIn || root.provider.requiresAuth
                action: ActionButton {
                    text: root.provider.isBuiltIn ? qsTr("Authentication") : qsTr("Edit")
                    iconName: "edit"
                    outlined: true
                    onClicked: root.openEditor(root.sourceId)
                }

                SettingRow {
                    title: qsTr("Base URL")
                    subtitle: root.provider.baseUrl ?? ""
                }

                SettingRow {
                    title: qsTr("Endpoint")
                    subtitle: root.provider.imageEndpoint ?? ""
                    visible: !!subtitle
                }

                SettingRow {
                    title: qsTr("JSON Path")
                    subtitle: root.provider.imageUrlPath ?? ""
                    visible: !!subtitle
                }

                SettingRow {
                    title: qsTr("Authentication")
                    subtitle: root.provider.authType ?? qsTr("None")
                    visible: !!root.provider.requiresAuth
                }

                SettingRow {
                    id: adult
                    visible: !!root.provider.supportsNsfw
                    title: qsTr("NSFW Content")
                    subtitle: qsTr("Enable adult content for this API")
                    alignCompactRight: true
                    control: SwitchControl {
                        text: adult.title
                        checked: root.allowNsfw
                        onToggled: {
                            root.track("API NSFW toggled", { apiId: root.sourceId, enabled: checked })
                            settingsManager.setApiNsfwEnabled(root.sourceId, checked)
                        }
                    }
                }
            }

            SettingsGroup {
                visible: root.categories.length > 0 || !!root.provider.supportsTagsFetch
                title: qsTr("Categories")

                SettingRow {
                    visible: !!root.provider.supportsTagsFetch
                    title: qsTr("Tag discovery")
                    subtitle: root.lastScan > 0
                        ? qsTr("Last scan: %1").arg(Qt.formatDateTime(new Date(root.lastScan), Locale.ShortFormat))
                        : qsTr("Tags not scanned yet")
                    control: ActionButton {
                        iconName: "refresh"
                        text: root.pendingTags.includes(root.sourceId) ? qsTr("Scanning...") : qsTr("Scan")
                        outlined: true
                        enabled: !root.pendingTags.includes(root.sourceId)
                        onClicked: {
                            root.track("Manual tags scan started", { type: "ApiRequest", apiId: root.sourceId })
                            root.startScan([root.sourceId], false)
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.margins: 14
                    spacing: 12
                    visible: root.categories.length > 0

                    Flow {
                        id: selectionTools
                        Layout.fillWidth: true
                        Layout.preferredHeight: implicitHeight
                        spacing: 6

                        ActionButton {
                            text: qsTr("Select all")
                            outlined: true
                            onClicked: settingsManager.setEnabledCategories(root.sourceId, [])
                        }

                        ActionButton {
                            text: qsTr("Clear selection")
                            outlined: true
                            onClicked: settingsManager.setEnabledCategories(root.sourceId, ["__none__"])
                        }
                    }

                    Flow {
                        id: tagsFlow
                        Layout.fillWidth: true
                        Layout.preferredHeight: implicitHeight
                        spacing: 6

                        Repeater {
                            model: root.categories
                            ActionButton {
                                required property string modelData
                                width: Math.min(implicitWidth, tagsFlow.width)
                                text: modelData
                                selected: !root.selectedCategories.length || root.selectedCategories.includes(modelData)
                                outlined: true
                                Controls.ToolTip.visible: hovered && implicitWidth > width
                                Controls.ToolTip.text: text
                                onClicked: {
                                    root.track("API category toggled", {
                                        apiId: root.sourceId, category: modelData, enabled: !selected
                                    })
                                    settingsManager.setCategoryEnabled(root.sourceId, modelData, !selected)
                                }
                            }
                        }
                    }
                }
            }

            SettingsGroup {
                title: qsTr("Remove source")
                visible: !root.provider.isBuiltIn

                SettingRow {
                    title: qsTr("Remove API")
                    control: ActionButton {
                        text: qsTr("Remove")
                        iconName: "delete"
                        outlined: true
                        destructive: true
                        onClicked: root.confirm(SettingsPage.RemoveSource)
                    }
                }
            }
        }
    }

    Component {
        id: storagePage

        ColumnLayout {
            id: storage
            spacing: 18
            property var overview: ({})
            property bool reading: false
            property bool pending: false

            function scheduleRead() {
                if (!visible)
                    return
                if (reading)
                    pending = true
                else
                    refreshTimer.restart()
            }

            Component.onCompleted: scheduleRead()
            onVisibleChanged: scheduleRead()
            Timer {
                id: refreshTimer
                interval: 120
                onTriggered: {
                    if (storage.visible) {
                        storage.reading = true
                        cacheManager.requestCacheOverview()
                    }
                }
            }

            Connections {
                target: cacheManager
                function onDiskCacheSizeChanged() { storage.scheduleRead() }
                function onTemporaryCacheSizeChanged() { storage.scheduleRead() }
                function onCacheOverviewReady(result) {
                    storage.overview = result
                    storage.reading = false
                    if (storage.pending) {
                        storage.pending = false
                        storage.scheduleRead()
                    }
                }
            }

            SettingsGroup {
                title: qsTr("Cache")

                SettingRow {
                    title: qsTr("Saved images")
                    subtitle: root.cacheSummary(storage.overview.savedCount, storage.overview.savedMiB)
                    control: ActionButton {
                        text: qsTr("Clear saved images")
                        iconName: "delete"
                        outlined: true
                        destructive: true
                        enabled: !progressManager.isActive && storage.overview.savedCount > 0
                        onClicked: root.confirm(SettingsPage.ClearSaved)
                    }
                }

                Components.UsageBar {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 12
                    visible: storage.overview.savedLimitMiB !== undefined
                    themeRef: root.themeRef
                    to: Math.max(1, storage.overview.savedLimitMiB ?? 1)
                    value: storage.overview.savedMiB ?? 0
                    Accessible.name: qsTr("Saved cache usage")
                }

                SettingRow {
                    title: qsTr("Gallery cache")
                    subtitle: root.cacheSummary(storage.overview.temporaryCount, storage.overview.temporaryMiB)
                    control: ActionButton {
                        text: qsTr("Clear gallery cache")
                        iconName: "delete"
                        outlined: true
                        destructive: true
                        enabled: !progressManager.isActive && storage.overview.temporaryCount > 0
                        onClicked: root.confirm(SettingsPage.ClearTemporary)
                    }
                }

                Components.UsageBar {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 12
                    visible: storage.overview.temporaryLimitMiB !== undefined
                    themeRef: root.themeRef
                    to: Math.max(1, storage.overview.temporaryLimitMiB ?? 1)
                    value: storage.overview.temporaryMiB ?? 0
                    Accessible.name: qsTr("Gallery cache usage")
                }

                SettingRow {
                    title: qsTr("Total loaded")
                    subtitle: Number(imageModel.catalogueCount).toLocaleString(Qt.locale(), "f", 0)
                }

                SettingRow {
                    title: qsTr("Clear all caches")
                    subtitle: qsTr("Delete saved copies and temporary previews.")
                    control: ActionButton {
                        text: qsTr("Clear all")
                        iconName: "delete"
                        outlined: true
                        destructive: true
                        enabled: !progressManager.isActive && (storage.overview.savedCount > 0
                                                              || storage.overview.temporaryCount > 0)
                        onClicked: root.confirm(SettingsPage.ClearAll)
                    }
                }
            }
        }
    }

    function cacheSummary(count: var, capacity: var): string {
        if (count === undefined)
            return qsTr("Reading cache…")
        return qsTr("Images: %1 · %2 MB").arg(Number(count).toLocaleString(Qt.locale(), "f", 0))
                                       .arg(Number(capacity).toLocaleString(Qt.locale(), "f", 2))
    }

    property bool allowNsfw: false

    function confirm(action) {
        confirmationAction = action
        confirmation.open()
    }

    Components.ConfirmDialog {
        id: confirmation
        themeRef: root.themeRef
        title: root.confirmationAction === SettingsPage.RemoveSource ? qsTr("Remove source") : qsTr("Clear cache")
        message: root.confirmationAction === SettingsPage.RemoveSource
                     ? qsTr("Remove %1 from your image sources?").arg(root.provider.name ?? "")
                 : root.confirmationAction === SettingsPage.ClearSaved ? qsTr("Delete local copies of cached images?")
                 : root.confirmationAction === SettingsPage.ClearTemporary ? qsTr("Delete temporary previews from the gallery cache?")
                 : qsTr("Delete all locally saved images and gallery previews?")
        cancelText: qsTr("Cancel")
        confirmText: root.confirmationAction === SettingsPage.RemoveSource ? qsTr("Remove") : qsTr("Clear")

        onAccepted: {
            if (root.confirmationAction === SettingsPage.ClearSaved) {
                root.track("Database cache clear requested")
                cacheManager.clearDiskCacheAsync()
            } else if (root.confirmationAction === SettingsPage.ClearTemporary) {
                root.track("Temporary cache clear requested")
                imageManager.clearTemporaryCache()
            } else if (root.confirmationAction === SettingsPage.ClearAll) {
                root.track("All cache cleanup requested")
                imageManager.clearCache()
            } else if (root.confirmationAction === SettingsPage.RemoveSource) {
                for (let index = 0; index < apiModel.count; ++index) {
                    if (apiModel.getApi(index).id === root.sourceId) {
                        root.track("API removed", { apiId: root.sourceId })
                        apiModel.removeApi(index)
                        break
                    }
                }
            }
        }
    }

    component SettingsGroup: Rectangle {
        id: group

        required property string title
        property alias action: actionLoader.sourceComponent
        property bool showAction: true
        default property alias settings: rows.data

        Layout.fillWidth: true
        Layout.minimumWidth: 0
        implicitHeight: groupLayout.implicitHeight
        color: root.themeRef.surface
        border.color: root.themeRef.border
        radius: root.themeRef.radiusLg

        ColumnLayout {
            id: groupLayout
            width: parent.width
            spacing: 0

            RowLayout {
                Layout.fillWidth: true
                Layout.margins: 14
                spacing: 10

                Controls.Label {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: group.title
                    wrapMode: Text.Wrap
                    color: root.themeRef.textPrimary
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    Accessible.role: Accessible.Heading
                }

                Loader {
                    id: actionLoader
                    active: group.showAction && sourceComponent !== null
                    visible: active
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.leftMargin: 1
                Layout.rightMargin: 1
                Layout.preferredHeight: 1
                color: root.themeRef.divider
            }

            ColumnLayout {
                id: rows
                Layout.fillWidth: true
                spacing: 0
            }
        }
    }

    component SettingRow: ColumnLayout {
        id: setting

        required property string title
        property string subtitle: ""
        property alias control: controlLoader.sourceComponent
        property bool alignCompactRight: false

        Layout.fillWidth: true
        Layout.minimumWidth: 0
        spacing: 0

        GridLayout {
            id: grid
            readonly property bool stacked: !setting.alignCompactRight && width < 390

            Layout.fillWidth: true
            Layout.margins: 14
            Layout.minimumWidth: 0
            columns: stacked ? 1 : 2
            columnSpacing: 14
            rowSpacing: 8

            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 3

                Controls.Label {
                    Layout.fillWidth: true
                    text: setting.title
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: root.themeRef.textPrimary
                    font.pixelSize: 14
                    font.weight: Font.Medium
                }

                Controls.Label {
                    Layout.fillWidth: true
                    visible: !!setting.subtitle
                    text: setting.subtitle
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: root.themeRef.textSecondary
                    font.pixelSize: 12
                }
            }

            Loader {
                id: controlLoader
                active: sourceComponent !== null
                visible: active
                Layout.fillWidth: grid.stacked
                Layout.minimumWidth: 0
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            Layout.preferredHeight: 1
            visible: setting.parent.visibleChildren[setting.parent.visibleChildren.length - 1] !== setting
            color: root.themeRef.divider
        }
    }

    component ActionButton: Components.AppButton {
        themeRef: root.themeRef
        property bool outlined: false
        quiet: !outlined
        implicitHeight: 38
    }

    component SwitchControl: Components.ToggleSwitch {
        themeRef: root.themeRef
    }

    component ChoiceBox: Controls.ComboBox {
        id: choice
        required property var settingValue
        property string fallbackLabel: ""

        implicitWidth: 176
        implicitHeight: 36
        leftPadding: 10
        rightPadding: 28
        hoverEnabled: true
        textRole: "label"
        valueRole: "value"
        currentIndex: !model ? -1 : model.findIndex(entry => entry.value === settingValue)
        displayText: currentIndex < 0 ? fallbackLabel : currentText
        palette.window: root.themeRef.surface
        palette.base: root.themeRef.surface
        palette.highlight: root.themeRef.accent
        palette.highlightedText: root.themeRef.textOnAccent
        palette.text: root.themeRef.textPrimary
        palette.buttonText: root.themeRef.textPrimary

        contentItem: Controls.Label {
            text: choice.displayText
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
            color: root.themeRef.textPrimary
            font.pixelSize: 13
        }

        indicator: Components.Icon {
            x: choice.width - size - 9
            y: (choice.height - size) / 2
            source: "resources/icons/chevron-down.svg"
            size: 16
            color: root.themeRef.textSecondary
        }

        background: Rectangle {
            radius: root.themeRef.radiusMd
            color: choice.down ? root.themeRef.surfaceActive
                 : choice.hovered ? root.themeRef.surfaceHover : root.themeRef.background
            border.width: choice.visualFocus ? 2 : 1
            border.color: choice.visualFocus ? root.themeRef.borderFocus : root.themeRef.border
        }
    }

    component SourceRow: ColumnLayout {
        id: row
        required property string title
        required property string subtitle
        required property bool providerEnabled
        signal openRequested()
        signal enabledChangedByUser(bool enabled)

        Layout.fillWidth: true
        Layout.minimumWidth: 0
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 7
            Layout.rightMargin: 14
            Layout.topMargin: 4
            Layout.bottomMargin: 4
            spacing: 10

            Controls.Button {
                id: openButton
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                implicitHeight: 54
                horizontalPadding: 8
                text: row.title
                hoverEnabled: true
                onClicked: row.openRequested()

                background: Rectangle {
                    radius: root.themeRef.radiusMd
                    color: openButton.down ? root.themeRef.surfaceActive
                         : openButton.hovered ? root.themeRef.surfaceHover : "transparent"
                    border.width: openButton.visualFocus ? 2 : 0
                    border.color: root.themeRef.borderFocus
                }

                contentItem: RowLayout {
                    spacing: 10

                    Components.Icon {
                        size: 17
                        source: "resources/icons/link.svg"
                        color: root.themeRef.textSecondary
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 3

                        Controls.Label {
                            Layout.fillWidth: true
                            text: row.title
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            color: root.themeRef.textPrimary
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            text: row.subtitle
                            textFormat: Text.PlainText
                            elide: Text.ElideMiddle
                            color: root.themeRef.textSecondary
                            font.pixelSize: 12
                        }
                    }

                    Components.Icon {
                        size: 16
                        source: "resources/icons/chevron-right.svg"
                        color: root.themeRef.textMuted
                    }
                }
            }

            SwitchControl {
                text: qsTr("Enable %1").arg(row.title)
                checked: row.providerEnabled
                onToggled: row.enabledChangedByUser(checked)
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            Layout.preferredHeight: 1
            visible: row.parent.visibleChildren[row.parent.visibleChildren.length - 1] !== row
            color: root.themeRef.divider
        }
    }
}
