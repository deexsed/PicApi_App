import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    color: themeRef.transparent
    
    required property QtObject themeRef
    required property QtObject apiManagerRef  // Для получения списка провайдеров
    property string selectedTag: ""
    property string selectedApi: ""
    
    // Динамический список провайдеров
    property var providerList: apiManagerRef ? apiManagerRef.getAvailableProviders() : []
    
    signal tagSelected(string tag)
    signal apiSelected(string api)
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: themeRef.spacingLg
        spacing: themeRef.spacingLg
        
        // Header
        RowLayout {
            Layout.fillWidth: true
            spacing: themeRef.spacingMd
            
            // Filter icon
            Icon {
                size: themeRef.iconMd
                source: "resources/icons/filter.svg"
                color: themeRef.accent
            }
            
            Text {
                text: qsTr("Filters")
                color: themeRef.textPrimary
                font.pixelSize: themeRef.fontSizeLg
                font.bold: true
                font.family: themeRef.fontDisplay
                font.letterSpacing: themeRef.letterSpacingNormal
            }
            
            Item { Layout.fillWidth: true }
            
            // View toggle (list/grid style)
            Rectangle {
                Layout.preferredWidth: themeRef.buttonHeightSm
                Layout.preferredHeight: themeRef.buttonHeightSm
                radius: themeRef.radiusSm
                color: listViewHover.hovered ? themeRef.surfaceHover : themeRef.transparent
                border.width: listViewHover.hovered ? themeRef.borderWidthThin : themeRef.borderWidthNone
                border.color: themeRef.border
                
                property bool listView: false
                
                HoverHandler { id: listViewHover }
                TapHandler { onTapped: parent.listView = !parent.listView }
                
                Icon {
                    anchors.centerIn: parent
                    size: themeRef.iconSm
                    source: parent.listView ? "resources/icons/grid.svg" : "resources/icons/list.svg"
                    color: listViewHover.hovered ? themeRef.accent : themeRef.textSecondary
                }
            }
            
            // Clear filters button
            Rectangle {
                Layout.preferredWidth: resetRow.width + themeRef.spacingMd * 2
                Layout.preferredHeight: themeRef.buttonHeightSm
                radius: themeRef.radiusSm
                color: clearHover.hovered ? themeRef.surfaceHover : themeRef.surface
                border.width: themeRef.borderWidthThin
                border.color: clearHover.hovered ? themeRef.accent : themeRef.border
                visible: root.selectedTag.length > 0 || root.selectedApi.length > 0
                
                Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
                
                HoverHandler { id: clearHover }
                TapHandler {
                    onTapped: {
                        if (userActionTracker) {
                            userActionTracker.recordUserAction("Filters cleared", {
                                "type": "FilterChange"
                            })
                        }
                        root.selectedTag = ""
                        root.selectedApi = ""
                        root.tagSelected("")
                        root.apiSelected("")
                    }
                }
                
                Row {
                    id: resetRow
                    anchors.centerIn: parent
                    spacing: themeRef.spacingXs
                    
                    Icon {
                        size: themeRef.iconXs
                        source: "resources/icons/close.svg"
                        color: themeRef.textSecondary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                    text: qsTr("Reset")
                        color: themeRef.textSecondary
                    font.pixelSize: themeRef.fontSizeSm
                        font.family: themeRef.fontSecondary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
        }
        
        // Separator with gradient
        Item {
            Layout.fillWidth: true
            height: themeRef.separatorWidth
            
            Rectangle {
                anchors.fill: parent
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: themeRef.accent }
                    GradientStop { position: 0.3; color: themeRef.border }
                    GradientStop { position: 1.0; color: themeRef.transparent }
                }
                opacity: themeRef.opacityDisabled
            }
        }
        
        Item { height: themeRef.spacingXs }
        
        // API filter section
        Row {
            spacing: themeRef.spacingSm
            
            Icon {
                size: themeRef.iconXs
                source: "resources/icons/link.svg"
                color: themeRef.textMuted
                anchors.verticalCenter: parent.verticalCenter
            }
            
        Text {
            text: qsTr("Source")
                color: themeRef.textSecondary
            font.pixelSize: themeRef.fontSizeSm
                font.family: themeRef.fontMono
                font.letterSpacing: themeRef.letterSpacingTight
            }
        }
        
        Flow {
            Layout.fillWidth: true
            spacing: themeRef.spacingSm
            
            Repeater {
                model: root.providerList
                
                delegate: Rectangle {
                    required property var modelData
                    
                    width: chipText.implicitWidth + themeRef.spacingLg
                    height: themeRef.buttonHeightSm
                    radius: themeRef.radiusSm
                    color: root.selectedApi === modelData.id ? themeRef.accent : 
                           (chipHover.hovered ? themeRef.surfaceHover : themeRef.surface)
                    border.width: root.selectedApi === modelData.id ? themeRef.borderWidthNone : themeRef.borderWidthThin
                    border.color: chipHover.hovered ? Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.4) : themeRef.border
                    
                    Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                    Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
                    
                    HoverHandler { id: chipHover }
                    TapHandler {
                        onTapped: {
                            if (root.selectedApi === modelData.id) {
                                root.selectedApi = ""
                                root.apiSelected("")
                            } else {
                                root.selectedApi = modelData.id
                                root.apiSelected(modelData.id)
                            }
                        }
                    }
                    
                    Text {
                        id: chipText
                        anchors.centerIn: parent
                        text: modelData.name
                        color: root.selectedApi === modelData.id ? themeRef.textOnAccent : themeRef.textPrimary
                        font.pixelSize: themeRef.fontSizeSm
                        font.family: themeRef.fontMono
                        font.bold: root.selectedApi === modelData.id
                    }
                    
                    scale: chipHover.hovered ? 1.02 : 1.0
                    Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                    }
                }
            }
        
        Item { height: themeRef.spacingSm }
        
        // Tag filter section
        Row {
            spacing: themeRef.spacingSm
            
            Icon {
                size: themeRef.iconXs
                source: "resources/icons/tag.svg"
                color: themeRef.textMuted
                anchors.verticalCenter: parent.verticalCenter
            }
            
        Text {
            text: qsTr("Tags")
                color: themeRef.textSecondary
            font.pixelSize: themeRef.fontSizeSm
                font.family: themeRef.fontMono
                font.letterSpacing: themeRef.letterSpacingTight
            }
            
            // Tag count badge
            Rectangle {
                width: tagCountRow.width + themeRef.spacingSm
                height: themeRef.tagHeightSm
                radius: themeRef.radiusXs
                color: themeRef.accentMuted
                visible: tagModel.count > 0
                
                Row {
                    id: tagCountRow
                    anchors.centerIn: parent
                    spacing: themeRef.spacingXxs
                    
                    Icon {
                        size: themeRef.iconXs
                        source: "resources/icons/hash.svg"
                        color: themeRef.accent
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        id: tagCountText
                        text: tagModel.count
                        color: themeRef.accent
                        font.pixelSize: themeRef.fontSizeXs
                        font.family: themeRef.fontMono
                        font.bold: true
                    }
                }
            }
        }
        
        // Tags scroll area
        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            clip: true
            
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
                }
            }
            
            Flow {
                width: parent.width
                spacing: themeRef.spacingSm
                
                Repeater {
                    model: tagModel
                    
                    delegate: Rectangle {
                        width: tagChipText.implicitWidth + themeRef.spacingLg
                        height: themeRef.inputHeightSm
                        radius: themeRef.radiusSm
                        color: root.selectedTag === model.name ? themeRef.accent : 
                               (tagChipHover.hovered ? themeRef.surfaceHover : themeRef.surface)
                        border.width: root.selectedTag === model.name ? themeRef.borderWidthNone : themeRef.borderWidthThin
                        border.color: tagChipHover.hovered ? Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.4) : themeRef.border
                        
                        Behavior on color { ColorAnimation { duration: themeRef.animFast } }
                        Behavior on border.color { ColorAnimation { duration: themeRef.animFast } }
                        
                        HoverHandler { id: tagChipHover }
                        TapHandler {
                            onTapped: {
                                if (root.selectedTag === model.name) {
                                    root.selectedTag = ""
                                    root.tagSelected("")
                                } else {
                                    root.selectedTag = model.name
                                    root.tagSelected(model.name)
                                }
                            }
                        }
                        
                        Text {
                            id: tagChipText
                            anchors.centerIn: parent
                            text: model.name
                            color: root.selectedTag === model.name ? themeRef.textOnAccent : themeRef.textPrimary
                            font.pixelSize: themeRef.fontSizeSm
                            font.family: themeRef.fontMono
                            font.bold: root.selectedTag === model.name
                        }
                        
                        scale: tagChipHover.hovered ? themeRef.scaleHover : 1.0
                        Behavior on scale { NumberAnimation { duration: themeRef.animFast } }
                    }
                }
            }
        }
        
        // Bottom info
        Rectangle {
            Layout.fillWidth: true
            height: themeRef.separatorWidth
            color: themeRef.border
            opacity: themeRef.opacityDisabled
        }
        
        Row {
            Layout.alignment: Qt.AlignRight
            spacing: themeRef.spacingXs
            
            Text {
                text: qsTr("Loaded:")
                color: themeRef.textMuted
                font.pixelSize: themeRef.fontSizeXs
                font.family: themeRef.fontMono
            }
            
            Text {
                text: tagModel.count + " " + qsTr("tags")
                color: themeRef.textSecondary
            font.pixelSize: themeRef.fontSizeXs
                font.family: themeRef.fontMono
            }
        }
    }
}
