import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtQuick.Effects
import "../components"

Item {
    id: root
    
    required property QtObject themeRef
    property string imageId: ""
    property int imageIndex: -1
    
    // Кэшированное значение imageInfo для оптимизации производительности
    property var _cachedImageInfo: null
    property int _imageInfoUpdateCounter: 0
    
    // Оптимизированное вычисляемое свойство imageInfo
    readonly property var imageInfo: {
        // Явные зависимости для правильного отслеживания изменений
        var _id = imageId
        var _idx = imageIndex
        var _count = imageModel.count
        var _counter = _imageInfoUpdateCounter
        
        // Использовать imageId для поиска правильного индекса, если индекс неверный
        if (_id.length > 0 && imageModel) {
            var actualIndex = _idx
            
            // Проверить правильность индекса - если изображение по индексу не совпадает с imageId, найти правильный индекс
            if (_idx >= 0 && _idx < imageModel.count) {
                var imgAtIdx = imageModel.getImage(_idx)
                if (!imgAtIdx || imgAtIdx.id !== _id) {
                    // Индекс неправильный - найти правильный индекс по imageId
                    actualIndex = imageModel.indexOf(_id)
                }
            } else {
                // Индекс невалидный - найти по imageId
                actualIndex = imageModel.indexOf(_id)
            }
            
            // Если нашли правильный индекс, получить изображение
            if (actualIndex >= 0 && actualIndex < imageModel.count) {
                var newInfo = imageModel.getImage(actualIndex)
                // Дополнительная проверка что это правильное изображение
                if (newInfo && newInfo.id === _id) {
                    if (newInfo !== _cachedImageInfo) {
                        _cachedImageInfo = newInfo
                    }
                    return _cachedImageInfo
                }
            }
            
            // Если не нашли в imageModel, попробовать получить через imageManager напрямую
            if (imageManager) {
                var infoFromManager = imageManager.getImageInfo(_id)
                if (infoFromManager && infoFromManager.url) {
                    if (infoFromManager !== _cachedImageInfo) {
                        _cachedImageInfo = infoFromManager
                    }
                    return _cachedImageInfo
                }
            }
        }
        _cachedImageInfo = null
        return null
    }
    
    // Кэшированные свойства для оптимизации производительности
    readonly property bool hasImageInfo: imageInfo !== null
    readonly property var imageTags: {
        if (!hasImageInfo) return []
        var info = imageInfo
        if (info.tags && info.tags.length > 0) {
            return info.tags
        } else if (info.tag) {
            return [info.tag]
        }
        return []
    }
    readonly property var imageTagsPreview: {
        if (imageTags.length === 0) return []
        return imageTags.slice(0, 4)
    }
    readonly property bool imageIsGif: hasImageInfo && imageInfo.isGif
    readonly property bool imageIsFavorite: hasImageInfo && imageInfo.isFavorite
    readonly property bool imageIsCached: hasImageInfo && imageInfo.isCached
    readonly property bool imageIsNsfw: hasImageInfo && imageInfo.isNsfw
    readonly property string imageSourceApi: hasImageInfo && imageInfo.sourceApi ? imageInfo.sourceApi : ""
    readonly property string imageUrl: hasImageInfo && imageInfo.url ? imageInfo.url : ""
    readonly property int imageTimestamp: hasImageInfo && imageInfo.timestamp ? imageInfo.timestamp : 0
    
    signal closeRequested()
    signal navigateImage(int newIndex)
    signal loadMoreRequested(bool nsfw)  // Сигнал для подгрузки новых изображений
    
    // Background with subtle gradient
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: themeRef.background }
            GradientStop { position: 1.0; color: themeRef.backgroundSecondary }
        }
    }
    
    // Keyboard navigation
    focus: true
    Keys.onLeftPressed: {
        if (userActionTracker) {
            userActionTracker.recordUserAction("Keyboard navigation: previous image", {
                "imageId": root.imageId,
                "imageIndex": root.imageIndex,
                "key": "Left",
                "type": "ImageNavigation"
            })
        }
        navigatePrev()
    }
    Keys.onRightPressed: {
        if (userActionTracker) {
            userActionTracker.recordUserAction("Keyboard navigation: next image", {
                "imageId": root.imageId,
                "imageIndex": root.imageIndex,
                "key": "Right",
                "type": "ImageNavigation"
            })
        }
        navigateNext()
    }
    Keys.onEscapePressed: {
        if (userActionTracker) {
            userActionTracker.recordUserAction("Keyboard navigation: close viewer", {
                "imageId": root.imageId,
                "imageIndex": root.imageIndex,
                "key": "Escape",
                "type": "ViewerClose"
            })
        }
        closeRequested()
    }
    Keys.onSpacePressed: {
        if (imageInfo && imageInfo.isGif) {
            var newValue = !animatedMainImage.playing
            if (userActionTracker) {
                userActionTracker.recordUserAction("Keyboard navigation: GIF play/pause", {
                    "imageId": root.imageId,
                    "imageIndex": root.imageIndex,
                    "key": "Space",
                    "playing": newValue,
                    "type": "ImageView"
                })
            }
            animatedMainImage.playing = newValue
        }
    }
    
    function navigatePrev() {
        // Найти текущий индекс по imageId для правильной навигации
        var currentIdx = imageIndex
        if (imageId && imageModel) {
            var foundIdx = imageModel.indexOf(imageId)
            if (foundIdx >= 0) {
                currentIdx = foundIdx
            }
        }
        
        var newIndex
        if (currentIdx > 0) {
            newIndex = currentIdx - 1
        } else {
            // Бесконечный скроллинг - переход к последнему изображению
            newIndex = imageModel.count - 1
        }
        navigateImage(newIndex)
    }
    
    function navigateNext() {
        // Найти текущий индекс по imageId для правильной навигации
        var currentIdx = imageIndex
        if (imageId && imageModel) {
            var foundIdx = imageModel.indexOf(imageId)
            if (foundIdx >= 0) {
                currentIdx = foundIdx
            }
        }
        
        var newIndex
        if (currentIdx < imageModel.count - 1) {
            newIndex = currentIdx + 1
            
            // Предзагрузка: если осталось 3 или меньше изображений до конца
            if (currentIdx + 1 >= imageModel.count - 3 && !apiManager.isLoading) {
                var nsfwEnabled = settingsManager.nsfwEnabled || false
                root.loadMoreRequested(nsfwEnabled)
            }
        } else {
            // Бесконечный скроллинг - подгрузка новых изображений
            // Используем настройки NSFW из settingsManager
            var nsfwEnabled = settingsManager.nsfwEnabled || false
            root.loadMoreRequested(nsfwEnabled)
            // После загрузки новых изображений автоматически перейдем к следующему
            // (это произойдет через Connections в Main.qml)
            return
        }
        navigateImage(newIndex)
    }
    
    // Slideshow timer
    Timer {
        id: slideshowTimer
        interval: settingsManager.slideshowInterval * 1000
        running: settingsManager.slideshowEnabled && root.imageIndex >= 0
        repeat: true
        onTriggered: root.navigateNext()
    }
    
    onImageIdChanged: {
        // Обновить imageInfo при смене imageId
        _imageInfoUpdateCounter++
        
        // Также обновить индекс если imageId изменился
        if (imageId && imageModel) {
            var foundIdx = imageModel.indexOf(imageId)
            if (foundIdx >= 0 && foundIdx !== imageIndex) {
                // Обновить индекс если он не совпадает
                Qt.callLater(function() {
                    if (root.imageId === imageId) {
                        root.imageIndex = foundIdx
                    }
                })
            }
        }
    }
    
    onImageIndexChanged: {
        if (slideshowTimer.running) {
            slideshowTimer.restart()
        }
        
        // Сброс масштаба изображения при смене
        if (mainImage) {
            mainImage.scale = 1.0
        }
        if (animatedMainImage) {
            animatedMainImage.scale = 1.0
        }
        
        // Сброс позиции прокрутки
        if (flickable) {
            flickable.contentX = 0
            flickable.contentY = 0
        }
        
        // Обновить imageInfo при смене индекса
        _imageInfoUpdateCounter++
        
        // Проверить что индекс соответствует imageId
        if (imageId && imageModel && imageIndex >= 0) {
            var img = imageModel.getImage(imageIndex)
            if (img && img.id !== imageId) {
                // Индекс не соответствует imageId - найти правильный индекс
                var correctIdx = imageModel.indexOf(imageId)
                if (correctIdx >= 0 && correctIdx !== imageIndex) {
                    Qt.callLater(function() {
                        if (root.imageId === imageId) {
                            root.imageIndex = correctIdx
                        }
                    })
                }
            }
        }
    }
    
    // Оптимизированные Connections для обновления imageInfo
    // Объединены в один блок для лучшей производительности
    Connections {
        target: imageModel
        function onDataChanged(topLeft, bottomRight, roles) {
            // Проверить, относится ли изменение к текущему изображению
            if (root.imageIndex >= topLeft.row && root.imageIndex <= bottomRight.row) {
                root._imageInfoUpdateCounter++
            }
        }
    }
    
    Connections {
        target: imageManager
        function onImageCached(imageId) {
            if (imageId === root.imageId) {
                root._imageInfoUpdateCounter++
            }
        }
    }
    
    Connections {
        target: favoriteManager
        function onFavoriteToggled(imageId, isFavorite) {
            if (imageId === root.imageId) {
                root._imageInfoUpdateCounter++
            }
        }
    }
    
    // File dialog for saving
    FolderDialog {
        id: saveDialog
        title: qsTr("Select folder to save image")
        onAccepted: {
            var folder = selectedFolder.toString().replace("file:///", "")
            var ext = root.imageIsGif ? ".gif" : ".png"
            var filename = root.imageId + ext
            var fullPath = folder + "/" + filename
            // Логировать сохранение изображения
            if (userActionTracker) {
                userActionTracker.recordUserAction("Image saved to file", {
                    "imageId": root.imageId,
                    "imageIndex": root.imageIndex,
                    "filePath": fullPath,
                    "imageUrl": root.imageInfo ? root.imageInfo.url : "",
                    "sourceApi": root.imageInfo ? root.imageInfo.sourceApi : "",
                    "type": "ImageSave"
                })
            }
            imageManager.saveImageToFile(root.imageId, fullPath)
        }
    }
    
    ColumnLayout {
        anchors.fill: parent
        spacing: themeRef.spacingNone
        
        // Modern header bar with glass effect
        Rectangle {
            id: headerBar
            Layout.fillWidth: true
            Layout.preferredHeight: themeRef.headerHeight
            color: themeRef.glass
            border.width: themeRef.borderWidthThin
            border.color: themeRef.glassBorder
            
            // Subtle gradient overlay
            Rectangle {
                anchors.fill: parent
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: themeRef.accentGlow }
                    GradientStop { position: 0.3; color: themeRef.transparent }
                    GradientStop { position: 1.0; color: themeRef.transparent }
                }
                opacity: themeRef.opacityLow
            }
            
            // Bottom accent line
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: themeRef.separatorWidth
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: themeRef.accent }
                    GradientStop { position: 0.5; color: themeRef.border }
                    GradientStop { position: 1.0; color: themeRef.transparent }
                }
            }
            
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: themeRef.pageMargin
                anchors.rightMargin: themeRef.pageMargin
                spacing: themeRef.spacingMd
                
                // Close button with hover animation
                Rectangle {
                    id: closeButton
                    Layout.preferredWidth: themeRef.buttonHeightMd
                    Layout.preferredHeight: themeRef.buttonHeightMd
                    radius: themeRef.radiusMd
                    color: closeHover.hovered ? themeRef.surfaceHover : themeRef.transparent
                    border.width: closeHover.hovered ? themeRef.borderWidthThin : themeRef.borderWidthNone
                    border.color: themeRef.accent
                    
                    HoverHandler { id: closeHover }
                    TapHandler { 
                        onTapped: {
                            // Логировать закрытие просмотрщика
                            if (userActionTracker) {
                                userActionTracker.recordUserAction("Viewer closed", {
                                    "imageId": root.imageId,
                                    "imageIndex": root.imageIndex,
                                    "imageUrl": root.imageUrl,
                                    "sourceApi": root.imageSourceApi,
                                    "type": "ViewerClose"
                                })
                            }
                            root.closeRequested()
                        }
                    }
                    
                    Icon {
                        anchors.centerIn: parent
                        size: themeRef.iconMd
                        source: "resources/icons/back.svg"
                        color: closeHover.hovered ? themeRef.accent : themeRef.textPrimary
                    }
                    
                    scale: closeHover.hovered ? themeRef.scaleHover : 1.0
                    Behavior on scale {
                        NumberAnimation { 
                            duration: themeRef.animFast
                            easing.type: themeRef.easingSmooth
                        }
                    }
                    Behavior on color {
                        ColorAnimation { duration: themeRef.animFast }
                    }
                }
                
                Rectangle { 
                    width: themeRef.separatorWidth
                    height: themeRef.buttonHeightSm
                    color: themeRef.border
                    opacity: themeRef.opacityMuted
                }
                
                // Image source and tags
                Column {
                    Layout.fillWidth: true
                    Layout.maximumWidth: parent.width
                    spacing: themeRef.spacingXs
                    
                    Text {
                        width: parent.width
                        text: root.imageSourceApi || qsTr("Unknown source")
                        color: themeRef.textPrimary
                        font.pixelSize: themeRef.fontSizeMd
                        font.bold: true
                        font.family: themeRef.fontSecondary
                        elide: Text.ElideRight
                    }
                    
                    Flow {
                        width: parent.width
                        spacing: themeRef.spacingXs
                        visible: root.imageTagsPreview.length > 0
                        
                        Repeater {
                            model: root.imageTagsPreview
                            
                            Rectangle {
                                height: themeRef.tagHeightSm
                                width: Math.min(
                                    Math.max(tagViewText.implicitWidth + themeRef.spacingSm, 40),
                                    parent ? parent.width * 0.3 : 100
                                )
                                radius: themeRef.radiusXs
                                color: themeRef.accentMuted
                                border.width: themeRef.borderWidthThin
                                border.color: Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.3)
                                clip: true
                                
                                Text {
                                    id: tagViewText
                                    anchors.centerIn: parent
                                    text: modelData
                                    color: themeRef.accent
                                    font.pixelSize: themeRef.fontSizeXxs
                                    font.family: themeRef.fontMono
                                    elide: Text.ElideRight
                                    width: parent.width - themeRef.spacingXs * 2
                                }
                            }
                        }
                    }
                }
                
                // Image counter badge
                Rectangle {
                    Layout.preferredWidth: counterRow.implicitWidth + themeRef.spacingMd
                    Layout.preferredHeight: themeRef.buttonHeightSm
                    radius: themeRef.radiusMd
                    color: themeRef.surface
                    border.width: themeRef.borderWidthThin
                    border.color: themeRef.border
                    
                    Row {
                        id: counterRow
                        anchors.centerIn: parent
                        spacing: themeRef.spacingXs
                        
                        Text {
                            text: (root.imageIndex + 1).toString()
                            color: themeRef.accent
                            font.pixelSize: themeRef.fontSizeMd
                            font.bold: true
                            font.family: themeRef.fontMono
                        }
                        
                        Text {
                            text: "/" + imageModel.count
                            color: themeRef.textMuted
                            font.pixelSize: themeRef.fontSizeMd
                            font.family: themeRef.fontMono
                        }
                    }
                }
                
                Rectangle { 
                    width: themeRef.separatorWidth
                    height: themeRef.buttonHeightSm
                    color: themeRef.border
                    opacity: themeRef.opacityMuted
                }
                
                // Action buttons row
                Row {
                    spacing: themeRef.spacingXs
                    
                    // Favorite button
                    Rectangle {
                        id: favoriteButton
                        width: themeRef.buttonHeightMd
                        height: themeRef.buttonHeightMd
                        radius: themeRef.radiusMd
                        color: favViewHover.hovered ? themeRef.rubyMuted : 
                               (root.imageIsFavorite ? themeRef.rubyMuted : themeRef.surface)
                        border.width: root.imageIsFavorite ? themeRef.borderWidthNormal : themeRef.borderWidthThin
                        border.color: root.imageIsFavorite ? themeRef.ruby : themeRef.border
                        
                        HoverHandler { id: favViewHover }
                        TapHandler { 
                            onTapped: {
                                var isFavorite = root.imageIsFavorite
                                favoriteManager.toggleFavorite(root.imageId)
                                // Логировать изменение избранного
                                if (userActionTracker) {
                                    userActionTracker.recordUserAction("Favorite toggled in viewer", {
                                        "imageId": root.imageId,
                                        "imageIndex": root.imageIndex,
                                        "wasFavorite": isFavorite,
                                        "isFavorite": !isFavorite,
                                        "imageUrl": root.imageInfo ? root.imageInfo.url : "",
                                        "sourceApi": root.imageInfo ? root.imageInfo.sourceApi : "",
                                        "type": "FavoriteToggle"
                                    })
                                }
                            }
                        }
                        
                        Icon {
                            anchors.centerIn: parent
                            size: themeRef.iconSm
                            source: "resources/icons/heart.svg"
                            color: root.imageIsFavorite ? themeRef.ruby : themeRef.textSecondary
                        }
                        
                        scale: favViewHover.hovered ? themeRef.scaleHover : 1.0
                        Behavior on scale {
                            NumberAnimation { 
                                duration: themeRef.animFast
                                easing.type: themeRef.easingSmooth
                            }
                        }
                        Behavior on color {
                            ColorAnimation { duration: themeRef.animFast }
                        }
                    }
                    
                    // Save button
                    Rectangle {
                        id: saveButton
                        width: themeRef.buttonHeightMd
                        height: themeRef.buttonHeightMd
                        radius: themeRef.radiusMd
                        color: downloadViewHover.hovered ? themeRef.accentMuted : themeRef.surface
                        border.width: themeRef.borderWidthThin
                        border.color: downloadViewHover.hovered ? themeRef.accent : themeRef.border
                        
                        HoverHandler { id: downloadViewHover }
                        TapHandler { 
                            onTapped: {
                                // Логировать попытку сохранения
                                if (userActionTracker) {
                                    userActionTracker.recordUserAction("Save image dialog opened", {
                                        "imageId": root.imageId,
                                        "imageIndex": root.imageIndex,
                                        "imageUrl": root.imageInfo ? root.imageInfo.url : "",
                                        "sourceApi": root.imageInfo ? root.imageInfo.sourceApi : "",
                                        "type": "ImageSave"
                                    })
                                }
                                saveDialog.open()
                            }
                        }
                        
                        Icon {
                            anchors.centerIn: parent
                            size: themeRef.iconSm
                            source: "resources/icons/save.svg"
                            color: downloadViewHover.hovered ? themeRef.accent : themeRef.textSecondary
                        }
                        
                        ToolTip {
                            visible: downloadViewHover.hovered
                            text: qsTr("Save image")
                            delay: themeRef.tooltipDelay
                        }
                        
                        scale: downloadViewHover.hovered ? themeRef.scaleHover : 1.0
                        Behavior on scale {
                            NumberAnimation { 
                                duration: themeRef.animFast
                                easing.type: themeRef.easingSmooth
                            }
                        }
                    }
                    
                    // Open in browser button
                    Rectangle {
                        id: openButton
                        width: themeRef.buttonHeightMd
                        height: themeRef.buttonHeightMd
                        radius: themeRef.radiusMd
                        color: openHover.hovered ? themeRef.surfaceHover : themeRef.surface
                        border.width: themeRef.borderWidthThin
                        border.color: themeRef.border
                        
                        HoverHandler { id: openHover }
                        TapHandler { 
                            onTapped: {
                                if (root.imageUrl) {
                                    // Логировать открытие в браузере
                                    if (userActionTracker) {
                                        userActionTracker.recordUserAction("Image opened in browser", {
                                            "imageId": root.imageId,
                                            "imageIndex": root.imageIndex,
                                            "imageUrl": root.imageInfo.url,
                                            "sourceApi": root.imageInfo.sourceApi,
                                            "type": "ImageOpenExternal"
                                        })
                                    }
                                    Qt.openUrlExternally(root.imageInfo.url)
                                }
                            }
                        }
                        
                        Icon {
                            anchors.centerIn: parent
                            size: themeRef.iconSm
                            source: "resources/icons/external-link.svg"
                            color: themeRef.textSecondary
                        }
                        
                        ToolTip {
                            visible: openHover.hovered
                            text: qsTr("Open in browser")
                            delay: themeRef.tooltipDelay
                        }
                        
                        scale: openHover.hovered ? themeRef.scaleHover : 1.0
                        Behavior on scale {
                            NumberAnimation { 
                                duration: themeRef.animFast
                                easing.type: themeRef.easingSmooth
                            }
                        }
                    }
                    
                    // Slideshow button
                    Rectangle {
                        id: slideshowButton
                        width: themeRef.buttonHeightMd
                        height: themeRef.buttonHeightMd
                        radius: themeRef.radiusMd
                        color: settingsManager.slideshowEnabled ? themeRef.accent : 
                               (slideshowHover.hovered ? themeRef.surfaceHover : themeRef.surface)
                        border.width: settingsManager.slideshowEnabled ? themeRef.borderWidthNone : themeRef.borderWidthThin
                        border.color: themeRef.border
                        
                        HoverHandler { id: slideshowHover }
                        TapHandler { 
                            onTapped: {
                                var newValue = !settingsManager.slideshowEnabled
                                if (userActionTracker) {
                                    userActionTracker.recordUserAction("Slideshow toggled in viewer", {
                                        "enabled": newValue,
                                        "type": "SettingsChange"
                                    })
                                }
                                settingsManager.slideshowEnabled = newValue
                            }
                        }
                        
                        Icon {
                            anchors.centerIn: parent
                            size: themeRef.iconSm
                            source: settingsManager.slideshowEnabled ? "resources/icons/pause.svg" : "resources/icons/slideshow.svg"
                            color: settingsManager.slideshowEnabled ? themeRef.textOnAccent : themeRef.textSecondary
                        }
                        
                        scale: slideshowHover.hovered ? themeRef.scaleHover : 1.0
                        Behavior on scale {
                            NumberAnimation { 
                                duration: themeRef.animFast
                                easing.type: themeRef.easingSmooth
                            }
                        }
                        Behavior on color {
                            ColorAnimation { duration: themeRef.animFast }
                        }
                    }
                }
            }
        }
        
        // Main content area
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: themeRef.spacingNone
            
            // Image viewer area
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                
                // Navigation areas with smooth animations
                Rectangle {
                    id: prevNavArea
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: themeRef.badgeSizeLg
                    color: prevHover.hovered ? themeRef.overlayBlackMedium : themeRef.transparent
                    visible: imageModel.count > 1  // Всегда показываем, если есть больше одного изображения
                    z: themeRef.zFixed
                    
                    Behavior on color {
                        ColorAnimation { 
                            duration: themeRef.animNormal
                            easing.type: themeRef.easingSmooth
                        }
                    }
                    
                    HoverHandler { id: prevHover }
                    TapHandler { onTapped: root.navigatePrev() }
                    
                    Rectangle {
                        anchors.centerIn: parent
                        width: themeRef.buttonHeightLg
                        height: themeRef.buttonHeightLg
                        radius: themeRef.buttonHeightLg / 2
                        color: prevHover.hovered ? themeRef.surface : themeRef.transparent
                        border.width: prevHover.hovered ? themeRef.borderWidthThin : themeRef.borderWidthNone
                        border.color: themeRef.border
                        
                        Icon {
                            anchors.centerIn: parent
                            size: themeRef.iconLg
                            source: prevHover.hovered ? "resources/icons/skip-back.svg" : "resources/icons/chevron-left.svg"
                            color: themeRef.textPrimary
                        }
                        
                        opacity: prevHover.hovered ? themeRef.opacityFull : themeRef.opacityMuted
                        Behavior on opacity {
                            NumberAnimation { 
                                duration: themeRef.animFast
                                easing.type: themeRef.easingSmooth
                            }
                        }
                        Behavior on color {
                            ColorAnimation { duration: themeRef.animFast }
                        }
                    }
                }
                
                Rectangle {
                    id: nextNavArea
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: themeRef.badgeSizeLg
                    color: nextHover.hovered ? themeRef.overlayBlackMedium : themeRef.transparent
                    visible: imageModel.count > 1  // Всегда показываем, если есть больше одного изображения
                    z: themeRef.zFixed
                    
                    Behavior on color {
                        ColorAnimation { 
                            duration: themeRef.animNormal
                            easing.type: themeRef.easingSmooth
                        }
                    }
                    
                    HoverHandler { id: nextHover }
                    TapHandler { onTapped: root.navigateNext() }
                    
                    Rectangle {
                        anchors.centerIn: parent
                        width: themeRef.buttonHeightLg
                        height: themeRef.buttonHeightLg
                        radius: themeRef.buttonHeightLg / 2
                        color: nextHover.hovered ? themeRef.surface : themeRef.transparent
                        border.width: nextHover.hovered ? themeRef.borderWidthThin : themeRef.borderWidthNone
                        border.color: themeRef.border
                        
                        Icon {
                            anchors.centerIn: parent
                            size: themeRef.iconLg
                            source: nextHover.hovered ? "resources/icons/skip-forward.svg" : "resources/icons/chevron-right.svg"
                            color: themeRef.textPrimary
                        }
                        
                        opacity: nextHover.hovered ? themeRef.opacityFull : themeRef.opacityMuted
                        Behavior on opacity {
                            NumberAnimation { 
                                duration: themeRef.animFast
                                easing.type: themeRef.easingSmooth
                            }
                        }
                        Behavior on color {
                            ColorAnimation { duration: themeRef.animFast }
                        }
                    }
                }
            
                // Main image container with smooth transitions
                Flickable {
                    id: flickable
                    anchors.fill: parent
                    anchors.margins: themeRef.spacingLg
                    contentWidth: Math.max(imageContainer.width, width)
                    contentHeight: Math.max(imageContainer.height, height)
                    clip: true
                    
                    Item {
                        id: imageContainer
                        width: Math.max(currentImage.paintedWidth * currentImage.scale, flickable.width)
                        height: Math.max(currentImage.paintedHeight * currentImage.scale, flickable.height)
                        
                        property bool isGif: root.imageIsGif
                        property Item currentImage: isGif ? animatedMainImage : mainImage
                        
                        // Static Image
                        Image {
                            id: mainImage
                            anchors.centerIn: parent
                            source: {
                                if (imageContainer.isGif) return ""
                                if (!root.imageInfo || !root.imageInfo.url) return ""
                                if (root.imageInfo.isCached && root.imageId) {
                                    return "image://cached/" + root.imageId
                                }
                                return root.imageInfo.url
                            }
                            fillMode: Image.PreserveAspectFit
                            width: flickable.width
                            height: flickable.height
                            asynchronous: true
                            visible: !imageContainer.isGif
                            
                            property real minScale: 1.0
                            property real maxScale: 4.0
                            
                            Behavior on scale {
                                NumberAnimation { 
                                    duration: themeRef.animNormal
                                    easing.type: themeRef.easingSmooth
                                }
                            }
                            
                            TapHandler {
                                onDoubleTapped: mainImage.scale = mainImage.scale > 1 ? 1 : 2
                            }
                            
                            PinchHandler {
                                target: mainImage
                                minimumScale: mainImage.minScale
                                maximumScale: mainImage.maxScale
                            }
                            
                            WheelHandler {
                                onWheel: function(event) {
                                    var delta = event.angleDelta.y / 120
                                    var newScale = mainImage.scale + delta * 0.2
                                    mainImage.scale = Math.max(mainImage.minScale, Math.min(mainImage.maxScale, newScale))
                                }
                            }
                            
                            onStatusChanged: {
                                if (status === Image.Error && source.toString().startsWith("image://cached/")) {
                                    source = root.imageUrl
                                }
                            }
                        }
                        
                        // Animated GIF
                        AnimatedImage {
                            id: animatedMainImage
                            anchors.centerIn: parent
                            source: {
                                if (!imageContainer.isGif) return ""
                                if (!root.imageInfo || !root.imageInfo.url) return ""
                                var localPath = imageManager ? imageManager.getTemporaryLocalPath(root.imageId) : ""
                                if (localPath && localPath.length > 0) {
                                    var cleanPath = localPath.replace(/\\/g, "/")
                                    if (cleanPath.startsWith("/")) {
                                        return "file://" + cleanPath
                                    }
                                    return "file:///" + cleanPath
                                }
                                return root.imageInfo.url
                            }
                            fillMode: Image.PreserveAspectFit
                            width: flickable.width
                            height: flickable.height
                            asynchronous: true
                            visible: imageContainer.isGif
                            playing: imageContainer.isGif && settingsManager.autoplayGif
                            
                            property real minScale: 1.0
                            property real maxScale: 4.0
                            
                            Behavior on scale {
                                NumberAnimation { 
                                    duration: themeRef.animNormal
                                    easing.type: themeRef.easingSmooth
                                }
                            }
                            
                            TapHandler {
                                onDoubleTapped: animatedMainImage.scale = animatedMainImage.scale > 1 ? 1 : 2
                                onTapped: {
                                    var newValue = !animatedMainImage.playing
                                    if (userActionTracker) {
                                        userActionTracker.recordUserAction("GIF play/pause toggled", {
                                            "imageId": root.imageId,
                                            "playing": newValue,
                                            "type": "ImageView"
                                        })
                                    }
                                    animatedMainImage.playing = newValue
                                }
                            }
                            
                            PinchHandler {
                                target: animatedMainImage
                                minimumScale: animatedMainImage.minScale
                                maximumScale: animatedMainImage.maxScale
                            }
                            
                            WheelHandler {
                                onWheel: function(event) {
                                    var delta = event.angleDelta.y / 120
                                    var newScale = animatedMainImage.scale + delta * 0.2
                                    animatedMainImage.scale = Math.max(animatedMainImage.minScale, Math.min(animatedMainImage.maxScale, newScale))
                                }
                            }
                            
                            Connections {
                                target: imageManager
                                function onImageCached(imageId) {
                                    if (imageId === root.imageId && imageContainer.isGif) {
                                        var localPath = imageManager ? imageManager.getTemporaryLocalPath(root.imageId) : ""
                                        if (localPath && localPath.length > 0) {
                                            var cleanPath = localPath.replace(/\\/g, "/")
                                            if (cleanPath.startsWith("/")) {
                                                animatedMainImage.source = "file://" + cleanPath
                                            } else {
                                                animatedMainImage.source = "file:///" + cleanPath
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                
                // Status indicators at bottom with glass effect
                Row {
                    anchors.bottom: parent.bottom
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottomMargin: themeRef.spacingXl
                    spacing: themeRef.spacingMd
                    z: themeRef.zSticky
                    
                    // GIF Play/Pause indicator
                    Rectangle {
                        width: playPauseRow.width + themeRef.spacingLg
                        height: themeRef.inputHeightSm
                        radius: themeRef.radiusMd
                        color: themeRef.glass
                        border.width: themeRef.borderWidthThin
                        border.color: themeRef.glassBorder
                        visible: imageContainer.isGif
                        opacity: animatedMainImage.playing ? themeRef.opacityFull : themeRef.opacityMuted
                        
                        Behavior on opacity {
                            NumberAnimation { 
                                duration: themeRef.animNormal
                                easing.type: themeRef.easingSmooth
                            }
                        }
                        
                        Row {
                            id: playPauseRow
                            anchors.centerIn: parent
                            spacing: themeRef.spacingSm
                            
                            Rectangle {
                                width: themeRef.dotSize
                                height: themeRef.dotSize
                                radius: themeRef.dotRadius
                                color: animatedMainImage.playing ? themeRef.success : themeRef.warning
                                anchors.verticalCenter: parent.verticalCenter
                                
                                Behavior on color {
                                    ColorAnimation { duration: themeRef.animFast }
                                }
                            }
                            
                            Text {
                                text: animatedMainImage.playing ? qsTr("Playing") : qsTr("Paused")
                                color: themeRef.textPrimary
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontMono
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                    }
                    
                    // Slideshow indicator
                    Rectangle {
                        width: slideshowRow.width + themeRef.spacingLg
                        height: themeRef.inputHeightSm
                        radius: themeRef.radiusMd
                        color: themeRef.accentMuted
                        border.width: themeRef.borderWidthThin
                        border.color: Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.3)
                        visible: settingsManager.slideshowEnabled
                        opacity: settingsManager.slideshowEnabled ? themeRef.opacityFull : themeRef.opacityDisabled
                        
                        Behavior on opacity {
                            NumberAnimation { 
                                duration: themeRef.animNormal
                                easing.type: themeRef.easingSmooth
                            }
                        }
                        
                        Row {
                            id: slideshowRow
                            anchors.centerIn: parent
                            spacing: themeRef.spacingSm
                            
                            Icon {
                                size: themeRef.iconSm
                                source: "resources/icons/play.svg"
                                color: themeRef.accent
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            
                            Text {
                                text: qsTr("Slideshow") + ": " + settingsManager.slideshowInterval + "s"
                                color: themeRef.accent
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontMono
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                    }
                }
                
                // Loading indicator
                LoadingIndicator {
                    anchors.centerIn: parent
                    size: themeRef.iconXxl
                    running: imageContainer.isGif ? 
                             animatedMainImage.status === AnimatedImage.Loading : 
                             mainImage.status === Image.Loading
                    visible: running
                    themeRef: root.themeRef
                }
                
                // Error state
                Column {
                    anchors.centerIn: parent
                    spacing: themeRef.spacingMd
                    visible: imageContainer.isGif ? 
                             animatedMainImage.status === AnimatedImage.Error : 
                             mainImage.status === Image.Error
                    opacity: visible ? themeRef.opacityFull : themeRef.opacityDisabled
                    
                    Behavior on opacity {
                        NumberAnimation { 
                            duration: themeRef.animNormal
                            easing.type: themeRef.easingSmooth
                        }
                    }
                    
                    Icon {
                        size: themeRef.iconXxl
                        source: "resources/icons/warning.svg"
                        color: themeRef.error
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                    
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: qsTr("Failed to load image")
                        color: themeRef.textSecondary
                        font.pixelSize: themeRef.fontSizeLg
                        font.family: themeRef.fontSecondary
                    }
                }
            }
            
            // Info panel separator with gradient
            Rectangle {
                Layout.preferredWidth: themeRef.separatorWidth
                Layout.fillHeight: true
                gradient: Gradient {
                    GradientStop { position: 0.0; color: themeRef.accent }
                    GradientStop { position: 0.1; color: themeRef.border }
                    GradientStop { position: 0.9; color: themeRef.border }
                    GradientStop { position: 1.0; color: themeRef.transparent }
                }
                opacity: themeRef.opacityMuted
            }
            
            // Modern info panel with glass effect
            Rectangle {
                Layout.preferredWidth: themeRef.viewerInfoPanelWidth
                Layout.maximumWidth: parent.width * 0.4
                Layout.minimumWidth: 200
                Layout.fillHeight: true
                color: themeRef.glass
                border.width: themeRef.borderWidthThin
                border.color: themeRef.glassBorder
                clip: true
                
                ScrollView {
                    anchors.fill: parent
                    anchors.margins: themeRef.spacingLg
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
                            opacity: parent.active ? themeRef.opacityFull : themeRef.opacityMuted
                            
                            Behavior on opacity {
                                NumberAnimation { duration: themeRef.animFast }
                            }
                        }
                    }
                    
                    ColumnLayout {
                        width: parent.width
                        spacing: themeRef.spacingXl
                        
                        // Title section
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingSm
                            
                            Icon {
                                Layout.alignment: Qt.AlignVCenter
                                size: themeRef.iconMd
                                source: "resources/icons/info.svg"
                                color: themeRef.accent
                            }
                            
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("Image Information")
                                color: themeRef.textPrimary
                                font.pixelSize: themeRef.fontSizeLg
                                font.bold: true
                                font.family: themeRef.fontDisplay
                                elide: Text.ElideRight
                                wrapMode: Text.Wrap
                                maximumLineCount: 2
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
                        
                        // Basic info section with cards
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingMd
                            
                            Text {
                                text: qsTr("Basic Information")
                                color: themeRef.textMuted
                                font.pixelSize: themeRef.fontSizeSm
                                font.bold: true
                                font.family: themeRef.fontSecondary
                            }
                            
                            InfoCard {
                                Layout.fillWidth: true
                                themeRef: root.themeRef
                                label: qsTr("Format")
                                value: {
                                    if (!root.imageInfo) return qsTr("Unknown")
                                    if (root.imageInfo.isGif) return "GIF"
                                    if (root.imageInfo.url) {
                                        var ext = root.imageInfo.url.split('.').pop().split('?')[0].toUpperCase()
                                        return ext || qsTr("Unknown")
                                    }
                                    return qsTr("Unknown")
                                }
                                valueColor: root.imageIsGif ? themeRef.tertiary : themeRef.textPrimary
                            }
                            
                            InfoCard {
                                Layout.fillWidth: true
                                themeRef: root.themeRef
                                label: qsTr("Source")
                                value: root.imageSourceApi || qsTr("Unknown")
                            }
                            
                            InfoCard {
                                Layout.fillWidth: true
                                themeRef: root.themeRef
                                label: qsTr("Image ID")
                                value: root.imageId || qsTr("Unknown")
                                valueColor: themeRef.textMuted
                            }
                        }
                        
                        // Status section with animated badges
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingMd
                            
                            Text {
                                text: qsTr("Status")
                                color: themeRef.textMuted
                                font.pixelSize: themeRef.fontSizeSm
                                font.bold: true
                                font.family: themeRef.fontSecondary
                            }
                            
                            Flow {
                                Layout.fillWidth: true
                                spacing: themeRef.spacingSm
                                
                                // Cached status badge
                                StatusBadge {
                                    text: root.imageIsCached ? qsTr("Cached") : qsTr("Not cached")
                                    color: root.imageIsCached ? themeRef.success : themeRef.warning
                                    backgroundColor: root.imageIsCached ? themeRef.successMuted : themeRef.warningMuted
                                    themeRef: root.themeRef
                                }
                                
                                // Favorite badge
                                StatusBadge {
                                    visible: root.imageIsFavorite
                                    text: qsTr("Favorite")
                                    color: themeRef.ruby
                                    backgroundColor: themeRef.rubyMuted
                                    icon: "resources/icons/heart.svg"
                                    themeRef: root.themeRef
                                }
                                
                                // NSFW badge
                                StatusBadge {
                                    visible: root.imageIsNsfw
                                    text: "18+"
                                    color: themeRef.error
                                    backgroundColor: themeRef.errorMuted
                                    themeRef: root.themeRef
                                }
                                
                                // GIF badge
                                StatusBadge {
                                    visible: root.imageIsGif
                                    text: "GIF"
                                    color: themeRef.tertiary
                                    backgroundColor: themeRef.tertiaryMuted
                                    themeRef: root.themeRef
                                }
                            }
                        }
                        
                        // Tags section
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingXs
                            visible: root.imageTags.length > 0
                            
                            Text {
                                text: qsTr("Tags")
                                color: themeRef.textMuted
                                font.pixelSize: themeRef.fontSizeSm
                                font.bold: true
                                font.family: themeRef.fontSecondary
                            }
                            
                            Flow {
                                Layout.fillWidth: true
                                spacing: themeRef.spacingSm
                                
                                Repeater {
                                    model: root.imageTags
                                    
                                    Rectangle {
                                        height: themeRef.buttonHeightXxs
                                        radius: themeRef.radiusSm
                                        color: themeRef.surface
                                        border.width: themeRef.borderWidthThin
                                        border.color: themeRef.border
                                        
                                        Text {
                                            id: tagItemText
                                            anchors.left: parent.left
                                            anchors.leftMargin: themeRef.spacingSm
                                            anchors.right: parent.right
                                            anchors.rightMargin: themeRef.spacingSm
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: modelData
                                            color: themeRef.textPrimary
                                            font.pixelSize: themeRef.fontSizeXs
                                            font.family: themeRef.fontMono
                                            elide: Text.ElideRight
                                            width: parent.width - themeRef.spacingSm * 2
                                        }
                                        
                                        width: Math.min(
                                            Math.max(tagItemText.implicitWidth + themeRef.spacingMd, 60),
                                            parent ? parent.width - themeRef.spacingSm : 200
                                        )
                                    }
                                }
                            }
                        }
                        
                        // Timestamp section
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingXs
                            visible: root.imageTimestamp > 0
                            
                            Text {
                                text: qsTr("Loaded")
                                color: themeRef.textMuted
                                font.pixelSize: themeRef.fontSizeSm
                                font.family: themeRef.fontMono
                            }
                            
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: themeRef.spacingSm
                                
                                Icon {
                                    Layout.alignment: Qt.AlignVCenter
                                    size: themeRef.iconSm
                                    source: "resources/icons/calendar.svg"
                                    color: themeRef.textMuted
                                }
                                
                                Text {
                                    Layout.fillWidth: true
                                    text: {
                                        if (root.imageTimestamp <= 0) return ""
                                        var date = new Date(root.imageTimestamp * 1000)
                                        return Qt.formatDateTime(date, "dd.MM.yyyy HH:mm")
                                    }
                                    color: themeRef.textSecondary
                                    font.pixelSize: themeRef.fontSizeSm
                                    font.family: themeRef.fontMono
                                    elide: Text.ElideRight
                                }
                            }
                        }
                        
                        // URL section with copy button
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: themeRef.spacingXs
                            visible: root.imageUrl.length > 0
                            
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: themeRef.spacingSm
                                
                                Text {
                                    text: qsTr("URL")
                                    color: themeRef.textMuted
                                    font.pixelSize: themeRef.fontSizeSm
                                    font.family: themeRef.fontMono
                                }
                                
                                Item { Layout.fillWidth: true }
                                
                                // Copy URL button
                                Rectangle {
                                    Layout.preferredWidth: themeRef.buttonIconSizeXs
                                    Layout.preferredHeight: themeRef.buttonIconSizeXs
                                    radius: themeRef.radiusSm
                                    color: copyUrlHover.hovered ? themeRef.surfaceHover : themeRef.transparent
                                    border.width: copyUrlHover.hovered ? themeRef.borderWidthThin : themeRef.borderWidthNone
                                    border.color: themeRef.border
                                    
                                    HoverHandler { id: copyUrlHover }
                                    TapHandler {
                                        onTapped: {
                                            urlText.selectAll()
                                            urlText.copy()
                                            urlText.deselect()
                                        }
                                    }
                                    
                                    Icon {
                                        anchors.centerIn: parent
                                        size: themeRef.iconSm
                                        source: "resources/icons/copy.svg"
                                        color: copyUrlHover.hovered ? themeRef.accent : themeRef.textMuted
                                    }
                                    
                                    ToolTip {
                                        visible: copyUrlHover.hovered
                                        text: qsTr("Copy URL")
                                        delay: themeRef.tooltipDelay
                                    }
                                    
                                    scale: copyUrlHover.hovered ? themeRef.scaleHover : 1.0
                                    Behavior on scale {
                                        NumberAnimation { 
                                            duration: themeRef.animFast
                                            easing.type: themeRef.easingSmooth
                                        }
                                    }
                                }
                            }
                            
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: Math.max(60, urlText.implicitHeight + themeRef.spacingMd)
                                Layout.maximumWidth: parent.width
                                radius: themeRef.radiusSm
                                color: themeRef.surface
                                border.width: themeRef.borderWidthThin
                                border.color: themeRef.border
                                clip: true
                                
                                TextEdit {
                                    id: urlText
                                    anchors.fill: parent
                                    anchors.margins: themeRef.spacingSm
                                    text: root.imageUrl
                                    color: themeRef.textMuted
                                    font.pixelSize: themeRef.fontSizeXs
                                    font.family: themeRef.fontMono
                                    wrapMode: TextEdit.Wrap
                                    readOnly: true
                                    selectByMouse: true
                                    width: parent.width - themeRef.spacingSm * 2
                                }
                            }
                        }
                        
                        Item { Layout.fillHeight: true }
                    }
                }
            }
        }
    }
    
    // Info card component with glass effect
    component InfoCard: Rectangle {
        id: infoCard
        Layout.preferredHeight: infoCardContent.implicitHeight + themeRef.spacingMd * 2
        radius: themeRef.radiusMd
        color: themeRef.surface
        border.width: themeRef.borderWidthThin
        border.color: themeRef.border
        
        required property QtObject themeRef
        property string label: ""
        property string value: ""
        property color valueColor: themeRef.textPrimary
        
        ColumnLayout {
            id: infoCardContent
            anchors.fill: parent
            anchors.margins: themeRef.spacingMd
            spacing: themeRef.spacingXs
            width: parent.width - themeRef.spacingMd * 2
            
            Text {
                Layout.fillWidth: true
                text: infoCard.label
                color: themeRef.textMuted
                font.pixelSize: themeRef.fontSizeSm
                font.family: themeRef.fontMono
                elide: Text.ElideRight
            }
            
            Text {
                Layout.fillWidth: true
                text: infoCard.value
                color: infoCard.valueColor
                font.pixelSize: themeRef.fontSizeMd
                font.family: themeRef.fontSecondary
                elide: Text.ElideRight
                wrapMode: Text.WordWrap
            }
        }
    }
    
    // Status badge component with animations
    component StatusBadge: Rectangle {
        id: statusBadge
        height: themeRef.buttonHeightXxs
        radius: themeRef.radiusSm
        color: statusBadge.backgroundColor
        border.width: themeRef.borderWidthThin
        border.color: Qt.rgba(statusBadge.color.r, statusBadge.color.g, statusBadge.color.b, 0.3)
        
        required property QtObject themeRef
        required property string text
        required property color color
        required property color backgroundColor
        property string icon: ""
        
        Row {
            id: badgeRow
            anchors.left: parent.left
            anchors.leftMargin: themeRef.spacingSm
            anchors.right: parent.right
            anchors.rightMargin: themeRef.spacingSm
            anchors.verticalCenter: parent.verticalCenter
            spacing: themeRef.spacingXs
            visible: statusBadge.text.length > 0
            
            Icon {
                visible: statusBadge.icon.length > 0
                size: themeRef.iconXs
                source: statusBadge.icon
                color: statusBadge.color
                anchors.verticalCenter: parent.verticalCenter
            }
            
            Text {
                id: badgeText
                text: statusBadge.text
                color: statusBadge.color
                font.pixelSize: themeRef.fontSizeXs
                font.bold: statusBadge.icon.length === 0
                font.family: themeRef.fontMono
                elide: Text.ElideRight
                width: Math.min(implicitWidth, parent.parent ? parent.parent.width - themeRef.spacingMd : implicitWidth)
            }
        }
        
        width: Math.min(
            Math.max(badgeRow.implicitWidth + themeRef.spacingMd, badgeText.implicitWidth + (statusBadge.icon.length > 0 ? themeRef.spacingXs + 10 : 0) + themeRef.spacingMd),
            parent ? parent.width : 200
        )
    }
}
