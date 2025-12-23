import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import "../styles"

/**
 * Компонент уведомления (Toast) для отображения ошибок и сообщений
 */
Rectangle {
    id: root
    
    required property QtObject themeRef
    required property string notificationId
    required property int notificationType  // 0=Error, 1=Warning, 2=Info, 3=Success
    required property string title
    required property string message
    required property int duration
    
    property bool isDismissed: false
    
    width: Math.min(400, parent.width - themeRef.spacingLg * 2)
    height: contentColumn.implicitHeight + themeRef.spacingMd * 2
    radius: themeRef.radiusLg
    color: {
        switch (notificationType) {
            case 0: return themeRef.errorMuted  // Error
            case 1: return themeRef.warningMuted  // Warning
            case 2: return themeRef.infoMuted  // Info
            case 3: return themeRef.successMuted  // Success
            default: return themeRef.backgroundCard
        }
    }
    border.width: themeRef.borderWidthThin
    border.color: {
        switch (notificationType) {
            case 0: return themeRef.error
            case 1: return themeRef.warning
            case 2: return themeRef.info
            case 3: return themeRef.success
            default: return themeRef.border
        }
    }
    
    opacity: isDismissed ? 0 : 1
    scale: isDismissed ? 0.9 : 1.0
    
    Behavior on opacity {
        NumberAnimation {
            duration: themeRef.animNormal
            easing.type: Easing.OutCubic
        }
    }
    Behavior on scale {
        NumberAnimation {
            duration: themeRef.animNormal
            easing.type: Easing.OutBack
        }
    }
    
    // Тень
    layer.enabled: true
    layer.effect: MultiEffect {
        shadowEnabled: true
        shadowColor: themeRef.shadowColor
        shadowBlur: themeRef.shadowBlurMedium
        shadowOpacity: themeRef.shadowOpacityMedium
        shadowVerticalOffset: themeRef.shadowOffsetY
        shadowHorizontalOffset: themeRef.shadowOffsetX
    }
    
    // Иконка типа уведомления
    Rectangle {
        id: iconContainer
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: themeRef.spacingSm
        width: height
        radius: themeRef.radiusMd
        
        color: {
            switch (notificationType) {
                case 0: return themeRef.error
                case 1: return themeRef.warning
                case 2: return themeRef.info
                case 3: return themeRef.success
                default: return themeRef.accent
            }
        }
        
        Text {
            anchors.centerIn: parent
            text: {
                switch (notificationType) {
                    case 0: return "✕"  // Error
                    case 1: return "⚠"  // Warning
                    case 2: return "ℹ"  // Info
                    case 3: return "✓"  // Success
                    default: return "•"
                }
            }
            color: themeRef.textOnAccent
            font.pixelSize: themeRef.fontSizeLg
            font.bold: true
        }
    }
    
    // Контент
    Column {
        id: contentColumn
        anchors.left: iconContainer.right
        anchors.right: closeButton.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: themeRef.spacingMd
        spacing: themeRef.spacingXs
        
        Text {
            id: titleText
            width: parent.width
            text: root.title
            color: themeRef.textPrimary
            font.pixelSize: themeRef.fontSizeMd
            font.weight: Font.Medium
            font.family: themeRef.fontSecondary
            elide: Text.ElideRight
            visible: text.length > 0
        }
        
        Text {
            id: messageText
            width: parent.width
            text: root.message
            color: themeRef.textSecondary
            font.pixelSize: themeRef.fontSizeSm
            font.family: themeRef.fontSecondary
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
        }
    }
    
    // Кнопка закрытия
    Rectangle {
        id: closeButton
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: themeRef.spacingXs
        width: themeRef.iconSm
        height: width
        radius: width / 2
        color: closeHover.hovered ? themeRef.backgroundHover : themeRef.transparent
        
        HoverHandler {
            id: closeHover
        }
        
        TapHandler {
            onTapped: {
                root.isDismissed = true
                if (notificationManager) {
                    notificationManager.dismissNotification(root.notificationId)
                }
            }
        }
        
        Text {
            anchors.centerIn: parent
            text: "×"
            color: themeRef.textSecondary
            font.pixelSize: themeRef.fontSizeLg
            font.bold: true
        }
    }
    
    // Автоматическое скрытие
    Timer {
        id: autoHideTimer
        interval: root.duration > 0 ? root.duration : 5000
        running: root.duration > 0 && !root.isDismissed
        onTriggered: {
            root.isDismissed = true
            if (notificationManager) {
                notificationManager.dismissNotification(root.notificationId)
            }
        }
    }
    
    // Анимация появления
    Component.onCompleted: {
        opacity = 0
        scale = 0.8
        Qt.callLater(function() {
            opacity = 1
            scale = 1.0
        })
    }
}

