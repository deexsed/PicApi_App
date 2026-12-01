import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects

Rectangle {
    id: root
    color: themeRef.transparent
    
    required property QtObject themeRef
    required property var apiManager
    property string editingId: ""
    property bool isEditing: editingId.length > 0
    property bool isBuiltIn: false
    
    signal saveRequested(var apiConfig)
    signal cancelRequested()
    
    function startEditing(apiId, name, url) {
        const info = apiManager.getProviderInfo(apiId)
        editingId = apiId
        isBuiltIn = info.isBuiltIn || false
        nameField.text = info.name || name
        baseUrlField.text = info.baseUrl || url
        endpointField.text = info.imageEndpoint || "/{category}"
        imagePathField.text = info.imageUrlPath || "url"
        categoriesField.text = (info.categories || []).join(", ")
        supportsNsfwSwitch.checked = info.supportsNsfw || false
        
        // Auth
        let authType = info.authType || "No authentication"
        for (let i = 0; i < authTypeCombo.model.length; i++) {
            if (authTypeCombo.model[i] === authType) {
                authTypeCombo.currentIndex = i
                break
            }
        }
        
        const basicAuth = authTypeCombo.currentIndex === 4
        apiKeyField.text = (basicAuth ? apiManager.getUsername(apiId) : apiManager.getApiKey(apiId)) || ""
        passwordField.text = basicAuth ? (apiManager.getPassword(apiId) || "") : ""
    }
    
    function startAdding() {
        editingId = ""
        isBuiltIn = false
        clearFields()
    }
    
    function clearFields() {
        nameField.text = ""
        baseUrlField.text = ""
        endpointField.text = "/{category}"
        imagePathField.text = "url"
        categoriesField.text = ""
        supportsNsfwSwitch.checked = false
        authTypeCombo.currentIndex = 0
        apiKeyField.text = ""
        passwordField.text = ""
        
        // Reset auto-detect state
        if (autoDetectBtn) {
            autoDetectBtn.isSearching = false
            autoDetectBtn.progress = 0
            autoDetectBtn.total = 0
        }
        if (autoDetectStatus) {
            autoDetectStatus.text = ""
        }
        if (tagsEndpointSuggestion) {
            tagsEndpointSuggestion.visible = false
            tagsEndpointSuggestion.text = ""
        }
    }
    
    function clear() {
        editingId = ""
        isBuiltIn = false
        clearFields()
    }
    
    Flickable {
        anchors.fill: parent
        anchors.margins: themeRef.spacingLg
        contentHeight: contentColumn.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        
        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
        }
        
        ColumnLayout {
            id: contentColumn
            width: parent.width
            spacing: themeRef.spacingLg
            
            // Header
            Row {
                spacing: themeRef.spacingMd
                
                Icon {
                    size: themeRef.iconLg
                    source: root.isEditing ? "resources/icons/edit.svg" : "resources/icons/add.svg"
                    color: themeRef.accent
                    anchors.verticalCenter: parent.verticalCenter
                }
                
                Column {
                    spacing: themeRef.spacingXxs
                    
                    Text {
                        text: root.isEditing ? qsTr("Edit API") : qsTr("Add API")
                        color: themeRef.textPrimary
                        font.pixelSize: themeRef.fontSizeXl
                        font.bold: true
                        font.family: themeRef.fontDisplay
                    }
                    
                    Text {
                        text: root.isEditing 
                            ? (root.isBuiltIn ? qsTr("Configure built-in API") : qsTr("Modify custom API"))
                            : qsTr("Add a new image source")
                        color: themeRef.textMuted
                        font.pixelSize: themeRef.fontSizeSm
                        font.family: themeRef.fontSecondary
                    }
                }
            }
            
            // Separator
            Rectangle {
                Layout.fillWidth: true
                height: themeRef.separatorWidth
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: themeRef.accent }
                    GradientStop { position: 0.5; color: themeRef.border }
                    GradientStop { position: 1.0; color: themeRef.transparent }
                }
                opacity: themeRef.opacityDisabled
            }
            
            // ========== Basic Info Section ==========
            SectionHeader {
                title: qsTr("Basic Info")
                icon: "resources/icons/info.svg"
            }
            
            // Name field
            FieldGroup {
                Layout.fillWidth: true
                label: qsTr("Name")
                
                TextField {
                    id: nameField
                    Layout.fillWidth: true
                    Layout.preferredHeight: themeRef.inputHeight
                    enabled: !root.isBuiltIn
                    
                    placeholderText: qsTr("My Custom API")
                    placeholderTextColor: themeRef.textMuted
                    color: themeRef.textPrimary
                    font.pixelSize: themeRef.fontSizeMd
                    font.family: themeRef.fontSecondary
                    
                    background: Rectangle {
                        color: nameField.enabled ? themeRef.surface : themeRef.backgroundTertiary
                        radius: themeRef.radiusMd
                        border.width: nameField.activeFocus ? 2 : 1
                        border.color: nameField.activeFocus ? themeRef.accent : themeRef.border
                    }
                    
                    leftPadding: themeRef.spacingMd
                    rightPadding: themeRef.spacingMd
                }
            }
            
            // Base URL
            FieldGroup {
                Layout.fillWidth: true
                label: qsTr("Base URL")
                hint: qsTr("API server address")
                
                TextField {
                    id: baseUrlField
                    Layout.fillWidth: true
                    Layout.preferredHeight: themeRef.inputHeight
                    enabled: !root.isBuiltIn
                    
                    placeholderText: "https://api.example.com"
                    placeholderTextColor: themeRef.textMuted
                    color: themeRef.textPrimary
                    font.pixelSize: themeRef.fontSizeMd
                    font.family: themeRef.fontMono
                    
                    background: Rectangle {
                        color: baseUrlField.enabled ? themeRef.surface : themeRef.backgroundTertiary
                        radius: themeRef.radiusMd
                        border.width: baseUrlField.activeFocus ? 2 : 1
                        border.color: baseUrlField.activeFocus ? themeRef.accent : themeRef.border
                    }
                    
                    leftPadding: themeRef.spacingMd
                    rightPadding: themeRef.spacingMd
                }
            }
            
            // ========== Endpoint Section ==========
            SectionHeader {
                title: qsTr("Endpoint Configuration")
                icon: "resources/icons/link.svg"
            }
            
            // Image Endpoint
            FieldGroup {
                Layout.fillWidth: true
                label: qsTr("Image Endpoint")
                hint: qsTr("Use {type}, {category}, {tag}, {count} as placeholders")
                
                TextField {
                    id: endpointField
                    Layout.fillWidth: true
                    Layout.preferredHeight: themeRef.inputHeight
                    enabled: !root.isBuiltIn
                    
                    placeholderText: "/{type}/{category}"
                    placeholderTextColor: themeRef.textMuted
                    color: themeRef.textPrimary
                    font.pixelSize: themeRef.fontSizeMd
                    font.family: themeRef.fontMono
                    
                    background: Rectangle {
                        color: endpointField.enabled ? themeRef.surface : themeRef.backgroundTertiary
                        radius: themeRef.radiusMd
                        border.width: endpointField.activeFocus ? 2 : 1
                        border.color: endpointField.activeFocus ? themeRef.accent : themeRef.border
                    }
                    
                    leftPadding: themeRef.spacingMd
                    rightPadding: themeRef.spacingMd
                }
            }
            
            // Image URL Path in JSON
            FieldGroup {
                Layout.fillWidth: true
                label: qsTr("Image URL Path")
                hint: qsTr("JSON path to image URL (e.g. 'url', 'data.image', 'results[0].url')")
                
                TextField {
                    id: imagePathField
                    Layout.fillWidth: true
                    Layout.preferredHeight: themeRef.inputHeight
                    enabled: !root.isBuiltIn
                    
                    placeholderText: "url"
                    placeholderTextColor: themeRef.textMuted
                    color: themeRef.textPrimary
                    font.pixelSize: themeRef.fontSizeMd
                    font.family: themeRef.fontMono
                    
                    background: Rectangle {
                        color: imagePathField.enabled ? themeRef.surface : themeRef.backgroundTertiary
                        radius: themeRef.radiusMd
                        border.width: imagePathField.activeFocus ? 2 : 1
                        border.color: imagePathField.activeFocus ? themeRef.accent : themeRef.border
                    }
                    
                    leftPadding: themeRef.spacingMd
                    rightPadding: themeRef.spacingMd
                }
            }
            
            // ========== Categories Section ==========
            SectionHeader {
                title: qsTr("Categories")
                icon: "resources/icons/tag.svg"
            }
            
            // Categories list
            FieldGroup {
                Layout.fillWidth: true
                label: qsTr("Available Categories")
                hint: qsTr("Auto-detect or enter comma-separated list")
                
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: themeRef.spacingSm
                    
                    // Auto-detect button
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: themeRef.spacingSm
                        visible: !root.isBuiltIn
                        
                        Rectangle {
                            id: autoDetectBtn
                            Layout.fillWidth: true
                            height: themeRef.inputHeightSm
                            radius: themeRef.radiusSm
                            color: autoDetectArea.containsMouse ? themeRef.secondaryHover : themeRef.secondary
                            
                            property bool isSearching: false
                            property int progress: 0
                            property int total: 0
                            
                            MouseArea {
                                id: autoDetectArea
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                enabled: !parent.isSearching && baseUrlField.text.length > 0
                                onClicked: {
                                    if (apiManager && baseUrlField.text.length > 0) {
                                        parent.isSearching = true
                                        autoDetectStatus.text = qsTr("Searching...")
                                        apiManager.discoverTags(baseUrlField.text.trim())
                                    }
                                }
                            }
                            
                            Row {
                                anchors.centerIn: parent
                                spacing: themeRef.spacingSm
                                
                                Icon {
                                    size: themeRef.iconSm
                                    source: "resources/icons/search.svg"
                                    color: themeRef.textOnAccent
                                    anchors.verticalCenter: parent.verticalCenter
                                    
                                    RotationAnimation on rotation {
                                        running: autoDetectBtn.isSearching
                                        loops: Animation.Infinite
                                        from: 0
                                        to: 360
                                        duration: 1000
                                    }
                                }
                                
                                Text {
                                    text: autoDetectBtn.isSearching 
                                        ? qsTr("Searching") + " (" + autoDetectBtn.progress + "/" + autoDetectBtn.total + ")..."
                                        : qsTr("Auto-detect categories")
                                    color: themeRef.textOnAccent
                                    font.pixelSize: themeRef.fontSizeSm
                                    font.family: themeRef.fontSecondary
                                }
                            }
                            
                            Connections {
                                target: apiManager
                                
                                function onTagsDiscovered(baseUrl, tags, endpoint) {
                                    if (baseUrl === baseUrlField.text.trim().replace(/\/$/, "")) {
                                        autoDetectBtn.isSearching = false
                                        categoriesField.text = tags.join(", ")
                                        autoDetectStatus.text = qsTr("Found %1 categories at %2").arg(tags.length).arg(endpoint || "/")
                                        autoDetectStatus.color = themeRef.success
                                        
                                        // Also suggest the tags endpoint
                                        if (endpoint && endpoint.length > 0) {
                                            tagsEndpointSuggestion.text = qsTr("Detected tags endpoint: %1").arg(endpoint)
                                            tagsEndpointSuggestion.visible = true
                                        }
                                    }
                                }
                                
                                function onTagsDiscoveryFailed(baseUrl) {
                                    if (baseUrl === baseUrlField.text.trim().replace(/\/$/, "")) {
                                        autoDetectBtn.isSearching = false
                                        autoDetectStatus.text = qsTr("Could not auto-detect. Please enter manually.")
                                        autoDetectStatus.color = themeRef.warning
                                    }
                                }
                                
                                function onTagsDiscoveryProgress(baseUrl, current, total) {
                                    if (baseUrl === baseUrlField.text.trim().replace(/\/$/, "")) {
                                        autoDetectBtn.progress = current
                                        autoDetectBtn.total = total
                                    }
                                }
                            }
                        }
                        
                        Rectangle {
                            width: themeRef.buttonIconSize
                            height: themeRef.buttonIconSize
                            radius: themeRef.radiusSm
                            color: cancelDetectArea.containsMouse ? themeRef.error : themeRef.surface
                            border.width: themeRef.borderWidthThin
                            border.color: themeRef.border
                            visible: autoDetectBtn.isSearching
                            
                            MouseArea {
                                id: cancelDetectArea
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (apiManager) {
                                        apiManager.cancelTagsDiscovery()
                                        autoDetectBtn.isSearching = false
                                        autoDetectStatus.text = qsTr("Search cancelled")
                                        autoDetectStatus.color = themeRef.textMuted
                                    }
                                }
                            }
                            
                            Icon {
                                anchors.centerIn: parent
                                size: themeRef.iconSm
                                source: "resources/icons/close.svg"
                                color: cancelDetectArea.containsMouse ? themeRef.textOnAccent : themeRef.textSecondary
                            }
                        }
                    }
                    
                    // Status text
                    Text {
                        id: autoDetectStatus
                        Layout.fillWidth: true
                        text: ""
                        color: themeRef.textMuted
                        font.pixelSize: themeRef.fontSizeXs
                        font.family: themeRef.fontSecondary
                        font.italic: true
                        visible: text.length > 0
                        wrapMode: Text.Wrap
                    }
                    
                    // Detected endpoint suggestion
                    Text {
                        id: tagsEndpointSuggestion
                        Layout.fillWidth: true
                        text: ""
                        color: themeRef.secondary
                        font.pixelSize: themeRef.fontSizeXs
                        font.family: themeRef.fontMono
                        visible: false
                        wrapMode: Text.Wrap
                    }
                    
                    // Manual input
                    TextArea {
                        id: categoriesField
                        Layout.fillWidth: true
                        Layout.preferredHeight: themeRef.inputHeightXl
                        enabled: !root.isBuiltIn
                        wrapMode: TextArea.Wrap
                        
                        placeholderText: "waifu, neko, hug, kiss, pat"
                        placeholderTextColor: themeRef.textMuted
                        color: themeRef.textPrimary
                        font.pixelSize: themeRef.fontSizeMd
                        font.family: themeRef.fontMono
                        
                        background: Rectangle {
                            color: categoriesField.enabled ? themeRef.surface : themeRef.backgroundTertiary
                            radius: themeRef.radiusMd
                            border.width: categoriesField.activeFocus ? 2 : 1
                            border.color: categoriesField.activeFocus ? themeRef.accent : themeRef.border
                        }
                        
                        leftPadding: themeRef.spacingMd
                        rightPadding: themeRef.spacingMd
                        topPadding: themeRef.spacingSm
                        bottomPadding: themeRef.spacingSm
                    }
                }
            }
            
            // NSFW Support
            RowLayout {
                Layout.fillWidth: true
                spacing: themeRef.spacingMd
                
                Column {
                    spacing: themeRef.spacingXxs
                    
                    Text {
                        text: qsTr("Supports NSFW")
                        color: themeRef.textPrimary
                        font.pixelSize: themeRef.fontSizeMd
                        font.family: themeRef.fontSecondary
                    }
                    
                    Text {
                        text: qsTr("API can return adult content")
                        color: themeRef.textMuted
                        font.pixelSize: themeRef.fontSizeXs
                        font.family: themeRef.fontSecondary
                    }
                }
                
                Item { Layout.fillWidth: true }
                
                Switch {
                    id: supportsNsfwSwitch
                    enabled: !root.isBuiltIn
                    
                    indicator: Rectangle {
                        implicitWidth: 48
                        implicitHeight: 24
                        x: supportsNsfwSwitch.leftPadding
                        y: parent.height / 2 - height / 2
                        radius: themeRef.radiusLg
                        color: supportsNsfwSwitch.checked ? themeRef.accent : themeRef.backgroundTertiary
                        border.color: supportsNsfwSwitch.checked ? themeRef.accent : themeRef.border
                        
                        Rectangle {
                            x: supportsNsfwSwitch.checked ? parent.width - width - 2 : 2
                            y: 2
                            width: themeRef.iconSm
                            height: themeRef.iconSm
                            radius: themeRef.chipRadiusXxs
                            color: themeRef.textOnAccent
                            
                            Behavior on x { NumberAnimation { duration: 150 } }
                        }
                    }
                }
            }
            
            // ========== Authentication Section ==========
            SectionHeader {
                title: qsTr("Authentication")
                icon: "resources/icons/lock.svg"
            }
            
            // Auth Type
            FieldGroup {
                Layout.fillWidth: true
                label: qsTr("Authentication Type")
                
                ComboBox {
                    id: authTypeCombo
                    Layout.fillWidth: true
                    Layout.preferredHeight: themeRef.inputHeight
                    enabled: !root.isBuiltIn
                    
                    model: [
                        "No authentication",
                        "API Key (Header)",
                        "API Key (Query)",
                        "Bearer Token",
                        "Basic Auth"
                    ]
                    
                    background: Rectangle {
                        color: authTypeCombo.enabled ? themeRef.surface : themeRef.backgroundTertiary
                        radius: themeRef.radiusMd
                        border.width: themeRef.borderWidthThin
                        border.color: themeRef.border
                    }
                    
                    contentItem: Text {
                        leftPadding: themeRef.spacingMd
                        text: authTypeCombo.displayText
                        font.pixelSize: themeRef.fontSizeMd
                        font.family: themeRef.fontSecondary
                        color: themeRef.textPrimary
                        verticalAlignment: Text.AlignVCenter
                    }
                    
                    indicator: Icon {
                        x: authTypeCombo.width - width - themeRef.spacingMd
                        y: authTypeCombo.height / 2 - height / 2
                        size: themeRef.iconSm
                        source: "resources/icons/chevron-down.svg"
                        color: themeRef.textSecondary
                    }
                    
                    popup: Popup {
                        y: authTypeCombo.height + 4
                        width: authTypeCombo.width
                        implicitHeight: contentItem.implicitHeight
                        padding: themeRef.spacingXxs
                        
                        contentItem: ListView {
                            clip: true
                            implicitHeight: contentHeight
                            model: authTypeCombo.popup.visible ? authTypeCombo.delegateModel : null
                            currentIndex: authTypeCombo.highlightedIndex
                        }
                        
                        background: Rectangle {
                            color: themeRef.surface
                            border.color: themeRef.border
                            radius: themeRef.radiusMd
                        }
                    }
                    
                    delegate: ItemDelegate {
                        width: authTypeCombo.width
                        height: themeRef.inputHeight
                        
                        contentItem: Text {
                            text: modelData
                            color: highlighted ? themeRef.textOnAccent : themeRef.textPrimary
                            font.pixelSize: themeRef.fontSizeMd
                            font.family: themeRef.fontSecondary
                            verticalAlignment: Text.AlignVCenter
                        }
                        
                        background: Rectangle {
                            color: highlighted ? themeRef.accent : themeRef.transparent
                        }
                        
                        highlighted: authTypeCombo.highlightedIndex === index
                    }
                }
            }
            
            // API Key field (shown when auth is required)
            FieldGroup {
                Layout.fillWidth: true
                visible: authTypeCombo.currentIndex > 0
                label: authTypeCombo.currentIndex === 4 ? qsTr("Username") : qsTr("API Key / Token")
                hint: qsTr("Your authentication credentials (stored locally)")
                
                TextField {
                    id: apiKeyField
                    Layout.fillWidth: true
                    Layout.preferredHeight: themeRef.inputHeight
                    echoMode: showApiKey ? TextInput.Normal : TextInput.Password
                    
                    property bool showApiKey: false
                    
                    placeholderText: authTypeCombo.currentIndex === 4 ? qsTr("username") : qsTr("Enter your API key")
                    placeholderTextColor: themeRef.textMuted
                    color: themeRef.textPrimary
                    font.pixelSize: themeRef.fontSizeMd
                    font.family: themeRef.fontMono
                    
                    background: Rectangle {
                        color: themeRef.surface
                        radius: themeRef.radiusMd
                        border.width: apiKeyField.activeFocus ? 2 : 1
                        border.color: apiKeyField.activeFocus ? themeRef.accent : themeRef.border
                    }
                    
                    leftPadding: themeRef.spacingMd
                    rightPadding: 40
                    
                    // Show/Hide button
                    Rectangle {
                        anchors.right: parent.right
                        anchors.rightMargin: 4
                        anchors.verticalCenter: parent.verticalCenter
                        width: themeRef.buttonIconSizeSm
                        height: themeRef.buttonIconSizeSm
                        radius: themeRef.radiusSm
                        color: eyeHover.hovered ? themeRef.surfaceHover : themeRef.transparent
                        
                        HoverHandler { id: eyeHover }
                        
                        TapHandler {
                            onTapped: apiKeyField.showApiKey = !apiKeyField.showApiKey
                        }
                        
                        Icon {
                            anchors.centerIn: parent
                            size: themeRef.iconSm
                            source: apiKeyField.showApiKey ? "resources/icons/eye.svg" : "resources/icons/eye-off.svg"
                            color: themeRef.textSecondary
                        }
                    }
                }
            }
            
            // Password field (for Basic Auth)
            FieldGroup {
                Layout.fillWidth: true
                visible: authTypeCombo.currentIndex === 4
                label: qsTr("Password")
                
                TextField {
                    id: passwordField
                    Layout.fillWidth: true
                    Layout.preferredHeight: themeRef.inputHeight
                    echoMode: TextInput.Password
                    
                    placeholderText: qsTr("Enter password")
                    placeholderTextColor: themeRef.textMuted
                    color: themeRef.textPrimary
                    font.pixelSize: themeRef.fontSizeMd
                    font.family: themeRef.fontMono
                    
                    background: Rectangle {
                        color: themeRef.surface
                        radius: themeRef.radiusMd
                        border.width: passwordField.activeFocus ? 2 : 1
                        border.color: passwordField.activeFocus ? themeRef.accent : themeRef.border
                    }
                    
                    leftPadding: themeRef.spacingMd
                    rightPadding: themeRef.spacingMd
                }
            }
            
            // Info for built-in APIs
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: infoRow.height + themeRef.spacingMd * 2
                visible: root.isBuiltIn
                radius: themeRef.radiusMd
                color: Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.1)
                border.width: themeRef.borderWidthThin
                border.color: Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.3)
                
                Row {
                    id: infoRow
                    anchors.centerIn: parent
                    spacing: themeRef.spacingSm
                    
                    Icon {
                        size: themeRef.iconSm
                        source: "resources/icons/info.svg"
                        color: themeRef.accent
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: qsTr("Built-in API configuration is read-only. You can only set authentication credentials.")
                        color: themeRef.textSecondary
                        font.pixelSize: themeRef.fontSizeSm
                        font.family: themeRef.fontSecondary
                        wrapMode: Text.Wrap
                        width: root.width - themeRef.spacingXl * 4
                    }
                }
            }
            
            Item { height: themeRef.spacingLg }
            
            // ========== Buttons ==========
            RowLayout {
                Layout.fillWidth: true
                spacing: themeRef.spacingMd
                
                Item { Layout.fillWidth: true }
                
                // Cancel button
                Rectangle {
                    Layout.preferredWidth: themeRef.buttonWidthMd
                    Layout.preferredHeight: themeRef.buttonHeightMd
                    radius: themeRef.radiusMd
                    color: cancelHover.hovered ? themeRef.surfaceHover : themeRef.surface
                    border.width: themeRef.borderWidthThin
                    border.color: cancelHover.hovered ? themeRef.accent : themeRef.border
                    
                    Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
                    
                    HoverHandler { id: cancelHover }
                    
                    TapHandler {
                        onTapped: {
                            root.clear()
                            root.cancelRequested()
                        }
                    }
                    
                    Text {
                        anchors.centerIn: parent
                        text: qsTr("Cancel")
                        color: themeRef.textSecondary
                        font.pixelSize: themeRef.fontSizeMd
                        font.family: themeRef.fontSecondary
                    }
                }
                
                // Save button
                Rectangle {
                    Layout.preferredWidth: themeRef.buttonWidthLg
                    Layout.preferredHeight: themeRef.buttonHeightMd
                    radius: themeRef.radiusMd
                    opacity: canSave ? 1 : 0.5
                    
                    property bool canSave: root.isBuiltIn 
                        ? (authTypeCombo.currentIndex === 0 || apiKeyField.text.length > 0)
                        : (nameField.text.length > 0 && baseUrlField.text.length > 0)
                    
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: saveHover.hovered ? themeRef.accentHover : themeRef.accent }
                        GradientStop { position: 1.0; color: saveHover.hovered ? themeRef.accentHover : themeRef.gradientPrimaryEnd }
                    }
                    
                    layer.enabled: saveHover.hovered && canSave
                    layer.effect: MultiEffect {
                        shadowEnabled: true
                        shadowColor: themeRef.accent
                        shadowBlur: 0.3
                        shadowOpacity: themeRef.shadowOpacityLight
                    }
                    
                    HoverHandler {
                        id: saveHover
                        enabled: parent.canSave
                    }
                    
                    TapHandler {
                        enabled: parent.canSave
                        onTapped: {
                            // Save API key if provided
                            if (apiManager && authTypeCombo.currentIndex > 0 && authTypeCombo.currentIndex !== 4
                                    && root.editingId.length > 0
                                    && !apiManager.setApiKey(root.editingId, apiKeyField.text)) {
                                return
                            }
                            
                            // For Basic Auth, save password too
                            if (apiManager && authTypeCombo.currentIndex === 4 && root.editingId.length > 0) {
                                if (!apiManager.setPassword(root.editingId, passwordField.text)) {
                                    return
                                }
                                apiManager.setUsername(root.editingId, apiKeyField.text)
                            }
                            
                            // Build config for custom APIs
                            if (!root.isBuiltIn) {
                                let categories = categoriesField.text.split(",").map(s => s.trim()).filter(s => s.length > 0)
                                
                                root.saveRequested({
                                    id: root.editingId || generateId(nameField.text),
                                    name: nameField.text,
                                    baseUrl: baseUrlField.text,
                                    imageEndpoint: endpointField.text,
                                    imageUrlPath: imagePathField.text,
                                    categories: categories,
                                    supportsNsfw: supportsNsfwSwitch.checked,
                                    authType: authTypeCombo.currentIndex,
                                    isBuiltIn: false
                                })
                            } else {
                                // For built-in APIs, just emit save (credentials already saved above)
                                root.saveRequested({ id: root.editingId, isBuiltIn: true })
                            }
                            
                            root.clear()
                        }
                    }
                    
                    Row {
                        anchors.centerIn: parent
                        spacing: themeRef.spacingSm
                        
                        Icon {
                            size: themeRef.iconSm
                            source: "resources/icons/check.svg"
                            color: themeRef.textOnAccent
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        
                        Text {
                            text: qsTr("Save")
                            color: themeRef.textOnAccent
                            font.pixelSize: themeRef.fontSizeMd
                            font.bold: true
                            font.family: themeRef.fontSecondary
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                    
                    scale: saveHover.hovered ? 1.02 : 1.0
                    Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                }
            }
            
            Item { height: themeRef.spacingLg }
        }
    }
    
    function generateId(name) {
        return name.toLowerCase().replace(/\s+/g, "-").replace(/[^a-z0-9-]/g, "")
    }
    
    // ========== Helper Components ==========
    
    component SectionHeader: RowLayout {
        property string title
        property string icon
        
        Layout.fillWidth: true
        Layout.topMargin: themeRef.spacingMd
        spacing: themeRef.spacingSm
        
        Icon {
            size: themeRef.iconSm
            source: icon
            color: themeRef.accent
        }
        
        Text {
            text: title
            color: themeRef.textPrimary
            font.pixelSize: themeRef.fontSizeLg
            font.bold: true
            font.family: themeRef.fontDisplay
        }
        
        Rectangle {
            Layout.fillWidth: true
            height: themeRef.separatorWidth
            color: themeRef.border
            opacity: themeRef.opacityDisabled
        }
    }
    
    component FieldGroup: ColumnLayout {
        property string label
        property string hint: ""
        
        spacing: themeRef.spacingXs
        
        Text {
            text: label
            color: themeRef.textSecondary
            font.pixelSize: themeRef.fontSizeSm
            font.family: themeRef.fontMono
            font.letterSpacing: themeRef.letterSpacingTight
        }
        
        default property alias content: contentContainer.children
        
        ColumnLayout {
            id: contentContainer
            Layout.fillWidth: true
            spacing: themeRef.spacingXs
        }
        
        Text {
            visible: hint.length > 0
            text: hint
            color: themeRef.textMuted
            font.pixelSize: themeRef.fontSizeXs
            font.family: themeRef.fontSecondary
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
    }
}
