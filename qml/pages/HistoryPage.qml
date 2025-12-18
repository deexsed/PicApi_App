import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Rectangle {
    id: root
    color: "transparent"
    
    required property QtObject themeRef
    
    signal imageClicked(string imageId, int index)
    signal refreshRequested()
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: themeRef.pageMargin
        spacing: themeRef.spacingLg
        
        // Header
        RowLayout {
            Layout.fillWidth: true
            spacing: themeRef.spacingMd
            
            Column {
                Layout.fillWidth: true
                spacing: themeRef.spacingXs
                
                Text {
                    text: qsTr("History")
                    color: themeRef.textPrimary
                    font.pixelSize: themeRef.fontSizeXxl
                    font.weight: Font.Bold
                    font.family: themeRef.fontPrimary
                }
                
                Text {
                    text: qsTr("Your recently viewed images")
                    color: themeRef.textMuted
                    font.pixelSize: themeRef.fontSizeSm
                    font.family: themeRef.fontSecondary
                }
            }
            
            // History count badge
            Rectangle {
                visible: historyListModel.count > 0
                width: historyCountText.width + themeRef.spacingMd * 2
                height: 32
                radius: 16
                color: themeRef.secondary
                
                Text {
                    id: historyCountText
                    anchors.centerIn: parent
                    text: historyListModel.count + " " + qsTr("images")
                    color: themeRef.textOnAccent
                    font.pixelSize: themeRef.fontSizeSm
                    font.family: themeRef.fontMono
                    font.weight: Font.Medium
                }
            }
            
            // Clear history button
            Rectangle {
                visible: historyListModel.count > 0
                width: clearHistoryRow.width + themeRef.spacingMd * 2
                height: 36
                radius: themeRef.radiusMd
                color: clearHistoryArea.containsMouse ? themeRef.error : themeRef.surface
                border.width: clearHistoryArea.containsMouse ? 0 : 1
                border.color: themeRef.border
                
                Behavior on color { ColorAnimation { duration: 100 } }
                
                MouseArea {
                    id: clearHistoryArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        imageManager.clearHistory()
                    }
                }
                
                Row {
                    id: clearHistoryRow
                    anchors.centerIn: parent
                    spacing: themeRef.spacingXs
                    
                    Icon {
                        size: 16
                        source: "resources/icons/delete.svg"
                        color: clearHistoryArea.containsMouse ? themeRef.textOnAccent : themeRef.textSecondary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    
                    Text {
                        text: qsTr("Clear")
                        color: clearHistoryArea.containsMouse ? themeRef.textOnAccent : themeRef.textSecondary
                        font.pixelSize: themeRef.fontSizeSm
                        font.family: themeRef.fontSecondary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }
        }
        
        // Content
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            
            // Empty state
            Column {
                anchors.centerIn: parent
                spacing: themeRef.spacingLg
                visible: historyListModel.count === 0
                
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 100
                    height: 100
                    radius: 50
                    color: themeRef.surfaceHover
                    
                    Icon {
                        anchors.centerIn: parent
                        size: 48
                        source: "resources/icons/clock.svg"
                        color: themeRef.textMuted
                    }
                }
                
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("No history yet")
                    color: themeRef.textSecondary
                    font.pixelSize: themeRef.fontSizeLg
                    font.family: themeRef.fontSecondary
                }
                
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Images you view will appear here")
                    color: themeRef.textMuted
                    font.pixelSize: themeRef.fontSizeSm
                    font.family: themeRef.fontSecondary
                }
            }
            
            // History grid
            ScrollView {
                anchors.fill: parent
                clip: true
                visible: historyListModel.count > 0
                
                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                    
                    contentItem: Rectangle {
                        implicitWidth: 6
                        radius: 3
                        color: themeRef.accent
                        opacity: 0.5
                    }
                }
                
                GridView {
                    id: historyGrid
                    width: parent.width
                    cellWidth: {
                        var cols = Math.max(2, Math.floor(width / 220))
                        return width / cols
                    }
                    cellHeight: cellWidth * 0.75 + 50
                    
                    model: historyListModel
                    
                    delegate: Item {
                        id: historyDelegate
                        width: historyGrid.cellWidth
                        height: historyGrid.cellHeight
                        
                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: themeRef.spacingSm
                            radius: themeRef.radiusMd
                            color: historyItemArea.containsMouse ? themeRef.surfaceHover : themeRef.surface
                            border.width: 1
                            border.color: historyItemArea.containsMouse ? themeRef.accent : themeRef.border
                            clip: true
                            
                            Behavior on color { ColorAnimation { duration: 100 } }
                            Behavior on border.color { ColorAnimation { duration: 100 } }
                            
                            MouseArea {
                                id: historyItemArea
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    var idx = imageModel.indexOf(model.imageId)
                                    if (idx >= 0) {
                                        root.imageClicked(model.imageId, idx)
                                    }
                                }
                            }
                            
                            ColumnLayout {
                                anchors.fill: parent
                                spacing: 0
                                
                                // Image container with rounded top corners
                                Item {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    clip: true
                                    
                                    Rectangle {
                                        id: imageContainer
                                        anchors.fill: parent
                                        anchors.bottomMargin: -themeRef.radiusMd
                                        radius: themeRef.radiusMd
                                        color: themeRef.backgroundTertiary
                                        clip: true
                                        
                                        Image {
                                            anchors.fill: parent
                                            anchors.bottomMargin: themeRef.radiusMd
                                            source: model.isCached 
                                                ? "image://cached/" + model.imageId 
                                                : model.imageUrl
                                            fillMode: Image.PreserveAspectCrop
                                            asynchronous: true
                                            
                                            // Loading placeholder
                                            Rectangle {
                                                anchors.fill: parent
                                                color: themeRef.backgroundTertiary
                                                visible: parent.status === Image.Loading
                                                
                                                Icon {
                                                    anchors.centerIn: parent
                                                    size: 24
                                                    source: "resources/icons/loader.svg"
                                                    color: themeRef.textMuted
                                                    
                                                    RotationAnimation on rotation {
                                                        running: parent.parent.visible
                                                        loops: Animation.Infinite
                                                        from: 0
                                                        to: 360
                                                        duration: 1000
                                                    }
                                                }
                                            }
                                        }
                                        
                                        // Favorite badge
                                        Rectangle {
                                            anchors.top: parent.top
                                            anchors.right: parent.right
                                            anchors.margins: themeRef.spacingXs
                                            width: 28
                                            height: 28
                                            radius: 14
                                            color: Qt.rgba(0, 0, 0, 0.6)
                                            visible: model.isFavorite
                                            
                                            Icon {
                                                anchors.centerIn: parent
                                                size: 14
                                                source: "resources/icons/heart.svg"
                                                color: themeRef.error
                                            }
                                        }
                                        
                                        // Saved/Downloaded badge
                                        Rectangle {
                                            anchors.top: parent.top
                                            anchors.left: parent.left
                                            anchors.margins: themeRef.spacingXs
                                            width: 28
                                            height: 28
                                            radius: 14
                                            color: Qt.rgba(0, 0, 0, 0.6)
                                            visible: model.isCached
                                            
                                            Icon {
                                                anchors.centerIn: parent
                                                size: 14
                                                source: "resources/icons/check.svg"
                                                color: themeRef.success
                                            }
                                            
                                            ToolTip {
                                                visible: savedBadgeArea.containsMouse
                                                text: qsTr("Saved locally")
                                                delay: 500
                                            }
                                            
                                            MouseArea {
                                                id: savedBadgeArea
                                                anchors.fill: parent
                                                hoverEnabled: true
                                            }
                                        }
                                    }
                                }
                                
                                // Info bar
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 46
                                    color: "transparent"
                                    
                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: themeRef.spacingSm
                                        anchors.rightMargin: themeRef.spacingSm
                                        anchors.topMargin: themeRef.spacingXs
                                        anchors.bottomMargin: themeRef.spacingXs
                                        spacing: 2
                                        
                                        Text {
                                            Layout.fillWidth: true
                                            text: model.sourceApi || qsTr("Unknown")
                                            color: themeRef.textPrimary
                                            font.pixelSize: themeRef.fontSizeSm
                                            font.family: themeRef.fontSecondary
                                            font.weight: Font.Medium
                                            elide: Text.ElideRight
                                        }
                                        
                                        Text {
                                            Layout.fillWidth: true
                                            text: model.tag || qsTr("No tag")
                                            color: themeRef.textMuted
                                            font.pixelSize: themeRef.fontSizeXs
                                            font.family: themeRef.fontMono
                                            elide: Text.ElideRight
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
    
    // List model for valid history items
    ListModel {
        id: historyListModel
    }
    
    // Function to update history list model
    function updateHistoryModel() {
        historyListModel.clear()
        var ids = imageManager.getHistoryIds()
        for (var i = 0; i < ids.length; i++) {
            var info = imageManager.getImageInfo(ids[i])
            if (info && info.url) {
                historyListModel.append({
                    "imageId": ids[i],
                    "imageUrl": info.url,
                    "sourceApi": info.sourceApi || "",
                    "tag": info.tag || "",
                    "isCached": imageManager.isImageCached(ids[i]),
                    "isFavorite": imageManager.isFavorite(ids[i])
                })
            }
        }
    }
    
    // Connection to refresh when history changes
    Connections {
        target: imageManager
        function onHistoryChanged() {
            updateHistoryModel()
        }
    }
    
    Component.onCompleted: {
        updateHistoryModel()
    }
}

