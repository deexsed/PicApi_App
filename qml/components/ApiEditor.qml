import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../styles" as Styles

Rectangle {
    id: root
    color: themeRef.transparent
    
    required property Styles.Theme themeRef
    required property var apiManager
    property string editingId: ""
    property bool isEditing: editingId.length > 0
    property bool isBuiltIn: false
    property string saveError: ""
    property string tagsEndpoint: ""
    property string tagsListPath: ""
    property string tagNamePath: ""
    property string discoveryUrl: ""
    property string tagsBaseUrl: ""
    
    signal saveRequested(var apiConfig)
    signal cancelRequested()
    
    function startEditing(apiId, name, url) {
        const info = apiManager.getProviderInfo(apiId)
        editingId = apiId
        isBuiltIn = info.isBuiltIn || false
        nameField.text = info.name || name
        baseUrlField.text = info.baseUrl || url
        endpointField.text = info.imageEndpoint ?? ""
        imagePathField.text = info.imageUrlPath ?? "url"
        categoriesField.text = (info.categories || []).join(", ")
        supportsNsfwSwitch.checked = info.supportsNsfw || false
        
        tagsBaseUrl = baseUrlField.text.trim()
        tagsEndpoint = info.tagsEndpoint || ""
        tagsListPath = info.tagsListPath || ""
        tagNamePath = info.tagNamePath || ""
        authTypeCombo.currentIndex = info.authTypeIndex || 0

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
        endpointField.text = ""
        imagePathField.text = "url"
        categoriesField.text = ""
        supportsNsfwSwitch.checked = false
        authTypeCombo.currentIndex = 0
        apiKeyField.text = ""
        passwordField.text = ""
        
        saveError = ""
        tagsEndpoint = ""
        tagsListPath = ""
        tagNamePath = ""
        discoveryUrl = ""
        tagsBaseUrl = ""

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
    
    Flickable {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: formFooter.top
        anchors.margins: themeRef.spacingLg
        anchors.bottomMargin: 0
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
            
            Label {
                Layout.fillWidth: true
                text: root.isEditing ? qsTr("Edit API") : qsTr("Add API")
                color: themeRef.textPrimary
                font.pixelSize: 22
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
                Accessible.role: Accessible.Heading
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: themeRef.divider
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
                    
                    onTextEdited: {
                        apiKeyField.clear()
                        passwordField.clear()
                    }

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
                                        root.discoveryUrl = baseUrlField.text.trim()
                                        apiManager.discoverTags(root.discoveryUrl)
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
                                
                                function onTagsDiscovered(baseUrl, tags, endpoint, listPath, namePath) {
                                    if (baseUrl === root.discoveryUrl) {
                                        autoDetectBtn.isSearching = false
                                        if (baseUrl !== baseUrlField.text.trim())
                                            return
                                        root.tagsBaseUrl = baseUrl
                                        root.tagsEndpoint = endpoint
                                        root.tagsListPath = listPath
                                        root.tagNamePath = namePath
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
                                    if (baseUrl === root.discoveryUrl) {
                                        autoDetectBtn.isSearching = false
                                        autoDetectStatus.text = qsTr("Could not auto-detect. Please enter manually.")
                                        autoDetectStatus.color = themeRef.warning
                                    }
                                }
                                
                                function onTagsDiscoveryProgress(baseUrl, current, total) {
                                    if (baseUrl === root.discoveryUrl) {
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
                    Layout.fillWidth: true
                    spacing: themeRef.spacingXxs

                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr("Supports NSFW")
                        color: themeRef.textPrimary
                        font.pixelSize: themeRef.fontSizeMd
                        font.family: themeRef.fontSecondary
                    }
                    
                    Text {
                        width: parent.width
                        wrapMode: Text.Wrap
                        text: qsTr("API can return adult content")
                        color: themeRef.textMuted
                        font.pixelSize: themeRef.fontSizeXs
                        font.family: themeRef.fontSecondary
                    }
                }
                
                Switch {
                    id: supportsNsfwSwitch
                    enabled: !root.isBuiltIn
                    Accessible.name: qsTr("Supports NSFW")
                    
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
            
            Item { Layout.preferredHeight: themeRef.spacingSm }
        }
    }

    ColumnLayout {
        id: formFooter
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: themeRef.spacingLg
        spacing: 8

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: themeRef.divider
        }

        Text {
            Layout.fillWidth: true
            visible: root.saveError.length > 0
            text: root.saveError
            color: themeRef.error
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Item { Layout.fillWidth: true }

            FormButton {
                text: qsTr("Cancel")
                onClicked: root.cancelRequested()
            }

            FormButton {
                text: qsTr("Save")
                primary: true
                enabled: root.isBuiltIn || (nameField.text.trim().length > 0 && baseUrlField.text.trim().length > 0)
                onClicked: {
                    if (root.isBuiltIn) {
                        if (authTypeCombo.currentIndex > 0 && !apiManager.setApiKey(root.editingId, apiKeyField.text)) {
                            root.saveError = qsTr("Could not save API credentials.")
                            return
                        }
                        root.saveRequested({ id: root.editingId, isBuiltIn: true })
                        return
                    }

                    const categories = categoriesField.text.split(",").map(tag => tag.trim()).filter(Boolean)
                    const sameBase = root.tagsBaseUrl === baseUrlField.text.trim()
                    const config = {
                        id: root.editingId,
                        name: nameField.text,
                        url: baseUrlField.text,
                        imageEndpoint: endpointField.text,
                        imageUrlPath: imagePathField.text,
                        categories: categories,
                        tagsEndpoint: sameBase ? root.tagsEndpoint : "",
                        tagsListPath: sameBase ? root.tagsListPath : "",
                        tagNamePath: sameBase ? root.tagNamePath : "",
                        supportsNsfw: supportsNsfwSwitch.checked,
                        authType: authTypeCombo.currentIndex,
                        isBuiltIn: false
                    }
                    const basic = authTypeCombo.currentIndex === 4
                    root.saveError = apiManager.saveCustomProvider(config,
                        basic ? passwordField.text : apiKeyField.text, basic ? apiKeyField.text : "")
                    if (!root.saveError)
                        root.saveRequested(config)
                }
            }
        }
    }

    component FormButton: Button {
        id: button
        property bool primary: false

        implicitHeight: 36
        horizontalPadding: 14
        hoverEnabled: true

        contentItem: Label {
            text: button.text
            color: button.primary ? root.themeRef.textOnAccent : root.themeRef.textPrimary
            opacity: button.enabled ? 1 : 0.55
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.weight: Font.Medium
        }

        background: Rectangle {
            radius: root.themeRef.radiusSm
            color: button.primary ? (button.down ? root.themeRef.accentPressed
                                 : button.hovered ? root.themeRef.accentHover : root.themeRef.accent)
                 : button.down ? root.themeRef.surfaceActive
                 : button.hovered ? root.themeRef.surfaceHover : root.themeRef.surface
            opacity: button.enabled ? 1 : 0.55
            border.width: button.visualFocus ? 2 : button.primary ? 0 : 1
            border.color: button.visualFocus ? root.themeRef.borderFocus : root.themeRef.border
        }
    }

    component SectionHeader: RowLayout {
        id: section
        property string title
        property string icon

        Layout.fillWidth: true
        Layout.topMargin: root.themeRef.spacingMd
        spacing: root.themeRef.spacingSm

        Icon {
            size: root.themeRef.iconSm
            source: section.icon
            color: root.themeRef.accent
        }

        Text {
            text: section.title
            color: root.themeRef.textPrimary
            font.pixelSize: root.themeRef.fontSizeLg
            font.bold: true
            font.family: root.themeRef.fontDisplay
        }

        Rectangle {
            Layout.fillWidth: true
            height: root.themeRef.separatorWidth
            color: root.themeRef.border
            opacity: root.themeRef.opacityDisabled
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
