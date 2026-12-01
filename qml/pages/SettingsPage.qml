import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects
import "../components"

Item {
    id: root
    
    required property QtObject themeRef
    property bool showApiEditor: false
    property string editingApiId: ""
    readonly property var providerManager: apiManager
    
    // Helper function to count enabled categories
    function getEnabledCategoriesCount(apiId, allCategories) {
        let enabled = settingsManager.getEnabledCategories(apiId)
        // If empty, all are enabled
        if (enabled.length === 0) {
            return allCategories.length
        }
        // If contains special marker, none enabled
        if (enabled.indexOf("__none__") !== -1) {
            return 0
        }
        return enabled.length
    }
    
    // Background with gradient
    Rectangle {
        anchors.fill: parent
        color: themeRef.background
        
        // Subtle gradient overlay
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(themeRef.tertiary.r, themeRef.tertiary.g, themeRef.tertiary.b, 0.03) }
                GradientStop { position: 0.5; color: themeRef.transparent }
                GradientStop { position: 1.0; color: Qt.rgba(themeRef.secondary.r, themeRef.secondary.g, themeRef.secondary.b, 0.02) }
            }
        }
    }
    
    RowLayout {
        anchors.fill: parent
        spacing: themeRef.spacingNone
        
        // Main settings
        Flickable {
            id: settingsFlickable
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: settingsContent.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.VerticalFlick
            flickDeceleration: 1500
            maximumFlickVelocity: themeRef.flickVelocityMax
            
            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
                
                background: Rectangle {
                    implicitWidth: themeRef.scrollbarWidth
                    color: themeRef.transparent
                }
                
                contentItem: Rectangle {
                    implicitWidth: themeRef.scrollbarWidth
                    radius: themeRef.scrollbarWidth / 2
                    color: parent.hovered ? themeRef.scrollbarHandleHover : themeRef.scrollbarHandle
                    opacity: parent.active ? themeRef.opacityFull : themeRef.opacityMuted
                }
            }
            
            ColumnLayout {
                id: settingsContent
                width: parent.width
                spacing: themeRef.spacingXl
                
                // Header
                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: themeRef.pageHeaderHeight
                    Layout.leftMargin: themeRef.pageMargin
                    Layout.rightMargin: themeRef.pageMargin
                    
                    RowLayout {
                        anchors.fill: parent
                        spacing: themeRef.spacingMd
                        
                        Icon {
                            Layout.alignment: Qt.AlignVCenter
                            size: themeRef.iconLg
                            source: "resources/icons/settings.svg"
                            color: themeRef.accent
                        }
                        
                        Column {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingXxs
                            
                            Text {
                                width: parent.width
                                text: qsTr("Settings")
                                color: themeRef.textPrimary
                                font.pixelSize: themeRef.fontSizeXxl
                                font.bold: true
                                font.family: themeRef.fontDisplay
                                font.letterSpacing: themeRef.letterSpacingNormal
                                elide: Text.ElideRight
                            }
                            
                            Text {
                                width: parent.width
                                text: qsTr("Configure your preferences")
                                color: themeRef.textMuted
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontSecondary
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
                
                // Progress indicator for long operations
                ProgressIndicator {
                    id: progressIndicator
                    Layout.fillWidth: true
                    Layout.leftMargin: themeRef.pageMargin
                    Layout.rightMargin: themeRef.pageMargin
                    Layout.preferredHeight: themeRef.progressIndicatorHeight
                    themeRef: root.themeRef
                    
                    isActive: progressManager ? progressManager.isActive : false
                    progress: progressManager ? progressManager.progress : 0
                    operationName: progressManager ? progressManager.currentOperation : ""
                    statusText: progressManager ? progressManager.statusText : ""
                    
                    visible: isActive
                }
                
                // API Sources section
                SettingsSection {
                    Layout.fillWidth: true
                    Layout.leftMargin: themeRef.pageMargin
                    Layout.rightMargin: themeRef.pageMargin
                    themeRef: root.themeRef
                    title: qsTr("API Sources")
                    subtitle: qsTr("Enable or disable image sources")
                    iconType: "api"
                    
                    headerContent: Rectangle {
                        width: addContent.width + themeRef.spacingXl * 2
                        height: themeRef.inputHeightSm
                        radius: themeRef.radiusMd
                        
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0.0; color: isHovered ? themeRef.accentHover : themeRef.accent }
                            GradientStop { position: 1.0; color: isHovered ? themeRef.accentHover : themeRef.gradientPrimaryEnd }
                        }
                        
                        layer.enabled: isHovered
                        layer.effect: MultiEffect {
                            shadowEnabled: true
                            shadowColor: themeRef.accent
                            shadowBlur: 0.3
                            shadowOpacity: themeRef.shadowOpacityLight
                        }
                        
                        property bool isHovered: false
                        
                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onEntered: parent.isHovered = true
                            onExited: parent.isHovered = false
                            onClicked: {
                                if (userActionTracker) {
                                    userActionTracker.recordUserAction("Add new API clicked", {
                                        "type": "SettingsChange"
                                    })
                                }
                                root.editingApiId = ""
                                root.showApiEditor = true
                                apiEditorLoader.active = true
                            }
                        }
                        
                        Row {
                            id: addContent
                            anchors.centerIn: parent
                            spacing: themeRef.spacingSm
                            
                            Icon {
                                size: themeRef.iconSm
                                source: "resources/icons/add.svg"
                                color: themeRef.textOnAccent
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            
                            Text {
                                text: qsTr("Add")
                                color: themeRef.textOnAccent
                                font.pixelSize: themeRef.fontSizeMd
                                font.bold: true
                                font.family: themeRef.fontSecondary
                            }
                        }
                        
                        scale: isHovered ? 1.02 : 1.0
                        Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                    }
                    
                    ColumnLayout {
                        width: parent.width
                        spacing: themeRef.spacingSm
                        
                        // Модель загружается автоматически при инициализации через SettingsManager
                        // Не нужно вызывать loadFromSettings() здесь, чтобы избежать пересоздания элементов
                        
                        Repeater {
                            model: apiModel
                            
                            delegate: Rectangle {
                                id: apiDelegate
                                Layout.fillWidth: true
                                
                                // Высота свернутого состояния = высота headerRow + отступы
                                property real collapsedHeight: headerRow.implicitHeight + themeRef.spacingMd * 2
                                
                                // Кэшированная высота развернутого состояния
                                property real cachedExpandedHeight: 0
                                
                                Layout.preferredHeight: {
                                    if (expanded) {
                                        // Если высота еще не кэширована, используем implicitHeight detailsColumn
                                        if (cachedExpandedHeight === 0) {
                                            var detailsHeight = detailsColumn.implicitHeight > 0 ? detailsColumn.implicitHeight : 0
                                            return collapsedHeight + detailsHeight + themeRef.spacingMd
                                        }
                                        return cachedExpandedHeight
                                    }
                                    return collapsedHeight
                                }
                                
                                color: isHovered || expanded ? themeRef.surfaceHover : themeRef.surface
                                radius: themeRef.radiusMd
                                border.width: expanded ? themeRef.borderWidthNormal : themeRef.borderWidthThin
                                border.color: expanded ? themeRef.accent : (isHovered ? Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.3) : themeRef.border)
                                clip: true
                                
                                property bool expanded: false
                                property bool isHovered: false
                                
                                // Вычисляемое свойство для получения информации о провайдере
                                property var providerInfo: {
                                    if (apiManager && model.apiId) {
                                        var info = apiManager.getProviderInfo(model.apiId)
                                        return info || {}
                                    }
                                    return {}
                                }
                                
                                // Плавная анимация высоты
                                Behavior on Layout.preferredHeight { 
                                    NumberAnimation { 
                                        duration: themeRef.animNormal
                                        easing.type: Easing.OutCubic
                                        easing.overshoot: 0
                                    } 
                                }
                                
                                // Обновляем кэш высоты после первого измерения (однократно)
                                Timer {
                                    id: heightUpdateTimer
                                    interval: 150
                                    running: false
                                    repeat: false
                                    onTriggered: {
                                        if (apiDelegate.expanded) {
                                            var detailsHeight = detailsColumn.implicitHeight > 0 ? detailsColumn.implicitHeight : detailsColumn.height
                                            if (detailsHeight > 0) {
                                                apiDelegate.cachedExpandedHeight = apiDelegate.collapsedHeight + detailsHeight + themeRef.spacingMd
                                            }
                                        }
                                    }
                                }
                                
                                // Запускаем таймер при разворачивании для измерения реальной высоты
                                onExpandedChanged: {
                                    if (expanded && cachedExpandedHeight === 0) {
                                        heightUpdateTimer.start()
                                    }
                                }
                                
                                // Также обновляем кэш при изменении implicitHeight detailsColumn
                                Connections {
                                    target: detailsColumn
                                    function onImplicitHeightChanged() {
                                        if (apiDelegate.expanded && detailsColumn.implicitHeight > 0 && apiDelegate.cachedExpandedHeight === 0) {
                                            apiDelegate.cachedExpandedHeight = apiDelegate.collapsedHeight + detailsColumn.implicitHeight + themeRef.spacingMd
                                        }
                                    }
                                }
                                Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                                Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
                                Behavior on border.width { NumberAnimation { duration: themeRef.animFast } }
                                
                                MouseArea {
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    propagateComposedEvents: true
                                    onEntered: apiDelegate.isHovered = true
                                    onExited: apiDelegate.isHovered = false
                                    onClicked: function(mouse) { mouse.accepted = false }
                                    onPressed: function(mouse) { mouse.accepted = false }
                                    onReleased: function(mouse) { mouse.accepted = false }
                                }
                                
                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: themeRef.spacingMd
                                    spacing: themeRef.spacingMd
                                    
                                    // Header row (always visible)
                                    RowLayout {
                                        id: headerRow
                                        Layout.fillWidth: true
                                    spacing: themeRef.spacingMd
                                    
                                    // Toggle switch with lock/unlock icon
                                    Rectangle {
                                        Layout.preferredWidth: themeRef.toggleWidth
                                        Layout.preferredHeight: themeRef.toggleHeight
                                        radius: themeRef.toggleRadius
                                        color: model.enabled ? themeRef.accent : themeRef.backgroundTertiary
                                        border.width: model.enabled ? themeRef.borderWidthNone : themeRef.borderWidthThin
                                        border.color: themeRef.border
                                        
                                        Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                                        
                                        Rectangle {
                                            x: model.enabled ? parent.width - width - 3 : 3
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: themeRef.toggleThumbSize
                                            height: themeRef.toggleThumbSize
                                            radius: themeRef.toggleThumbRadius
                                            color: model.enabled ? themeRef.textOnAccent : themeRef.textMuted
                                            
                                            Icon {
                                                anchors.centerIn: parent
                                                size: themeRef.iconXs
                                                source: model.enabled ? "resources/icons/unlock.svg" : "resources/icons/lock.svg"
                                                color: model.enabled ? themeRef.accent : themeRef.backgroundTertiary
                                            }
                                            
                                            Behavior on x {
                                                NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic }
                                            }
                                        }
                                        
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: {
                                                var newValue = !model.enabled
                                                if (userActionTracker) {
                                                    userActionTracker.recordUserAction("API enabled/disabled", {
                                                        "apiId": model.apiId,
                                                        "enabled": newValue,
                                                        "type": "SettingsChange"
                                                    })
                                                }
                                                apiModel.setEnabled(index, newValue)
                                            }
                                        }
                                    }
                                    
                                        // API info - clickable to expand
                                        Item {
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: themeRef.inputHeight
                                            
                                            MouseArea {
                                                anchors.fill: parent
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: apiDelegate.expanded = !apiDelegate.expanded
                                            }
                                            
                                            ColumnLayout {
                                                anchors.fill: parent
                                                spacing: themeRef.spacingXs
                                                
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: themeRef.spacingXs
                                                    
                                                    Text {
                                                        Layout.fillWidth: true
                                                        
                                                        // Прямое обращение к model.name - данные точно есть (проверено в логах)
                                                        // QML автоматически отслеживает изменения model.name
                                                        text: {
                                                            var name = model.name
                                                            if (name && name.length > 0) {
                                                                return name
                                                            }
                                                            // Fallback: получаем из apiManager
                                                            if (apiManager && model.apiId) {
                                                                var info = apiManager.getProviderInfo(model.apiId)
                                                                if (info && info.name && info.name.length > 0) {
                                                                    return info.name
                                                                }
                                                            }
                                                            // В крайнем случае используем apiId
                                                            return model.apiId || ""
                                                        }
                                                        
                                                        color: themeRef.textPrimary
                                                        font.pixelSize: themeRef.fontSizeMd
                                                        font.bold: true
                                                        font.family: themeRef.fontSecondary
                                                        elide: Text.ElideRight
                                                    }
                                                    
                                                    Icon {
                                                        Layout.alignment: Qt.AlignVCenter
                                                        size: themeRef.iconXs
                                                        source: model.enabled ? "resources/icons/link.svg" : "resources/icons/unlink.svg"
                                                        color: model.enabled ? themeRef.success : themeRef.textMuted
                                                    }
                                                }
                                                
                                                Text {
                                                    Layout.fillWidth: true
                                                    Layout.maximumWidth: themeRef.inputWidthMd
                                                    text: model.url
                                                    color: themeRef.textMuted
                                                    font.pixelSize: themeRef.fontSizeSm
                                                    font.family: themeRef.fontMono
                                                    elide: Text.ElideMiddle
                                                }
                                            }
                                        }
                                        
                                        // Badges row
                                        Row {
                                            spacing: themeRef.spacingXs
                                            
                                            // Type badge
                                    Rectangle {
                                                width: typeBadgeRow.width + themeRef.spacingMd
                                                height: themeRef.chipHeight
                                        radius: themeRef.radiusSm
                                        color: model.isPredefined ? themeRef.secondaryMuted : themeRef.accentMuted
                                        border.width: themeRef.borderWidthThin
                                        border.color: model.isPredefined ? Qt.rgba(themeRef.secondary.r, themeRef.secondary.g, themeRef.secondary.b, 0.3) : Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.3)
                                        
                                        Row {
                                            id: typeBadgeRow
                                            anchors.centerIn: parent
                                            spacing: themeRef.spacingXs
                                            
                                            Icon {
                                                size: themeRef.iconXs
                                                source: model.isPredefined ? "resources/icons/shield.svg" : "resources/icons/code.svg"
                                                color: model.isPredefined ? themeRef.secondary : themeRef.accent
                                                anchors.verticalCenter: parent.verticalCenter
                                            }
                                            
                                            Text {
                                                text: model.isPredefined ? qsTr("Built-in") : qsTr("Custom")
                                                color: model.isPredefined ? themeRef.secondary : themeRef.accent
                                                font.pixelSize: themeRef.fontSizeXs
                                                font.bold: true
                                                font.family: themeRef.fontMono
                                            }
                                        }
                                    }
                                    
                                            // NSFW badge
                                            Rectangle {
                                                visible: apiDelegate.providerInfo.supportsNsfw || false
                                                width: nsfwBadge.width + themeRef.spacingMd
                                                height: themeRef.chipHeight
                                                radius: themeRef.radiusSm
                                                color: Qt.rgba(themeRef.error.r, themeRef.error.g, themeRef.error.b, 0.15)
                                                border.width: themeRef.borderWidthThin
                                                border.color: Qt.rgba(themeRef.error.r, themeRef.error.g, themeRef.error.b, 0.3)
                                                
                                                Text {
                                                    id: nsfwBadge
                                                    anchors.centerIn: parent
                                                    text: "NSFW"
                                                    color: themeRef.error
                                                    font.pixelSize: themeRef.fontSizeXs
                                                    font.bold: true
                                                    font.family: themeRef.fontMono
                                                }
                                            }
                                            
                                            // Auth required badge
                                            Rectangle {
                                                visible: apiDelegate.providerInfo.requiresAuth || false
                                                width: authBadge.width + themeRef.spacingMd
                                                height: themeRef.chipHeight
                                                radius: themeRef.radiusSm
                                                color: Qt.rgba(themeRef.warning.r, themeRef.warning.g, themeRef.warning.b, 0.15)
                                                border.width: themeRef.borderWidthThin
                                                border.color: Qt.rgba(themeRef.warning.r, themeRef.warning.g, themeRef.warning.b, 0.3)
                                                
                                                Row {
                                                    id: authBadge
                                                    anchors.centerIn: parent
                                                    spacing: themeRef.spacingXxs
                                                    
                                                    Icon {
                                                        size: themeRef.iconXs
                                                        source: "resources/icons/lock.svg"
                                                        color: themeRef.warning
                                                        anchors.verticalCenter: parent.verticalCenter
                                                    }
                                                    
                                                    Text {
                                                        text: qsTr("Auth")
                                                        color: themeRef.warning
                                                        font.pixelSize: themeRef.fontSizeXs
                                                        font.bold: true
                                                        font.family: themeRef.fontMono
                                                    }
                                                }
                                            }
                                        }
                                        
                                        // Expand/collapse button
                                        Rectangle {
                                            width: themeRef.buttonIconSizeXs
                                            height: themeRef.buttonIconSizeXs
                                            radius: themeRef.radiusSm
                                            color: expandBtnArea.containsMouse ? themeRef.surfaceActive : themeRef.transparent
                                            
                                            MouseArea {
                                                id: expandBtnArea
                                                anchors.fill: parent
                                                hoverEnabled: true
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: apiDelegate.expanded = !apiDelegate.expanded
                                            }
                                            
                                            Icon {
                                                anchors.centerIn: parent
                                                size: themeRef.iconSm
                                                source: "resources/icons/chevron-down.svg"
                                                color: themeRef.textSecondary
                                                rotation: apiDelegate.expanded ? 180 : 0
                                                
                                                Behavior on rotation { NumberAnimation { duration: themeRef.animFast } }
                                            }
                                        }
                                        
                                        // Action buttons for custom APIs
                                        Row {
                                            spacing: themeRef.spacingXs
                                            visible: !model.isPredefined
                                        
                                        Rectangle {
                                            width: themeRef.buttonIconSizeXs
                                            height: themeRef.buttonIconSizeXs
                                            radius: themeRef.radiusSm
                                            color: deleteBtnArea.containsMouse ? themeRef.error : themeRef.transparent
                                            border.width: deleteBtnArea.containsMouse ? 0 : 1
                                            border.color: themeRef.border
                                            
                                            MouseArea {
                                                id: deleteBtnArea
                                                anchors.fill: parent
                                                hoverEnabled: true
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: {
                                                    if (userActionTracker) {
                                                        userActionTracker.recordUserAction("API removed", {
                                                            "apiId": model.apiId,
                                                            "type": "SettingsChange"
                                                        })
                                                    }
                                                    apiModel.removeApi(index)
                                                }
                                            }
                                            
                                            Icon {
                                                anchors.centerIn: parent
                                                size: themeRef.iconSm
                                                source: "resources/icons/delete.svg"
                                                color: deleteBtnArea.containsMouse ? themeRef.textPrimary : themeRef.textSecondary
                                            }
                                        }
                                    }
                                }
                                    
                                    // Details section (expandable)
                                    ColumnLayout {
                                        id: detailsColumn
                                        Layout.fillWidth: true
                                        // Всегда видим для правильного расчета высоты, но используем opacity для визуального скрытия
                                        opacity: apiDelegate.expanded ? 1 : 0
                                        spacing: themeRef.spacingMd
                                        
                                        // Отключаем интерактивность когда скрыто
                                        enabled: apiDelegate.expanded
                                        
                                        // Используем implicitHeight для правильного расчета
                                        Layout.preferredHeight: implicitHeight
                                        
                                        Behavior on opacity { 
                                            NumberAnimation { 
                                                duration: themeRef.animFast
                                                easing.type: Easing.OutCubic
                                            } 
                                        }
                                        
                                        // Separator
                                        Rectangle {
                                            Layout.fillWidth: true
                                            height: themeRef.separatorWidth
                                            color: themeRef.border
                                        }
                                        
                                        // API Details Grid
                                        GridLayout {
                                            Layout.fillWidth: true
                                            columns: 2
                                            columnSpacing: themeRef.spacingXl
                                            rowSpacing: themeRef.spacingSm
                                            
                                            // Base URL
                                            Text {
                                                text: qsTr("Base URL")
                                                color: themeRef.textMuted
                                                font.pixelSize: themeRef.fontSizeSm
                                                font.family: themeRef.fontMono
                                            }
                                            Text {
                                                text: apiDelegate.providerInfo.baseUrl || model.url
                                                color: themeRef.textPrimary
                                                font.pixelSize: themeRef.fontSizeSm
                                                font.family: themeRef.fontMono
                                                elide: Text.ElideMiddle
                                                Layout.fillWidth: true
                                            }
                                            
                                            // Endpoint
                                            Text {
                                                text: qsTr("Endpoint")
                                                color: themeRef.textMuted
                                                font.pixelSize: themeRef.fontSizeSm
                                                font.family: themeRef.fontMono
                                                visible: (apiDelegate.providerInfo.imageEndpoint || "").length > 0
                                            }
                                            Text {
                                                text: apiDelegate.providerInfo.imageEndpoint || ""
                                                color: themeRef.textSecondary
                                                font.pixelSize: themeRef.fontSizeSm
                                                font.family: themeRef.fontMono
                                                visible: text.length > 0
                                                Layout.fillWidth: true
                                            }
                                            
                                            // JSON Path
                                            Text {
                                                text: qsTr("JSON Path")
                                                color: themeRef.textMuted
                                                font.pixelSize: themeRef.fontSizeSm
                                                font.family: themeRef.fontMono
                                                visible: (apiDelegate.providerInfo.imageUrlPath || "").length > 0
                                            }
                                            Text {
                                                text: apiDelegate.providerInfo.imageUrlPath || ""
                                                color: themeRef.secondary
                                                font.pixelSize: themeRef.fontSizeSm
                                                font.family: themeRef.fontMono
                                                visible: text.length > 0
                                                Layout.fillWidth: true
                                            }
                                            
                                            // Auth Type
                                            Text {
                                                text: qsTr("Authentication")
                                                color: themeRef.textMuted
                                                font.pixelSize: themeRef.fontSizeSm
                                                font.family: themeRef.fontMono
                                            }
                                            Text {
                                                text: apiDelegate.providerInfo.authType || qsTr("None")
                                                color: apiDelegate.providerInfo.requiresAuth ? themeRef.warning : themeRef.textSecondary
                                                font.pixelSize: themeRef.fontSizeSm
                                                font.family: themeRef.fontMono
                                                Layout.fillWidth: true
                                            }
                                        }
                                        
                                        // NSFW Toggle for this API
                                        Rectangle {
                                            id: nsfwSection
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: themeRef.inputHeightLg
                                            visible: apiDelegate.providerInfo.supportsNsfw || false
                                            radius: themeRef.radiusMd
                                            
                                            property bool isNsfwEnabled: settingsManager.isApiNsfwEnabled(model.apiId)
                                            
                                            color: isNsfwEnabled 
                                                ? Qt.rgba(themeRef.error.r, themeRef.error.g, themeRef.error.b, 0.15)
                                                : themeRef.backgroundTertiary
                                            border.width: themeRef.borderWidthThin
                                            border.color: isNsfwEnabled 
                                                ? Qt.rgba(themeRef.error.r, themeRef.error.g, themeRef.error.b, 0.4)
                                                : themeRef.border
                                            
                                            Behavior on color { ColorAnimation { duration: 200 } }
                                            Behavior on border.color { ColorAnimation { duration: 200 } }
                                            
                                            MouseArea {
                                                anchors.fill: parent
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: {
                                                    var newValue = !nsfwSection.isNsfwEnabled
                                                    if (userActionTracker) {
                                                        userActionTracker.recordUserAction("API NSFW setting changed", {
                                                            "apiId": model.apiId,
                                                            "nsfwEnabled": newValue,
                                                            "type": "SettingsChange"
                                                        })
                                                    }
                                                    settingsManager.setApiNsfwEnabled(model.apiId, newValue)
                                                    nsfwSection.isNsfwEnabled = settingsManager.isApiNsfwEnabled(model.apiId)
                                                }
                                            }
                                            
                                            RowLayout {
                                                anchors.fill: parent
                                                anchors.margins: themeRef.spacingMd
                                                spacing: themeRef.spacingMd
                                                
                                                Rectangle {
                                                    width: themeRef.buttonIconSize
                                                    height: themeRef.buttonIconSize
                                                    radius: themeRef.radiusSm
                                                    color: nsfwSection.isNsfwEnabled 
                                                        ? Qt.rgba(themeRef.error.r, themeRef.error.g, themeRef.error.b, 0.3)
                                                        : themeRef.surface
                                                    
                                                    Icon {
                                                        anchors.centerIn: parent
                                                        size: themeRef.iconSm
                                                        source: "resources/icons/eye-off.svg"
                                                        color: nsfwSection.isNsfwEnabled ? themeRef.error : themeRef.textMuted
                                                    }
                                                }
                                                
                                                Column {
                                                    Layout.fillWidth: true
                                                    spacing: themeRef.spacingXxs
                                                    
                                                    Text {
                                                        text: qsTr("NSFW Content")
                                                        color: nsfwSection.isNsfwEnabled ? themeRef.error : themeRef.textPrimary
                                                        font.pixelSize: themeRef.fontSizeMd
                                                        font.bold: true
                                                        font.family: themeRef.fontSecondary
                                                    }
                                                    
                                                    Text {
                                                        text: qsTr("Enable adult content for this API")
                                                        color: themeRef.textMuted
                                                        font.pixelSize: themeRef.fontSizeXs
                                                        font.family: themeRef.fontSecondary
                                                    }
                                                }
                                                
                                                Rectangle {
                                                    width: themeRef.switchWidth
                                                    height: themeRef.switchHeight
                                                    radius: themeRef.switchRadius
                                                    color: nsfwSection.isNsfwEnabled ? themeRef.error : themeRef.backgroundTertiary
                                                    border.width: nsfwSection.isNsfwEnabled ? themeRef.borderWidthNone : themeRef.borderWidthThin
                                                    border.color: themeRef.border
                                                    
                                                    Behavior on color { ColorAnimation { duration: themeRef.animNormal } }
                                                    
                                                    Rectangle {
                                                        x: nsfwSection.isNsfwEnabled ? parent.width - width - 3 : 3
                                                        anchors.verticalCenter: parent.verticalCenter
                                                        width: themeRef.switchThumbSize
                                                        height: themeRef.switchThumbSize
                                                        radius: themeRef.switchThumbRadius
                                                        color: themeRef.textOnAccent
                                                        
                                                        Icon {
                                                            anchors.centerIn: parent
                                                            size: themeRef.iconSm
                                                            source: nsfwSection.isNsfwEnabled ? "resources/icons/check.svg" : "resources/icons/close.svg"
                                                            color: nsfwSection.isNsfwEnabled ? themeRef.error : themeRef.textMuted
                                                        }
                                                        
                                                        Behavior on x { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }
                                                    }
                                                }
                                            }
                                        }
                                        
                                        // Categories Section
                                        Rectangle {
                                            id: categoriesSection
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: categoriesContentCol.height + themeRef.spacingMd * 2
                                            visible: (apiDelegate.providerInfo.categories || []).length > 0
                                            radius: themeRef.radiusMd
                                            color: themeRef.backgroundTertiary
                                            border.width: themeRef.borderWidthThin
                                            border.color: themeRef.border
                                            
                                            property string currentApiId: model.apiId
                                            property int updateCounter: 0
                                            
                                            // Use custom tags if available, otherwise use provider's categories
                                            // Оптимизированное вычисляемое свойство с явными зависимостями
                                            property var allCategories: {
                                                // Явные зависимости для правильного отслеживания изменений
                                                var _counter = updateCounter
                                                var _apiId = currentApiId
                                                if (apiManager) {
                                                    return apiManager.getCategories(_apiId)
                                                }
                                                return apiDelegate.providerInfo.categories || []
                                            }
                                            
                                            // Computed property for enabled count
                                            // Оптимизированное вычисляемое свойство с явными зависимостями
                                            property int enabledCount: {
                                                // Явные зависимости для правильного отслеживания изменений
                                                var _counter = updateCounter
                                                var _apiId = currentApiId
                                                var _categories = allCategories
                                                return getEnabledCategoriesCount(_apiId, _categories)
                                            }
                                            
                                            Connections {
                                                target: settingsManager
                                                function onCategoriesChanged(apiId) {
                                                    if (apiId === categoriesSection.currentApiId) {
                                                        categoriesSection.updateCounter++
                                                    }
                                                }
                                            }
                                            
                                            ColumnLayout {
                                                id: categoriesContentCol
                                                anchors.left: parent.left
                                                anchors.right: parent.right
                                                anchors.top: parent.top
                                                anchors.margins: themeRef.spacingMd
                                                spacing: themeRef.spacingSm
                                                
                                                // Header with controls
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: themeRef.spacingSm
                                                    
                                                    Icon {
                                                        size: themeRef.iconSm
                                                        source: "resources/icons/tag.svg"
                                                        color: themeRef.accent
                                                    }
                                                    
                                                    Text {
                                                        text: qsTr("Categories")
                                                        color: themeRef.textPrimary
                                                        font.pixelSize: themeRef.fontSizeSm
                                                        font.bold: true
                                                        font.family: themeRef.fontSecondary
                                                    }
                                                    
                                                    // Counter badge
                                                    Rectangle {
                                                        width: catCounterText.width + themeRef.spacingSm * 2
                                                        height: themeRef.chipHeightXxs
                                                        radius: themeRef.chipRadiusXxs
                                                        color: themeRef.accentMuted
                                                        
                                                        Text {
                                                            id: catCounterText
                                                            anchors.centerIn: parent
                                                            text: categoriesSection.enabledCount + "/" + categoriesSection.allCategories.length
                                                            color: themeRef.accent
                                                            font.pixelSize: themeRef.fontSizeXs
                                                            font.bold: true
                                                            font.family: themeRef.fontMono
                                                        }
                                                    }
                                                    
                                                    Item { Layout.fillWidth: true }
                                                    
                                                    // Quick actions
                                                    Row {
                                                        spacing: themeRef.spacingXs
                                                        
                                                        Rectangle {
                                                            id: selectAllBtn
                                                            width: themeRef.buttonWidthSm
                                                            height: themeRef.chipHeight
                                                            radius: themeRef.radiusSm
                                                            color: selectAllArea.containsMouse ? themeRef.accent : themeRef.surface
                                                            border.width: selectAllArea.containsMouse ? 0 : 1
                                                            border.color: themeRef.border
                                                            
                                                            Behavior on color { ColorAnimation { duration: 100 } }
                                                            
                                                            MouseArea {
                                                                id: selectAllArea
                                                                anchors.fill: parent
                                                                hoverEnabled: true
                                                                cursorShape: Qt.PointingHandCursor
                                                                onClicked: settingsManager.setEnabledCategories(categoriesSection.currentApiId, [])
                                                            }
                                                            
                                                            Row {
                                                                anchors.centerIn: parent
                                                                spacing: themeRef.spacingXxs
                                                                
                                                                Icon {
                                                                    size: themeRef.iconXs
                                                                    source: "resources/icons/check.svg"
                                                                    color: selectAllArea.containsMouse ? themeRef.textOnAccent : themeRef.textSecondary
                                                                    anchors.verticalCenter: parent.verticalCenter
                                                                }
                                                                
                                                                Text {
                                                                    text: qsTr("All")
                                                                    color: selectAllArea.containsMouse ? themeRef.textOnAccent : themeRef.textSecondary
                                                                    font.pixelSize: themeRef.fontSizeXs
                                                                    font.family: themeRef.fontMono
                                                                }
                                                            }
                                                        }
                                                        
                                                        Rectangle {
                                                            id: deselectAllBtn
                                                            width: themeRef.buttonWidthSm
                                                            height: themeRef.chipHeight
                                                            radius: themeRef.radiusSm
                                                            color: deselectAllArea.containsMouse ? themeRef.error : themeRef.surface
                                                            border.width: deselectAllArea.containsMouse ? 0 : 1
                                                            border.color: themeRef.border
                                                            
                                                            Behavior on color { ColorAnimation { duration: 100 } }
                                                            
                                                            MouseArea {
                                                                id: deselectAllArea
                                                                anchors.fill: parent
                                                                hoverEnabled: true
                                                                cursorShape: Qt.PointingHandCursor
                                                                onClicked: settingsManager.setEnabledCategories(categoriesSection.currentApiId, ["__none__"])
                                                            }
                                                            
                                                            Row {
                                                                anchors.centerIn: parent
                                                                spacing: themeRef.spacingXxs
                                                                
                                                                Icon {
                                                                    size: themeRef.iconXs
                                                                    source: "resources/icons/close.svg"
                                                                    color: deselectAllArea.containsMouse ? themeRef.textOnAccent : themeRef.textSecondary
                                                                    anchors.verticalCenter: parent.verticalCenter
                                                                }
                                                                
                                                                Text {
                                                                    text: qsTr("None")
                                                                    color: deselectAllArea.containsMouse ? themeRef.textOnAccent : themeRef.textSecondary
                                                                    font.pixelSize: themeRef.fontSizeXs
                                                                    font.family: themeRef.fontMono
                                                                }
                                                            }
                                                        }
                                                        
                                                        // Scan tags button
                                                        Rectangle {
                                                            id: scanTagsBtn
                                                            visible: apiManager && apiManager.supportsTagsFetch(categoriesSection.currentApiId)
                                                            width: scanTagsBtnRow.width + themeRef.spacingSm * 2
                                                            height: themeRef.chipHeight
                                                            radius: themeRef.radiusSm
                                                            color: scanTagsArea.containsMouse ? themeRef.secondary : themeRef.surface
                                                            border.width: scanTagsArea.containsMouse ? 0 : 1
                                                            border.color: themeRef.border
                                                            
                                                            Behavior on color { ColorAnimation { duration: 100 } }
                                                            
                                                            property bool isLoading: false
                                                            
                                                            MouseArea {
                                                                id: scanTagsArea
                                                                anchors.fill: parent
                                                                hoverEnabled: true
                                                                cursorShape: Qt.PointingHandCursor
                                                                enabled: !parent.isLoading
                                                                onClicked: {
                                                                    if (userActionTracker) {
                                                                        userActionTracker.recordUserAction("Manual tags scan started", {
                                                                            "apiId": categoriesSection.currentApiId,
                                                                            "type": "ApiRequest"
                                                                        })
                                                                    }
                                                                    parent.isLoading = true
                                                                    apiManager.fetchTags(categoriesSection.currentApiId)
                                                                }
                                                            }
                                                            
                                                            Row {
                                                                id: scanTagsBtnRow
                                                                anchors.centerIn: parent
                                                                spacing: themeRef.spacingXs
                                                                
                                                                Icon {
                                                                    size: themeRef.iconXs
                                                                    source: "resources/icons/refresh.svg"
                                                                    color: scanTagsArea.containsMouse ? themeRef.textOnAccent : themeRef.textSecondary
                                                                    anchors.verticalCenter: parent.verticalCenter
                                                                    
                                                                    RotationAnimation on rotation {
                                                                        running: scanTagsBtn.isLoading
                                                                        loops: Animation.Infinite
                                                                        from: 0
                                                                        to: 360
                                                                        duration: 1000
                                                                    }
                                                                }
                                                                
                                                                Text {
                                                                    text: qsTr("Scan")
                                                                    color: scanTagsArea.containsMouse ? themeRef.textOnAccent : themeRef.textSecondary
                                                                    font.pixelSize: themeRef.fontSizeXs
                                                                    font.family: themeRef.fontMono
                                                                    anchors.verticalCenter: parent.verticalCenter
                                                                }
                                                            }
                                                            
                                                            ToolTip.visible: scanTagsArea.containsMouse
                                                            ToolTip.text: qsTr("Scan for available tags from API")
                                                            ToolTip.delay: themeRef.tooltipDelay
                                                            
                                                            Connections {
                                                                target: apiManager
                                                                function onTagsReceived(apiId, tags) {
                                                                    if (apiId === categoriesSection.currentApiId) {
                                                                        scanTagsBtn.isLoading = false
                                                                        if (tags.length > 0) {
                                                                            settingsManager.setCustomTags(apiId, tags)
                                                                            settingsManager.setLastTagsScanTime(apiId, Date.now())
                                                                            categoriesSection.allCategories = tags
                                                                            categoriesSection.updateCounter++
                                                                        }
                                                                    }
                                                                }
                                                            }
                                                        }
                                                    }
                                                }
                                                
                                                // Last scan info
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: themeRef.spacingSm
                                                    visible: apiManager && apiManager.supportsTagsFetch(categoriesSection.currentApiId)
                                                    
                                                    Icon {
                                                        size: themeRef.iconXs
                                                        source: "resources/icons/clock.svg"
                                                        color: themeRef.textMuted
                                                    }
                                                    
                                                    Text {
                                                        id: lastScanText
                                                        Layout.fillWidth: true
                                                        text: {
                                                            var lastScan = settingsManager.lastTagsScanTime(categoriesSection.currentApiId)
                                                            if (lastScan === 0) {
                                                                return qsTr("Tags not scanned yet")
                                                            }
                                                            var date = new Date(lastScan)
                                                            return qsTr("Last scan: %1").arg(date.toLocaleDateString() + " " + date.toLocaleTimeString())
                                                        }
                                                        color: themeRef.textMuted
                                                        font.pixelSize: themeRef.fontSizeXs
                                                        font.family: themeRef.fontSecondary
                                                        font.italic: true
                                                    }
                                                }
                                                
                                                // Scrollable categories grid
                                                Rectangle {
                                                    Layout.fillWidth: true
                                                    Layout.preferredHeight: Math.min(catFlowLayout.implicitHeight + themeRef.spacingSm * 2, 180)
                                                    color: themeRef.surface
                                                    radius: themeRef.radiusSm
                                                    clip: true
                                                    
                                                    Flickable {
                                                        anchors.fill: parent
                                                        anchors.margins: themeRef.spacingSm
                                                        contentHeight: catFlowLayout.implicitHeight
                                                        clip: true
                                                        boundsBehavior: Flickable.StopAtBounds
                                                        
                                                        ScrollBar.vertical: ScrollBar {
                                                            policy: ScrollBar.AsNeeded
                                                            
                                                            contentItem: Rectangle {
                                                                implicitWidth: 4
                                                                radius: themeRef.radiusXxs
                                                                color: themeRef.accent
                                                                opacity: themeRef.opacityDisabled
                                                            }
                                                        }
                                                        
                                                        Flow {
                                                            id: catFlowLayout
                                                            width: parent.width
                                                            spacing: themeRef.spacingSm
                                                            
                                                            Repeater {
                                                                model: categoriesSection.allCategories
                                                                
                                                                Rectangle {
                                                                    id: catChipRect
                                                                    width: catChipRow.width + 16
                                                                    height: themeRef.buttonHeightXxxs
                                                                    radius: themeRef.toggleRadius
                                                                    
                                                                    property bool isEnabled: {
                                                                        // Явные зависимости для правильного отслеживания изменений
                                                                        var _counter = categoriesSection.updateCounter
                                                                        var _apiId = categoriesSection.currentApiId
                                                                        var _category = modelData
                                                                        return settingsManager.isCategoryEnabled(_apiId, _category)
                                                                    }
                                                                    property bool isHovered: catChipMouseArea.containsMouse
                                                                    
                                                                    color: isEnabled 
                                                                        ? (isHovered ? themeRef.accentHover : themeRef.accent)
                                                                        : (isHovered ? themeRef.surfaceHover : themeRef.backgroundTertiary)
                                                                    border.width: isEnabled ? 0 : 1
                                                                    border.color: isHovered ? themeRef.accent : themeRef.border
                                                                    
                                                                    Behavior on color { ColorAnimation { duration: 100 } }
                                                                    Behavior on border.color { ColorAnimation { duration: 100 } }
                                                                    
                                                                    MouseArea {
                                                                        id: catChipMouseArea
                                                                        anchors.fill: parent
                                                                        hoverEnabled: true
                                                                        cursorShape: Qt.PointingHandCursor
                                                                        onClicked: {
                                                                            var newValue = !catChipRect.isEnabled
                                                                            if (userActionTracker) {
                                                                                userActionTracker.recordUserAction("Category enabled/disabled", {
                                                                                    "apiId": categoriesSection.currentApiId,
                                                                                    "category": modelData,
                                                                                    "enabled": newValue,
                                                                                    "type": "SettingsChange"
                                                                                })
                                                                            }
                                                                            settingsManager.setCategoryEnabled(categoriesSection.currentApiId, modelData, newValue)
                                                                        }
                                                                    }
                                                                    
                                                                    Row {
                                                                        id: catChipRow
                                                                        anchors.centerIn: parent
                                                                        spacing: themeRef.spacingXs
                                                                        
                                                                        Rectangle {
                                                                            width: themeRef.dotSize
                                                                            height: themeRef.dotSize
                                                                            radius: themeRef.dotRadius
                                                                            color: catChipRect.isEnabled ? themeRef.textOnAccent : themeRef.textMuted
                                                                            anchors.verticalCenter: parent.verticalCenter
                                                                            
                                                                            scale: catChipRect.isEnabled ? 1.0 : 0.7
                                                                            Behavior on scale { NumberAnimation { duration: 150 } }
                                                                        }
                                                                        
                                                                        Text {
                                                                            text: modelData
                                                                            color: catChipRect.isEnabled ? themeRef.textOnAccent : themeRef.textSecondary
                                                                            font.pixelSize: themeRef.fontSizeXxxs
                                                                            font.family: themeRef.fontMono
                                                                            font.weight: catChipRect.isEnabled ? Font.Medium : Font.Normal
                                                                        }
                                                                    }
                                                                    
                                                                    // Hover glow effect
                                                                    Rectangle {
                                                                        anchors.fill: parent
                                                                        radius: parent.radius
                                                                        color: themeRef.transparent
                                                                        border.width: themeRef.borderWidthNormal
                                                                        border.color: themeRef.accent
                                                                        opacity: catChipRect.isHovered && !catChipRect.isEnabled ? 0.3 : 0
                                                                        
                                                                        Behavior on opacity { NumberAnimation { duration: 100 } }
                                                                    }
                                                                }
                                                            }
                                                        }
                                                    }
                                                }
                                                
                                                // Hint text
                                                Text {
                                                    text: qsTr("Click to toggle. Only selected categories will be used for search.")
                                                    color: themeRef.textMuted
                                                    font.pixelSize: themeRef.fontSizeXs
                                                    font.family: themeRef.fontSecondary
                                                    font.italic: true
                                                    opacity: themeRef.opacityNormal
                                                }
                                            }
                                        }
                                        
                                        // API Key input (for APIs that require auth)
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: themeRef.spacingXs
                                            visible: apiDelegate.providerInfo.requiresAuth || false
                                            
                                            Rectangle {
                                                Layout.fillWidth: true
                                                height: themeRef.separatorWidth
                                                color: themeRef.border
                                            }
                                            
                                            Text {
                                                text: qsTr("API Key")
                                                color: themeRef.textMuted
                                                font.pixelSize: themeRef.fontSizeSm
                                                font.family: themeRef.fontMono
                                            }
                                            
                                            RowLayout {
                                                Layout.fillWidth: true
                                                spacing: themeRef.spacingSm
                                                
                                                TextField {
                                                    id: apiKeyInput
                                                    Layout.fillWidth: true
                                                    Layout.preferredHeight: themeRef.inputHeightSm
                                                    
                                                    placeholderText: qsTr("Enter API key...")
                                                    placeholderTextColor: themeRef.textMuted
                                                    color: themeRef.textPrimary
                                                    font.pixelSize: themeRef.fontSizeSm
                                                    font.family: themeRef.fontMono
                                                    echoMode: showKey ? TextInput.Normal : TextInput.Password
                                                    
                                                    property bool showKey: false
                                                    
                                                    text: apiManager ? apiManager.getApiKey(model.apiId) : ""
                                                    
                                                    background: Rectangle {
                                                        color: themeRef.surface
                                                        radius: themeRef.radiusSm
                                                        border.width: apiKeyInput.activeFocus ? 2 : 1
                                                        border.color: apiKeyInput.activeFocus ? themeRef.accent : themeRef.border
                                                    }
                                                    
                                                    leftPadding: themeRef.spacingSm
                                                    rightPadding: 36
                                                    
                                                    Rectangle {
                                                        anchors.right: parent.right
                                                        anchors.rightMargin: 2
                                                        anchors.verticalCenter: parent.verticalCenter
                                                        width: themeRef.buttonIconSizeSm
                                                        height: themeRef.buttonIconSizeSm
                                                        radius: themeRef.radiusSm
                                                        color: keyEyeArea.containsMouse ? themeRef.surfaceHover : themeRef.transparent
                                                        
                                                        MouseArea {
                                                            id: keyEyeArea
                                                            anchors.fill: parent
                                                            hoverEnabled: true
                                                            cursorShape: Qt.PointingHandCursor
                                                            onClicked: apiKeyInput.showKey = !apiKeyInput.showKey
                                                        }
                                                        
                                                        Icon {
                                                            anchors.centerIn: parent
                                                            size: themeRef.iconSm
                                                            source: apiKeyInput.showKey ? "resources/icons/eye.svg" : "resources/icons/eye-off.svg"
                                                            color: themeRef.textMuted
                                                        }
                                                    }
                                                }
                                                
                                                Rectangle {
                                                    width: saveKeyBtnRow.width + themeRef.spacingMd * 2
                                                    height: themeRef.inputHeightSm
                                                    radius: themeRef.radiusSm
                                                    color: saveKeyArea.containsMouse ? themeRef.accentHover : themeRef.accent
                                                    
                                                    MouseArea {
                                                        id: saveKeyArea
                                                        anchors.fill: parent
                                                        hoverEnabled: true
                                                        cursorShape: Qt.PointingHandCursor
                                                        onClicked: {
                                                            if (apiManager) {
                                                                if (userActionTracker) {
                                                                    userActionTracker.recordUserAction("API key saved", {
                                                                        "apiId": model.apiId,
                                                                        "type": "SettingsChange"
                                                                    })
                                                                }
                                                                apiManager.setApiKey(model.apiId, apiKeyInput.text)
                                                            }
                                                        }
                                                    }
                                                    
                                                    Row {
                                                        id: saveKeyBtnRow
                                                        anchors.centerIn: parent
                                                        spacing: themeRef.spacingXs
                                                        
                                                        Icon {
                                                            size: themeRef.iconSm
                                                            source: "resources/icons/save.svg"
                                                            color: themeRef.textOnAccent
                                                            anchors.verticalCenter: parent.verticalCenter
                                                        }
                                                        
                                                        Text {
                                                            text: qsTr("Save")
                                                            color: themeRef.textOnAccent
                                                            font.pixelSize: themeRef.fontSizeSm
                                                            font.bold: true
                                                            font.family: themeRef.fontSecondary
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                        
                                        // Edit button for custom APIs
                                        RowLayout {
                                            Layout.fillWidth: true
                                            visible: !model.isPredefined
                                            spacing: themeRef.spacingSm
                                            
                                            Item { Layout.fillWidth: true }
                                            
                                            Rectangle {
                                                width: editBtnContentRow.width + themeRef.spacingLg * 2
                                                height: themeRef.inputHeightSm
                                                radius: themeRef.radiusSm
                                                color: editBtnArea.containsMouse ? themeRef.surfaceActive : themeRef.surface
                                                border.width: themeRef.borderWidthThin
                                                border.color: editBtnArea.containsMouse ? themeRef.accent : themeRef.border
                                                
                                                MouseArea {
                                                    id: editBtnArea
                                                    anchors.fill: parent
                                                    hoverEnabled: true
                                                    cursorShape: Qt.PointingHandCursor
                                                    onClicked: {
                                                        root.editingApiId = model.apiId
                                                        root.showApiEditor = true
                                                        apiEditorLoader.active = true
                                                    }
                                                }
                                                
                                                Row {
                                                    id: editBtnContentRow
                                                    anchors.centerIn: parent
                                                    spacing: themeRef.spacingSm
                                                    
                                                    Icon {
                                                        size: themeRef.iconSm
                                                        source: "resources/icons/edit.svg"
                                                        color: themeRef.textSecondary
                                                        anchors.verticalCenter: parent.verticalCenter
                                                    }
                                                    
                                                    Text {
                                                        text: qsTr("Edit Configuration")
                                                        color: themeRef.textSecondary
                                                        font.pixelSize: themeRef.fontSizeSm
                                                        font.family: themeRef.fontSecondary
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                
                // Display section
                SettingsSection {
                    Layout.fillWidth: true
                    Layout.leftMargin: themeRef.pageMargin
                    Layout.rightMargin: themeRef.pageMargin
                    themeRef: root.themeRef
                    title: qsTr("Display")
                    subtitle: qsTr("Customize how images are displayed")
                    iconType: "display"
                    
                    ColumnLayout {
                        width: parent.width
                        spacing: themeRef.spacingLg
                        
                        // Image size
                        SettingsRow {
                            Layout.fillWidth: true
                            themeRef: root.themeRef
                            title: qsTr("Image size")
                            subtitle: qsTr("Size of images in gallery")
                            
                            Row {
                                spacing: themeRef.spacingSm
                                
                                Repeater {
                                    model: [
                                        { id: "small", label: qsTr("Small") },
                                        { id: "normal", label: qsTr("Medium") },
                                        { id: "large", label: qsTr("Large") }
                                    ]
                                    
                                    Rectangle {
                                        id: imgSizeBtn
                                        width: themeRef.buttonWidthMd
                                        height: themeRef.inputHeightSm
                                        radius: themeRef.radiusMd
                                        color: settingsManager.imageSize === modelData.id ? themeRef.accent : 
                                               (imgSizeArea.containsMouse ? themeRef.surfaceHover : themeRef.surface)
                                        border.width: settingsManager.imageSize === modelData.id ? 0 : 1
                                        border.color: themeRef.border
                                        
                                        MouseArea {
                                            id: imgSizeArea
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: {
                                                if (userActionTracker) {
                                                    userActionTracker.recordUserAction("Image size changed", {
                                                        "imageSize": modelData.id,
                                                        "type": "SettingsChange"
                                                    })
                                                }
                                                settingsManager.imageSize = modelData.id
                                            }
                                        }
                                        
                                        Text {
                                            anchors.centerIn: parent
                                            text: modelData.label
                                            color: settingsManager.imageSize === modelData.id ? themeRef.textOnAccent : themeRef.textSecondary
                                            font.pixelSize: themeRef.fontSizeSm
                                            font.bold: settingsManager.imageSize === modelData.id
                                            font.family: themeRef.fontSecondary
                                        }
                                        
                                        scale: imgSizeArea.containsMouse ? 1.02 : 1.0
                                        Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                                    }
                                }
                            }
                        }
                        
                        Rectangle { Layout.fillWidth: true; height: themeRef.separatorWidth; color: themeRef.divider }
                        
                        // Autoplay GIF
                        SettingsRow {
                            Layout.fillWidth: true
                            themeRef: root.themeRef
                            title: qsTr("Autoplay GIF")
                            subtitle: qsTr("Automatically play GIF animations")
                            
                            Row {
                                spacing: themeRef.spacingSm
                                
                                Icon {
                                    size: themeRef.iconSm
                                    source: settingsManager.autoplayGif ? "resources/icons/eye.svg" : "resources/icons/eye-off.svg"
                                    color: settingsManager.autoplayGif ? themeRef.accent : themeRef.textMuted
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                
                                ToggleSwitch {
                                    themeRef: root.themeRef
                                    checked: settingsManager.autoplayGif
                                    onToggled: settingsManager.autoplayGif = checked
                                }
                            }
                        }
                        
                        Rectangle { Layout.fillWidth: true; height: themeRef.separatorWidth; color: themeRef.divider }
                        
                        // Slideshow
                        SettingsRow {
                            Layout.fillWidth: true
                            themeRef: root.themeRef
                            title: qsTr("Slideshow")
                            subtitle: qsTr("Automatically switch images")
                            
                            Row {
                                spacing: themeRef.spacingSm
                                
                                Icon {
                                    size: themeRef.iconSm
                                    source: "resources/icons/slideshow.svg"
                                    color: settingsManager.slideshowEnabled ? themeRef.accent : themeRef.textMuted
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                
                                ToggleSwitch {
                                    themeRef: root.themeRef
                                    checked: settingsManager.slideshowEnabled
                                    onToggled: settingsManager.slideshowEnabled = checked
                                }
                            }
                        }
                        
                        // Slideshow interval
                        SettingsRow {
                            Layout.fillWidth: true
                            visible: settingsManager.slideshowEnabled
                            themeRef: root.themeRef
                            title: qsTr("Slideshow Interval")
                            subtitle: qsTr("Time between images (seconds)")
                            
                            Row {
                                spacing: themeRef.spacingSm
                                
                                Icon {
                                    size: themeRef.iconSm
                                    source: "resources/icons/clock.svg"
                                    color: themeRef.textMuted
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                
                                Repeater {
                                    model: [3, 5, 10, 15, 30]
                                    
                                    Rectangle {
                                        width: themeRef.inputWidthSm
                                        height: themeRef.inputHeightSm
                                        radius: themeRef.radiusSm
                                        color: settingsManager.slideshowInterval === modelData ? themeRef.accent : themeRef.surface
                                        border.width: settingsManager.slideshowInterval === modelData ? 0 : 1
                                        border.color: themeRef.border
                                        
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: {
                                                if (userActionTracker) {
                                                    userActionTracker.recordUserAction("Slideshow interval changed", {
                                                        "interval": modelData,
                                                        "type": "SettingsChange"
                                                    })
                                                }
                                                settingsManager.slideshowInterval = modelData
                                            }
                                        }
                                        
                                        Text {
                                            anchors.centerIn: parent
                                            text: modelData + "s"
                                            color: settingsManager.slideshowInterval === modelData ? themeRef.textOnAccent : themeRef.textPrimary
                                            font.pixelSize: themeRef.fontSizeSm
                                            font.family: themeRef.fontMono
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                
                // Auto-scan tags section
                SettingsSection {
                    Layout.fillWidth: true
                    Layout.leftMargin: themeRef.pageMargin
                    Layout.rightMargin: themeRef.pageMargin
                    themeRef: root.themeRef
                    title: qsTr("Tag Auto-Scan")
                    subtitle: qsTr("Automatically discover available tags from APIs")
                    iconType: "refresh"
                    
                    ColumnLayout {
                        spacing: themeRef.spacingMd
                        width: parent.width
                        
                        // Main controls row
                        Rectangle {
                            Layout.fillWidth: true
                            height: autoScanControlsCol.height + themeRef.spacingMd * 2
                            color: themeRef.backgroundTertiary
                            radius: themeRef.radiusMd
                            
                            ColumnLayout {
                                id: autoScanControlsCol
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: themeRef.spacingMd
                                spacing: themeRef.spacingMd
                                
                                // Toggle row
                                RowLayout {
                                    Layout.fillWidth: true
                                    
                                    Column {
                                        Layout.fillWidth: true
                                        spacing: themeRef.spacingXxs
                                        
                                        Text {
                                            text: qsTr("Enable Auto-Scan")
                                            color: themeRef.textPrimary
                                            font.pixelSize: themeRef.fontSizeMd
                                            font.family: themeRef.fontPrimary
                                            font.weight: Font.Medium
                                        }
                                        
                                        Text {
                                            text: qsTr("Periodically check APIs for new tags")
                                            color: themeRef.textMuted
                                            font.pixelSize: themeRef.fontSizeXs
                                            font.family: themeRef.fontSecondary
                                        }
                                    }
                                    
                                    ToggleSwitch {
                                        themeRef: root.themeRef
                                        checked: settingsManager.autoScanTags
                                        onToggled: {
                                            if (userActionTracker) {
                                                userActionTracker.recordUserAction("Auto scan tags toggled", {
                                                    "enabled": checked,
                                                    "type": "SettingsChange"
                                                })
                                            }
                                            settingsManager.autoScanTags = checked
                                        }
                                    }
                                }
                                
                                // Interval selector (visible when enabled)
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: themeRef.spacingSm
                                    visible: settingsManager.autoScanTags
                                    
                                    Text {
                                        text: qsTr("Scan interval")
                                        color: themeRef.textSecondary
                                        font.pixelSize: themeRef.fontSizeXs
                                        font.family: themeRef.fontSecondary
                                    }
                                    
                                    Row {
                                        spacing: themeRef.spacingXs
                                        
                                        Repeater {
                                            model: [
                                                { value: 6, label: "6h" },
                                                { value: 12, label: "12h" },
                                                { value: 24, label: "24h" },
                                                { value: 48, label: "2d" },
                                                { value: 72, label: "3d" }
                                            ]
                                            
                                            Rectangle {
                                                width: themeRef.chipWidthMd
                                                height: themeRef.buttonIconSizeSm
                                                radius: themeRef.radiusSm
                                                color: settingsManager.autoScanTagsInterval === modelData.value 
                                                    ? themeRef.accent 
                                                    : (intervalArea.containsMouse ? themeRef.surfaceHover : themeRef.surface)
                                                border.width: settingsManager.autoScanTagsInterval === modelData.value ? 0 : 1
                                                border.color: intervalArea.containsMouse ? themeRef.accent : themeRef.border
                                                
                                                Behavior on color { ColorAnimation { duration: 100 } }
                                                
                                                MouseArea {
                                                    id: intervalArea
                                                    anchors.fill: parent
                                                    hoverEnabled: true
                                                    cursorShape: Qt.PointingHandCursor
                                                    onClicked: {
                                                        if (userActionTracker) {
                                                            userActionTracker.recordUserAction("Auto scan tags interval changed", {
                                                                "interval": modelData.value,
                                                                "type": "SettingsChange"
                                                            })
                                                        }
                                                        settingsManager.autoScanTagsInterval = modelData.value
                                                    }
                                                }
                                                
                                                Text {
                                                    anchors.centerIn: parent
                                                    text: modelData.label
                                                    color: settingsManager.autoScanTagsInterval === modelData.value 
                                                        ? themeRef.textOnAccent 
                                                        : themeRef.textPrimary
                                                    font.pixelSize: themeRef.fontSizeSm
                                                    font.family: themeRef.fontMono
                                                    font.weight: settingsManager.autoScanTagsInterval === modelData.value ? Font.Bold : Font.Normal
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        
                        // Manual scan button
                        Rectangle {
                            id: scanAllBtn
                            Layout.fillWidth: true
                            height: themeRef.inputHeight
                            radius: themeRef.radiusMd
                            color: scanAllArea.containsMouse ? themeRef.accent : themeRef.secondary
                            
                            property bool isScanning: false
                            
                            Behavior on color { ColorAnimation { duration: 150 } }
                            
                            MouseArea {
                                id: scanAllArea
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                enabled: !parent.isScanning
                                onClicked: {
                                    if (userActionTracker) {
                                        userActionTracker.recordUserAction("Manual tags scan for all providers started", {
                                            "type": "ApiRequest"
                                        })
                                    }
                                    parent.isScanning = true
                                    var providers = settingsManager.getAllProviders()
                                    for (var i = 0; i < providers.length; i++) {
                                        var p = providers[i]
                                        if (apiManager.supportsTagsFetch(p.apiId)) {
                                            apiManager.fetchTags(p.apiId)
                                        }
                                    }
                                    scanResetTimer.start()
                                }
                            }
                            
                            Timer {
                                id: scanResetTimer
                                interval: 5000
                                onTriggered: parent.isScanning = false
                            }
                            
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: themeRef.spacingMd
                                anchors.rightMargin: themeRef.spacingMd
                                spacing: themeRef.spacingSm
                                
                                Icon {
                                    size: themeRef.iconMd
                                    source: "resources/icons/refresh.svg"
                                    color: themeRef.textOnAccent
                                    
                                    RotationAnimation on rotation {
                                        running: scanAllBtn.isScanning
                                        loops: Animation.Infinite
                                        from: 0
                                        to: 360
                                        duration: 800
                                    }
                                }
                                
                                Text {
                                    Layout.fillWidth: true
                                    text: scanAllBtn.isScanning ? qsTr("Scanning...") : qsTr("Scan All APIs Now")
                                    color: themeRef.textOnAccent
                                    font.pixelSize: themeRef.fontSizeMd
                                    font.family: themeRef.fontPrimary
                                    font.weight: Font.Medium
                                }
                                
                                Icon {
                                    size: themeRef.iconSm
                                    source: "resources/icons/chevron-right.svg"
                                    color: themeRef.textOnAccent
                                    opacity: themeRef.opacityNormal
                                    visible: !scanAllBtn.isScanning
                                }
                            }
                        }
                        
                        // Info message
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingSm
                            
                            Icon {
                                size: themeRef.iconSm
                                source: "resources/icons/info.svg"
                                color: themeRef.textMuted
                            }
                            
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Scans APIs that support tag discovery. Minimum interval is 6 hours to prevent rate limiting.")
                                color: themeRef.textMuted
                                font.pixelSize: themeRef.fontSizeXs
                                font.family: themeRef.fontSecondary
                                wrapMode: Text.WordWrap
                            }
                        }
                    }
                }
                
                // Language section
                SettingsSection {
                    Layout.fillWidth: true
                    Layout.leftMargin: themeRef.pageMargin
                    Layout.rightMargin: themeRef.pageMargin
                    themeRef: root.themeRef
                    title: qsTr("Language")
                    subtitle: qsTr("Select application language")
                    iconType: "language"
                    
                    Row {
                        spacing: themeRef.spacingMd
                        
                        Repeater {
                            model: settingsManager.getAvailableLanguages()
                            
                            Rectangle {
                                id: langItemRect
                                width: themeRef.buttonWidthLg
                                height: themeRef.inputHeight
                                radius: themeRef.radiusMd
                                color: settingsManager.language === modelData ? themeRef.accent : 
                                       (langItemArea.containsMouse ? themeRef.surfaceHover : themeRef.surface)
                                border.width: settingsManager.language === modelData ? 0 : 1
                                border.color: langItemArea.containsMouse ? Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.3) : themeRef.border
                                
                                Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                                
                                MouseArea {
                                    id: langItemArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        if (userActionTracker) {
                                            userActionTracker.recordUserAction("Language changed", {
                                                "language": modelData,
                                                "type": "SettingsChange"
                                            })
                                        }
                                        settingsManager.language = modelData
                                    }
                                }
                                
                                Text {
                                    anchors.centerIn: parent
                                    text: modelData === "auto" ? qsTr("Auto") : settingsManager.getLanguageName(modelData)
                                    color: settingsManager.language === modelData ? themeRef.textOnAccent : themeRef.textPrimary
                                    font.pixelSize: themeRef.fontSizeMd
                                    font.bold: settingsManager.language === modelData
                                    font.family: themeRef.fontSecondary
                                }
                                
                                scale: langItemArea.containsMouse ? 1.02 : 1.0
                                Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                            }
                        }
                    }
                }
                
                // Theme section
                SettingsSection {
                    Layout.fillWidth: true
                    Layout.leftMargin: themeRef.pageMargin
                    Layout.rightMargin: themeRef.pageMargin
                    themeRef: root.themeRef
                    title: qsTr("Theme")
                    subtitle: qsTr("Choose application theme")
                    iconType: "theme"
                    
                    Row {
                        spacing: themeRef.spacingMd
                        
                        Repeater {
                            model: themeRef.availableThemes
                            
                            Rectangle {
                                id: themeItemRect
                                width: themeRef.buttonWidthXl
                                height: themeRef.buttonHeightXl
                                radius: themeRef.radiusMd
                                color: themeRef.currentThemeId === modelData.id ? themeRef.accent : 
                                       (themeItemArea.containsMouse ? themeRef.surfaceHover : themeRef.surface)
                                border.width: themeRef.currentThemeId === modelData.id ? 0 : 1
                                border.color: themeItemArea.containsMouse ? themeRef.accentGlow : themeRef.border
                                
                                Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                                
                                MouseArea {
                                    id: themeItemArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        if (userActionTracker) {
                                            userActionTracker.recordUserAction("Theme changed", {
                                                "theme": modelData.id,
                                                "type": "SettingsChange"
                                            })
                                        }
                                        themeRef.setTheme(modelData.id)
                                    }
                                }
                                
                                Column {
                                    anchors.centerIn: parent
                                    spacing: themeRef.spacingXs
                                    
                                    Icon {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        size: themeRef.iconLg
                                        source: modelData.isDark ? "resources/icons/moon.svg" : "resources/icons/sun.svg"
                                        color: themeRef.currentThemeId === modelData.id ? themeRef.textOnAccent : themeRef.textSecondary
                                    }
                                    
                                    Text {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        text: modelData.name
                                        color: themeRef.currentThemeId === modelData.id ? themeRef.textOnAccent : themeRef.textPrimary
                                        font.pixelSize: themeRef.fontSizeSm
                                        font.bold: themeRef.currentThemeId === modelData.id
                                        font.family: themeRef.fontSecondary
                                    }
                                }
                                
                                // Selected indicator
                                Rectangle {
                                    anchors.bottom: parent.bottom
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    anchors.bottomMargin: themeRef.spacingXs
                                    width: themeRef.spacingXl
                                    height: themeRef.separatorWidth * 3
                                    radius: themeRef.radiusXs
                                    color: themeRef.currentThemeId === modelData.id ? themeRef.textOnAccent : themeRef.transparent
                                    visible: themeRef.currentThemeId === modelData.id
                                }
                                
                                scale: themeItemArea.containsMouse ? 1.02 : 1.0
                                Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                            }
                        }
                    }
                }
                
                // Cache section
                SettingsSection {
                    Layout.fillWidth: true
                    Layout.leftMargin: themeRef.pageMargin
                    Layout.rightMargin: themeRef.pageMargin
                    themeRef: root.themeRef
                    title: qsTr("Cache")
                    subtitle: qsTr("Manage cached images")
                    iconType: "cache"
                    
                    ColumnLayout {
                        width: parent.width
                        spacing: themeRef.spacingLg
                        
                        // Statistics
                        Column {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingMd
                            
                            // Permanent cache info
                            Rectangle {
                                width: parent.width
                                height: cacheDbRow.height + themeRef.spacingMd * 2
                                radius: themeRef.radiusMd
                                color: themeRef.backgroundTertiary
                                border.width: themeRef.borderWidthThin
                                border.color: themeRef.border
                                
                                RowLayout {
                                    id: cacheDbRow
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.margins: themeRef.spacingMd
                                    spacing: themeRef.spacingMd
                                    
                                    Column {
                                        Layout.fillWidth: true
                                        spacing: themeRef.spacingXs
                                        
                                        Row {
                                            spacing: themeRef.spacingSm
                                            
                                            Text {
                                                text: qsTr("Saved images:")
                                                color: themeRef.textSecondary
                                                font.pixelSize: themeRef.fontSizeSm
                                                font.family: themeRef.fontSecondary
                                            }
                                            
                                            Text {
                                                text: imageManager.cachedCount + " " + qsTr("images")
                                                color: themeRef.accent
                                                font.pixelSize: themeRef.fontSizeSm
                                                font.bold: true
                                                font.family: themeRef.fontMono
                                            }
                                            
                                            Text {
                                                text: "(" + (cacheManager ? cacheManager.diskCacheSizeMB.toFixed(2) : "0.00") + " " + qsTr("MB") + ")"
                                                color: themeRef.textMuted
                                                font.pixelSize: themeRef.fontSizeSm
                                                font.family: themeRef.fontMono
                                            }
                                        }
                                        
                                        Text {
                                            text: qsTr("Images saved permanently for offline access")
                                            color: themeRef.textMuted
                                            font.pixelSize: themeRef.fontSizeXxs
                                            font.family: themeRef.fontSecondary
                                            font.italic: true
                                        }
                                    }
                                    
                                    Rectangle {
                                        id: clearDbCacheBtn
                                        width: clearDbCacheRow.width + themeRef.spacingMd * 2
                                        height: themeRef.buttonIconSizeSm
                                        radius: themeRef.radiusSm
                                        color: clearDbCacheArea.containsMouse ? themeRef.error : themeRef.surface
                                        border.width: themeRef.borderWidthThin
                                        border.color: clearDbCacheArea.containsMouse ? themeRef.error : themeRef.border
                                        
                                        property bool isClearing: false
                                        
                                        MouseArea {
                                            id: clearDbCacheArea
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            cursorShape: Qt.PointingHandCursor
                                            enabled: !parent.isClearing
                                            onClicked: {
                                                if (userActionTracker) {
                                                    userActionTracker.recordUserAction("Database cache cleared", {
                                                        "type": "SettingsChange"
                                                    })
                                                }
                                                parent.isClearing = true
                                                imageManager.clearCache()
                                                // Сбросить флаг через небольшую задержку
                                                clearDbCacheTimer.start()
                                            }
                                        }
                                        
                                        Timer {
                                            id: clearDbCacheTimer
                                            interval: 2000
                                            onTriggered: clearDbCacheBtn.isClearing = false
                                        }
                                        
                                        Row {
                                            id: clearDbCacheRow
                                            anchors.centerIn: parent
                                            spacing: themeRef.spacingXs
                                            
                                            Icon {
                                                size: themeRef.iconXs
                                                source: clearDbCacheBtn.isClearing ? "resources/icons/loader.svg" : "resources/icons/delete.svg"
                                                color: clearDbCacheArea.containsMouse ? themeRef.textPrimary : themeRef.textSecondary
                                                anchors.verticalCenter: parent.verticalCenter
                                                
                                                RotationAnimation on rotation {
                                                    running: clearDbCacheBtn.isClearing
                                                    loops: Animation.Infinite
                                                    from: 0
                                                    to: 360
                                                    duration: 1000
                                                }
                                            }
                                            
                                            Text {
                                                text: clearDbCacheBtn.isClearing ? qsTr("Clearing...") : qsTr("Clear")
                                                color: clearDbCacheArea.containsMouse ? themeRef.textPrimary : themeRef.textSecondary
                                                font.pixelSize: themeRef.fontSizeXs
                                                font.family: themeRef.fontSecondary
                                                anchors.verticalCenter: parent.verticalCenter
                                            }
                                        }
                                    }
                                }
                            }
                            
                            // Temporary cache info
                            Rectangle {
                                width: parent.width
                                height: cacheTempRow.height + themeRef.spacingMd * 2
                                radius: themeRef.radiusMd
                                color: themeRef.backgroundTertiary
                                border.width: themeRef.borderWidthThin
                                border.color: themeRef.border
                                
                                RowLayout {
                                    id: cacheTempRow
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.margins: themeRef.spacingMd
                                    spacing: themeRef.spacingMd
                                    
                                    Column {
                                        Layout.fillWidth: true
                                        spacing: themeRef.spacingXs
                                        
                                        Row {
                                            spacing: themeRef.spacingSm
                                            
                                            Text {
                                                text: qsTr("Gallery cache:")
                                                color: themeRef.textSecondary
                                                font.pixelSize: themeRef.fontSizeSm
                                                font.family: themeRef.fontSecondary
                                            }
                                            
                                            Text {
                                                text: (cacheManager ? cacheManager.temporaryCacheCount : 0) + " " + qsTr("images")
                                                color: themeRef.secondary
                                                font.pixelSize: themeRef.fontSizeSm
                                                font.bold: true
                                                font.family: themeRef.fontMono
                                            }
                                            
                                            Text {
                                                text: "(" + (cacheManager ? cacheManager.temporaryCacheSizeMB.toFixed(2) : "0.00") + " " + qsTr("MB") + ")"
                                                color: themeRef.textMuted
                                                font.pixelSize: themeRef.fontSizeSm
                                                font.family: themeRef.fontMono
                                            }
                                        }
                                        
                                        Text {
                                            text: qsTr("Temporary cache for gallery preview, cleared automatically on exit")
                                            color: themeRef.textMuted
                                            font.pixelSize: themeRef.fontSizeXxs
                                            font.family: themeRef.fontSecondary
                                            font.italic: true
                                        }
                                    }
                                    
                                    Rectangle {
                                        id: clearTempCacheBtn
                                        width: clearTempCacheRow.width + themeRef.spacingMd * 2
                                        height: themeRef.buttonIconSizeSm
                                        radius: themeRef.radiusSm
                                        color: clearTempCacheArea.containsMouse ? themeRef.warning : themeRef.surface
                                        border.width: themeRef.borderWidthThin
                                        border.color: clearTempCacheArea.containsMouse ? themeRef.warning : themeRef.border
                                        
                                        property bool isClearing: false
                                        
                                        MouseArea {
                                            id: clearTempCacheArea
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            cursorShape: Qt.PointingHandCursor
                                            enabled: !parent.isClearing
                                            onClicked: {
                                                if (userActionTracker) {
                                                    userActionTracker.recordUserAction("Temporary cache cleared", {
                                                        "type": "SettingsChange"
                                                    })
                                                }
                                                parent.isClearing = true
                                                imageManager.clearTemporaryCache()
                                                clearTempCacheTimer.start()
                                            }
                                        }
                                        
                                        Timer {
                                            id: clearTempCacheTimer
                                            interval: 1500
                                            onTriggered: clearTempCacheBtn.isClearing = false
                                        }
                                        
                                        Row {
                                            id: clearTempCacheRow
                                            anchors.centerIn: parent
                                            spacing: themeRef.spacingXs
                                            
                                            Icon {
                                                size: themeRef.iconXs
                                                source: clearTempCacheBtn.isClearing ? "resources/icons/loader.svg" : "resources/icons/delete.svg"
                                                color: clearTempCacheArea.containsMouse ? themeRef.textPrimary : themeRef.textSecondary
                                                anchors.verticalCenter: parent.verticalCenter
                                                
                                                RotationAnimation on rotation {
                                                    running: clearTempCacheBtn.isClearing
                                                    loops: Animation.Infinite
                                                    from: 0
                                                    to: 360
                                                    duration: 1000
                                                }
                                            }
                                            
                                            Text {
                                                text: clearTempCacheBtn.isClearing ? qsTr("Clearing...") : qsTr("Clear")
                                                color: clearTempCacheArea.containsMouse ? themeRef.textPrimary : themeRef.textSecondary
                                                font.pixelSize: themeRef.fontSizeXs
                                                font.family: themeRef.fontSecondary
                                                anchors.verticalCenter: parent.verticalCenter
                                            }
                                        }
                                    }
                                }
                            }
                            
                            // Total loaded info
                            Row {
                                spacing: themeRef.spacingSm
                                
                                Icon {
                                    size: themeRef.iconXs
                                    source: "resources/icons/circle.svg"
                                    color: imageManager.totalCount > 0 ? themeRef.success : themeRef.textMuted
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                
                                Text {
                                    text: qsTr("Total loaded:")
                                    color: themeRef.textMuted
                                    font.pixelSize: themeRef.fontSizeSm
                                    font.family: themeRef.fontSecondary
                                }
                                
                                Text {
                                    text: imageManager.totalCount.toString()
                                    color: themeRef.textSecondary
                                    font.pixelSize: themeRef.fontSizeSm
                                    font.bold: true
                                    font.family: themeRef.fontMono
                                }
                            }
                            
                        }
                    }
                }
                
                // Spacer
                Item { Layout.preferredHeight: themeRef.spacingXxl }
            }
        }
        
        // API Editor panel
        Rectangle {
            id: editorPanel
            Layout.preferredWidth: root.showApiEditor ? 420 : 0
            Layout.fillHeight: true
            color: themeRef.glass
            clip: true
            
            Behavior on Layout.preferredWidth {
                NumberAnimation { duration: themeRef.animNormal; easing.type: Easing.OutCubic }
            }
            
            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: themeRef.separatorWidth
                
                gradient: Gradient {
                    GradientStop { position: 0.0; color: themeRef.accent }
                    GradientStop { position: 0.2; color: themeRef.border }
                    GradientStop { position: 0.8; color: themeRef.border }
                    GradientStop { position: 1.0; color: themeRef.transparent }
                }
                opacity: themeRef.opacityMuted
            }
            
            Loader {
                id: apiEditorLoader
                anchors.fill: parent
                anchors.leftMargin: 1
                active: root.showApiEditor
                visible: active
                
                sourceComponent: ApiEditor {
                    themeRef: root.themeRef
                    apiManager: root.providerManager
                    
                    Component.onCompleted: {
                        if (root.editingApiId.length > 0) {
                            for (var i = 0; i < apiModel.count; i++) {
                                var api = apiModel.getApi(i)
                                if (api.id === root.editingApiId) {
                                    startEditing(api.id, api.name, api.url)
                                    break
                                }
                            }
                        } else {
                            startAdding()
                        }
                    }
                    
                    onSaveRequested: function(config) {
                        const editingId = root.editingApiId
                        if (!config.isBuiltIn) {
                            if (userActionTracker) {
                                userActionTracker.recordUserAction(editingId ? "API updated" : "API added", {
                                    "apiId": editingId,
                                    "apiName": config.name,
                                    "type": "SettingsChange"
                                })
                            }
                            if (editingId) {
                                for (let i = 0; i < apiModel.count; ++i) {
                                    if (apiModel.getApi(i).id === editingId) {
                                        apiModel.updateApi(i, config.name, config.baseUrl)
                                        break
                                    }
                                }
                            } else {
                                apiModel.addApi(config.name, config.baseUrl)
                            }
                        }
                        apiManager.cancelTagsDiscovery()
                        root.showApiEditor = false
                        apiEditorLoader.active = false
                    }

                    onCancelRequested: {
                        apiManager.cancelTagsDiscovery()
                        if (userActionTracker) {
                            userActionTracker.recordUserAction("API editor cancelled", {
                                "type": "SettingsChange"
                            })
                        }
                        root.showApiEditor = false
                        apiEditorLoader.active = false
                    }
                }
            }
        }
    }
    
    // Toggle switch component
    component ToggleSwitch: Rectangle {
        id: toggle
        width: themeRef.toggleWidth
        height: themeRef.toggleHeight
        radius: themeRef.toggleRadius
        color: checked ? themeRef.accent : themeRef.backgroundTertiary
        border.width: checked ? 0 : 1
        border.color: themeRef.border
        
        required property QtObject themeRef
        property bool checked: false
        
        signal toggled()
        
        Behavior on color { ColorAnimation { duration: themeRef.animFast } }
        
        Rectangle {
            x: toggle.checked ? parent.width - width - 3 : 3
            anchors.verticalCenter: parent.verticalCenter
            width: themeRef.toggleThumbSize
            height: themeRef.toggleThumbSize
            radius: themeRef.toggleThumbRadius
            color: toggle.checked ? themeRef.textOnAccent : themeRef.textMuted
            
            Behavior on x {
                NumberAnimation { duration: themeRef.animFast; easing.type: Easing.OutCubic }
            }
        }
        
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                toggle.checked = !toggle.checked
                toggle.toggled()
            }
        }
    }
    
    // Settings row component
    component SettingsRow: RowLayout {
        id: settingsRow
        
        required property QtObject themeRef
        property string title: ""
        property string subtitle: ""
        default property alias content: contentItem.children
        
        Column {
            Layout.fillWidth: true
                                                                spacing: themeRef.spacingXs
            
            Text {
                text: settingsRow.title
                color: themeRef.textPrimary
                font.pixelSize: themeRef.fontSizeMd
                font.family: themeRef.fontSecondary
            }
            
            Text {
                text: settingsRow.subtitle
                color: themeRef.textMuted
                font.pixelSize: themeRef.fontSizeSm
                font.family: themeRef.fontSecondary
                visible: text.length > 0
            }
        }
        
        Item {
            id: contentItem
            Layout.preferredWidth: childrenRect.width
            Layout.preferredHeight: childrenRect.height
        }
    }
    
    // Settings section component
    component SettingsSection: Rectangle {
        id: section
        color: themeRef.surface
        radius: themeRef.radiusLg
        border.width: themeRef.borderWidthThin
        border.color: themeRef.border
        implicitHeight: sectionContent.implicitHeight + themeRef.spacingXl * 2
        
        required property QtObject themeRef
        property string title: ""
        property string subtitle: ""
        property string iconType: ""
        property alias headerContent: headerContentLoader.sourceComponent
        default property alias content: contentColumn.children
        
        ColumnLayout {
            id: sectionContent
            anchors.fill: parent
            anchors.margins: themeRef.spacingXl
            spacing: themeRef.spacingLg
            
            RowLayout {
                Layout.fillWidth: true
                spacing: themeRef.spacingMd
                
                // Section icon
                Icon {
                    size: themeRef.iconLg
                    visible: section.iconType.length > 0
                    source: {
                        if (section.iconType === "api") return "resources/icons/link.svg"
                        if (section.iconType === "display") return "resources/icons/monitor.svg"
                        if (section.iconType === "language") return "resources/icons/language.svg"
                        if (section.iconType === "theme") return "resources/icons/palette.svg"
                        if (section.iconType === "cache") return "resources/icons/cache.svg"
                        return ""
                    }
                    color: themeRef.accent
                }
                
                Column {
                    Layout.fillWidth: true
                    spacing: themeRef.spacingXxs
                    
                    Text {
                        text: section.title
                        color: themeRef.textPrimary
                        font.pixelSize: themeRef.fontSizeXl
                        font.bold: true
                        font.family: themeRef.fontSecondary
                    }
                    
                    Text {
                        text: section.subtitle
                        color: themeRef.textMuted
                        font.pixelSize: themeRef.fontSizeSm
                        font.family: themeRef.fontSecondary
                        visible: text.length > 0
                    }
                }
                
                Loader {
                    id: headerContentLoader
                    active: sourceComponent !== null
                }
            }
            
            ColumnLayout {
                id: contentColumn
                Layout.fillWidth: true
                spacing: themeRef.spacingMd
            }
        }
    }
}
