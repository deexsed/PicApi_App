import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../styles"

/**
 * Компонент для отображения прогресса долгих операций
 * Использует ProgressManager для получения информации о прогрессе
 */
Rectangle {
    id: root
    
    required property QtObject themeRef
    
    property alias progress: progressBar.value
    property alias statusText: statusLabel.text
    property alias operationName: operationLabel.text
    property bool isActive: false
    
    visible: isActive
    color: themeRef.backgroundCard
    radius: themeRef.radiusLg
    border.width: themeRef.borderWidthNormal
    border.color: themeRef.border
    
    implicitWidth: themeRef.progressIndicatorWidth
    implicitHeight: themeRef.progressIndicatorHeight
    
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: themeRef.spacingMd
        
        spacing: themeRef.spacingSm
        
        // Название операции
        Text {
            id: operationLabel
            Layout.fillWidth: true
            color: themeRef.textPrimary
            font.pixelSize: themeRef.fontSizeMd
            font.weight: Font.Medium
            elide: Text.ElideRight
        }
        
        // Прогресс-бар
        ProgressBar {
            id: progressBar
            Layout.fillWidth: true
            from: 0
            to: 100
            value: 0
            
            background: Rectangle {
                implicitWidth: themeRef.progressBarWidth
                implicitHeight: themeRef.progressBarHeight
                color: themeRef.backgroundSecondary
                radius: themeRef.radiusSm
            }
            
            contentItem: Item {
                implicitWidth: themeRef.progressBarWidth
                implicitHeight: themeRef.progressBarHeight
                
                Rectangle {
                    width: progressBar.visualPosition * parent.width
                    height: parent.height
                    radius: themeRef.radiusSm
                    color: themeRef.accent
                    
            Behavior on width {
                NumberAnimation {
                    duration: themeRef.animFast
                    easing.type: Easing.OutCubic
                }
            }
                }
            }
        }
        
        // Текст статуса
        Text {
            id: statusLabel
            Layout.fillWidth: true
            color: themeRef.textSecondary
            font.pixelSize: themeRef.fontSizeSm
            elide: Text.ElideRight
        }
    }
}

