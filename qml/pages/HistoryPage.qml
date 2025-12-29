import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Rectangle {
    id: root
    color: themeRef.transparent
    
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
                height: themeRef.badgeSizeSm
                radius: themeRef.badgeRadiusSm
                color: themeRef.secondary
                
                Text {
                    id: historyCountText
                    anchors.centerIn: parent
                    text: (historyManager ? historyManager.count : historyListModel.count) + " " + qsTr("images")
                    color: themeRef.textOnSecondary
                    font.pixelSize: themeRef.fontSizeSm
                    font.family: themeRef.fontMono
                    font.weight: Font.Medium
                }
            }
            
            // Clear history button
            Rectangle {
                visible: historyListModel.count > 0
                width: clearHistoryRow.width + themeRef.spacingMd * 2
                height: themeRef.inputHeightSm
                radius: themeRef.radiusMd
                color: clearHistoryArea.containsMouse ? themeRef.error : themeRef.surface
                border.width: clearHistoryArea.containsMouse ? themeRef.borderWidthNone : themeRef.borderWidthThin
                border.color: themeRef.border
                
                Behavior on color { ColorAnimation { duration: 100 } }
                
                MouseArea {
                    id: clearHistoryArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (userActionTracker) {
                            userActionTracker.recordUserAction("History cleared", {
                                "previousCount": historyManager.count,
                                "type": "HistoryClear"
                            })
                        }
                        historyManager.clearHistory()
                    }
                }
                
                Row {
                    id: clearHistoryRow
                    anchors.centerIn: parent
                    spacing: themeRef.spacingXs
                    
                    Icon {
                        size: themeRef.iconSm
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
                    width: themeRef.badgeSizeLg
                    height: themeRef.badgeSizeLg
                    radius: themeRef.badgeRadiusLg
                    color: themeRef.surfaceHover
                    
                    Icon {
                        anchors.centerIn: parent
                        size: themeRef.iconXxl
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
                        radius: themeRef.radiusXxs
                        color: themeRef.accent
                        opacity: themeRef.opacityDisabled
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
                            border.width: themeRef.borderWidthThin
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
                                    // Использовать imageId для поиска правильного индекса в imageModel
                                    var idx = imageModel.indexOf(model.imageId)
                                    
                                    // Если изображение не найдено в отфильтрованном списке, попробовать добавить его в историю
                                    // чтобы оно восстановилось из метаданных и попало в imageModel
                                    if (idx < 0) {
                                        // Изображение не в imageModel - восстановить из метаданных истории
                                        historyManager.addToHistory(model.imageId)
                                        // Подождать немного и попробовать найти снова
                                        Qt.callLater(function() {
                                            idx = imageModel.indexOf(model.imageId)
                                            if (idx >= 0) {
                                                // Логировать клик по изображению в истории
                                                if (userActionTracker) {
                                                    var img = imageModel.getImage(idx)
                                                    userActionTracker.recordUserAction("Image clicked in history", {
                                                        "imageId": model.imageId,
                                                        "imageIndex": idx,
                                                        "imageUrl": img ? img.url : "",
                                                        "sourceApi": img ? img.sourceApi : "",
                                                        "type": "ImageClick"
                                                    })
                                                }
                                                root.imageClicked(model.imageId, idx)
                                            } else {
                                                // Если все еще не найдено, открыть напрямую по imageId (индекс будет -1, но ViewerPage использует imageId)
                                                root.imageClicked(model.imageId, -1)
                                            }
                                        })
                                    } else {
                                        // Изображение найдено - открыть сразу
                                        // Логировать клик по изображению в истории
                                        if (userActionTracker) {
                                            var img = imageModel.getImage(idx)
                                            userActionTracker.recordUserAction("Image clicked in history", {
                                                "imageId": model.imageId,
                                                "imageIndex": idx,
                                                "imageUrl": img ? img.url : "",
                                                "sourceApi": img ? img.sourceApi : "",
                                                "type": "ImageClick"
                                            })
                                        }
                                        root.imageClicked(model.imageId, idx)
                                    }
                                }
                            }
                            
                            ColumnLayout {
                                anchors.fill: parent
                                spacing: themeRef.spacingNone
                                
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
                                        
                                        // Static Image
                                        Image {
                                            id: staticImage
                                            anchors.fill: parent
                                            anchors.bottomMargin: themeRef.radiusMd
                                            source: {
                                                if ((model.isGif === true) && settingsManager.autoplayGif) {
                                                    return ""
                                                }
                                                // Используем кэш если доступен, иначе оригинальный URL
                                                if ((model.isCached === true) && model.imageId && imageManager && imageManager.isImageCached(model.imageId)) {
                                                    return "image://cached/" + model.imageId
                                                }
                                                return model.imageUrl
                                            }
                                            fillMode: Image.PreserveAspectCrop
                                            asynchronous: true
                                            cache: true
                                            visible: !(model.isGif === true) || !settingsManager.autoplayGif
                                            
                                            smooth: true
                                            mipmap: true
                                            
                                            opacity: status === Image.Ready ? 1 : 0
                                            Behavior on opacity { NumberAnimation { duration: themeRef.animNormal } }
                                            
                                            // Если загрузка из кэша не удалась, переключиться на оригинальный URL
                                            onStatusChanged: {
                                                if (status === Image.Error && source.toString().startsWith("image://cached/")) {
                                                    // Если загрузка из кэша не удалась, используем оригинальный URL
                                                    source = model.imageUrl
                                                }
                                            }
                                            
                                            // Loading placeholder
                                            Rectangle {
                                                anchors.fill: parent
                                                color: themeRef.backgroundTertiary
                                                visible: parent.status === Image.Loading
                                                
                                                Icon {
                                                    anchors.centerIn: parent
                                                    size: themeRef.iconLg
                                                    source: "resources/icons/loader.svg"
                                                    color: themeRef.textMuted
                                                    
                                                    RotationAnimation on rotation {
                                                        running: parent && parent.visible
                                                        loops: Animation.Infinite
                                                        from: 0
                                                        to: 360
                                                        duration: 1000
                                                    }
                                                }
                                            }
                                        }
                                        
                                        // Animated GIF
                                        AnimatedImage {
                                            id: animatedImage
                                            anchors.fill: parent
                                            anchors.bottomMargin: themeRef.radiusMd
                                            source: {
                                                if (!(model.isGif === true) || !settingsManager.autoplayGif) {
                                                    return ""
                                                }
                                                // Сначала пробуем локальный путь из временного кэша
                                                var localPath = imageManager ? imageManager.getTemporaryLocalPath(model.imageId) : ""
                                                if (localPath && localPath.length > 0) {
                                                    // Преобразуем путь в file:// URL для QML
                                                    return "file:///" + localPath.replace(/\\/g, "/")
                                                }
                                                // Fallback на оригинальный URL
                                                return model.imageUrl
                                            }
                                            fillMode: Image.PreserveAspectCrop
                                            asynchronous: true
                                            cache: true
                                            playing: (model.isGif === true) && settingsManager.autoplayGif && historyDelegate.visible
                                            visible: (model.isGif === true) && settingsManager.autoplayGif
                                            
                                            smooth: true
                                            
                                            opacity: status === AnimatedImage.Ready ? 1 : 0
                                            Behavior on opacity { NumberAnimation { duration: themeRef.animNormal } }
                                            
                                            // Loading placeholder
                                            Rectangle {
                                                anchors.fill: parent
                                                color: themeRef.backgroundTertiary
                                                visible: parent.status === AnimatedImage.Loading
                                                
                                                Icon {
                                                    anchors.centerIn: parent
                                                    size: themeRef.iconLg
                                                    source: "resources/icons/loader.svg"
                                                    color: themeRef.textMuted
                                                    
                                                    RotationAnimation on rotation {
                                                        running: parent && parent.visible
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
                                            width: themeRef.iconLg
                                            height: themeRef.iconLg
                                            radius: themeRef.toggleRadius
                                            color: themeRef.overlayBlackStrong
                                            visible: model.isFavorite === true
                                            
                                            Icon {
                                                anchors.centerIn: parent
                                                size: themeRef.iconSm
                                                source: "resources/icons/heart.svg"
                                                color: themeRef.error
                                            }
                                        }
                                        
                                        // GIF badge (top-right corner, перед Favorite)
                                        Rectangle {
                                            id: gifBadge
                                            anchors.top: parent.top
                                            anchors.right: parent.right
                                            anchors.topMargin: themeRef.spacingXs
                                            anchors.rightMargin: themeRef.spacingXs
                                            width: themeRef.badgeWidthMd
                                            height: themeRef.badgeHeight
                                            radius: themeRef.radiusSm
                                            visible: model.isGif
                                            z: 4
                                            
                                            // Темный фон с градиентом для лучшей читаемости белого текста
                                            gradient: Gradient {
                                                orientation: Gradient.Horizontal
                                                GradientStop { position: 0.0; color: themeRef.badgeBackgroundDark }
                                                GradientStop { position: 1.0; color: themeRef.badgeBackgroundDarker }
                                            }
                                            
                                            Text {
                                                anchors.centerIn: parent
                                                text: "GIF"
                                                color: themeRef.white
                                                font.pixelSize: themeRef.fontSizeXxs
                                                font.bold: true
                                                font.family: themeRef.fontMono
                                            }
                                        }
                                        
                                        // Saved/Downloaded badge (top-left)
                                        Rectangle {
                                            anchors.top: parent.top
                                            anchors.left: parent.left
                                            anchors.margins: themeRef.spacingXs
                                            width: themeRef.iconLg
                                            height: themeRef.iconLg
                                            radius: themeRef.toggleRadius
                                            color: themeRef.overlayBlackStrong
                                            visible: model.isCached === true
                                            z: 5
                                            
                                            Icon {
                                                anchors.centerIn: parent
                                                size: themeRef.iconSm
                                                source: "resources/icons/check.svg"
                                                color: themeRef.success
                                            }
                                            
                                            ToolTip {
                                                visible: savedBadgeArea.containsMouse
                                                text: qsTr("Saved locally")
                                                delay: themeRef.tooltipDelay
                                            }
                                            
                                            MouseArea {
                                                id: savedBadgeArea
                                                anchors.fill: parent
                                                hoverEnabled: true
                                            }
                                        }
                                        
                                        // Favorite badge (top-right, после GIF)
                                        Rectangle {
                                            anchors.top: parent.top
                                            anchors.right: parent.right
                                            anchors.margins: themeRef.spacingXs
                                            width: themeRef.iconLg
                                            height: themeRef.iconLg
                                            radius: themeRef.toggleRadius
                                            color: themeRef.overlayBlackStrong
                                            visible: model.isFavorite === true
                                            z: 5
                                            
                                            Icon {
                                                anchors.centerIn: parent
                                                size: themeRef.iconSm
                                                source: "resources/icons/heart.svg"
                                                color: themeRef.error
                                            }
                                        }
                                    }
                                }
                                
                                // Info bar
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: themeRef.historyCardHeight
                                    color: themeRef.transparent
                                    
                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: themeRef.spacingSm
                                        anchors.rightMargin: themeRef.spacingSm
                                        anchors.topMargin: themeRef.spacingXs
                                        anchors.bottomMargin: themeRef.spacingXs
                                        spacing: themeRef.spacingXxs
                                        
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
    
    // Флаг для предотвращения рекурсивного обновления
    property bool _updatingModel: false
    
    // Function to update history list model
    function updateHistoryModel() {
        if (_updatingModel) {
            return  // Предотвратить рекурсию
        }
        _updatingModel = true
        
        historyListModel.clear()
        var ids = historyManager.getHistoryIds()
        
        for (var i = 0; i < ids.length; i++) {
            var imageId = ids[i]
            var info = imageManager.getImageInfo(imageId)
            
            // Если изображение найдено, добавить в модель
            if (info && info.url) {
                historyListModel.append({
                    "imageId": imageId,
                    "imageUrl": info.url,
                    "sourceApi": info.sourceApi || "",
                    "tag": info.tag || "",
                    "isGif": info.isGif || false,
                    "isCached": imageManager.isImageCached(imageId),
                    "isFavorite": favoriteManager.isFavorite(imageId)
                })
            }
            // Если изображение не найдено, просто пропустить его
            // Восстановление будет происходить только при явном клике пользователя
        }
        
        _updatingModel = false
    }
    
    // Connection to refresh when history changes
    Connections {
        target: historyManager
        function onHistoryChanged() {
            // Использовать Qt.callLater для предотвращения рекурсии
            Qt.callLater(function() {
                updateHistoryModel()
            })
        }
        
        function onCountChanged() {
            // Использовать Qt.callLater для предотвращения рекурсии
            Qt.callLater(function() {
                updateHistoryModel()
            })
        }
    }
    
    Connections {
        target: favoriteManager
        function onFavoriteToggled(imageId, isFavorite) {
            // Обновить только конкретный элемент в модели, если он есть
            for (var i = 0; i < historyListModel.count; i++) {
                if (historyListModel.get(i).imageId === imageId) {
                    historyListModel.setProperty(i, "isFavorite", isFavorite)
                    break
                }
            }
        }
    }
    
    Connections {
        target: imageManager
        function onImageCached(imageId) {
            // Обновить только конкретный элемент в модели, если он есть
            for (var i = 0; i < historyListModel.count; i++) {
                if (historyListModel.get(i).imageId === imageId) {
                    historyListModel.setProperty(i, "isCached", imageManager.isImageCached(imageId))
                    break
                }
            }
        }
        
        function onImageAdded(imageInfo) {
            // Когда изображение добавлено в ImageManager, проверить есть ли оно в истории
            // и обновить модель если нужно
            var ids = historyManager.getHistoryIds()
            if (ids.indexOf(imageInfo.id) !== -1) {
                // Изображение есть в истории - обновить модель
                Qt.callLater(function() {
                    updateHistoryModel()
                })
            }
        }
    }
    
    Component.onCompleted: {
        updateHistoryModel()
    }
    
    // Обновлять модель при показе страницы
    property bool wasVisible: false
    onVisibleChanged: {
        if (visible && !wasVisible) {
            wasVisible = true
            updateHistoryModel()
        } else if (!visible) {
            wasVisible = false
        }
    }
}

