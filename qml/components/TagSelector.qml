import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    color: themeRef.backgroundSecondary
    
    required property QtObject themeRef
    property string selectedTag: ""
    property string selectedApi: ""
    
    signal tagSelected(string tag)
    signal apiSelected(string api)
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: themeRef.spacingLg
        spacing: themeRef.spacingMd
        
        // Header
        RowLayout {
            Layout.fillWidth: true
            spacing: themeRef.spacingMd
            
            Text {
                text: qsTr("Filters")
                color: "#ffffff"
                font.pixelSize: themeRef.fontSizeXl
                font.bold: true
                font.family: themeRef.fontFamily
            }
            
            Item { Layout.fillWidth: true }
            
            // Clear filters button
            Rectangle {
                Layout.preferredWidth: 80
                Layout.preferredHeight: 32
                radius: themeRef.radiusSm
                color: clearHover.hovered ? themeRef.backgroundHover : "transparent"
                border.width: 1
                border.color: themeRef.border
                visible: root.selectedTag.length > 0 || root.selectedApi.length > 0
                
                HoverHandler { id: clearHover }
                TapHandler {
                    onTapped: {
                        root.selectedTag = ""
                        root.selectedApi = ""
                        root.tagSelected("")
                        root.apiSelected("")
                    }
                }
                
                Text {
                    anchors.centerIn: parent
                    text: qsTr("Reset")
                    color: "#ffffff"
                    font.pixelSize: themeRef.fontSizeSm
                    font.family: themeRef.fontFamily
                }
            }
        }
        
        // Separator
        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: themeRef.border
        }
        
        // API filter
        Text {
            text: qsTr("Source")
            color: "#cccccc"
            font.pixelSize: themeRef.fontSizeSm
            font.family: themeRef.fontFamily
            Layout.topMargin: themeRef.spacingSm
        }
        
        Flow {
            Layout.fillWidth: true
            spacing: themeRef.spacingSm
            
            Repeater {
                model: ["waifu.pics", "waifu.im", "nekos.best"]
                
                delegate: Rectangle {
                    width: chipText.implicitWidth + themeRef.spacingLg
                    height: 34
                    radius: themeRef.radiusMd
                    color: root.selectedApi === modelData ? themeRef.accent : 
                           (chipHover.hovered ? themeRef.backgroundHover : themeRef.backgroundTertiary)
                    
                    Behavior on color {
                        ColorAnimation { duration: themeRef.animFast }
                    }
                    
                    HoverHandler { id: chipHover }
                    TapHandler {
                        onTapped: {
                            if (root.selectedApi === modelData) {
                                root.selectedApi = ""
                                root.apiSelected("")
                            } else {
                                root.selectedApi = modelData
                                root.apiSelected(modelData)
                            }
                        }
                    }
                    
                    Text {
                        id: chipText
                        anchors.centerIn: parent
                        text: modelData
                        color: root.selectedApi === modelData ? "#0a0a0a" : "#ffffff"
                        font.pixelSize: themeRef.fontSizeSm
                        font.family: themeRef.fontFamily
                    }
                }
            }
        }
        
        // Tag filter
        Text {
            text: qsTr("Tags")
            color: "#cccccc"
            font.pixelSize: themeRef.fontSizeSm
            font.family: themeRef.fontFamily
            Layout.topMargin: themeRef.spacingMd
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
                    implicitWidth: 6
                    color: "transparent"
                }
                
                contentItem: Rectangle {
                    implicitWidth: 6
                    radius: 3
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
                        height: 34
                        radius: themeRef.radiusMd
                        color: root.selectedTag === model.name ? themeRef.accent : 
                               (tagChipHover.hovered ? themeRef.backgroundHover : themeRef.backgroundTertiary)
                        
                        Behavior on color {
                            ColorAnimation { duration: themeRef.animFast }
                        }
                        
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
                            color: root.selectedTag === model.name ? "#0a0a0a" : "#ffffff"
                            font.pixelSize: themeRef.fontSizeSm
                            font.family: themeRef.fontFamily
                        }
                    }
                }
            }
        }
        
        // Info text
        Text {
            Layout.fillWidth: true
            text: qsTr("%1 tags loaded").arg(tagModel.count)
            color: "#999999"
            font.pixelSize: themeRef.fontSizeXs
            font.family: themeRef.fontFamily
            horizontalAlignment: Text.AlignRight
        }
    }
}
