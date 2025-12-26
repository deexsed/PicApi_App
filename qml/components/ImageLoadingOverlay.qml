import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import "../styles"

/**
 * Премиум компонент загрузки изображений с плавным прогрессом
 * Адаптивное масштабирование и оптимизированные визуальные эффекты
 */
Item {
    id: root
    
    required property QtObject themeRef
    property real progress: 0.0  // 0.0 - 1.0
    property bool isLoading: false
    
    anchors.fill: parent
    visible: root.isLoading
    opacity: root.isLoading ? 1 : 0
    
    Behavior on opacity {
        NumberAnimation {
            duration: themeRef.animNormal
            easing.type: Easing.OutCubic
        }
    }
    
    // Плавная интерполяция прогресса для устранения резких скачков
    property real smoothProgress: 0.0
    
    Behavior on smoothProgress {
        NumberAnimation {
            duration: themeRef.animNormal
            easing.type: Easing.OutCubic
        }
    }
    
    // Обновляем плавный прогресс при изменении реального
    onProgressChanged: {
        smoothProgress = progress
    }
    
    // Адаптивный размер индикатора на основе размера карточки
    readonly property real cardSize: Math.min(parent.width, parent.height)
    readonly property real indicatorSize: {
        // Масштабирование: для маленьких карточек - больше процент, для больших - меньше
        if (cardSize < 150) return cardSize * 0.35  // Маленькие карточки
        if (cardSize < 300) return cardSize * 0.3   // Средние карточки
        return cardSize * 0.25  // Большие карточки
    }
    
    // Фон с улучшенным shimmer эффектом
    Rectangle {
        anchors.fill: parent
        color: themeRef.backgroundCard
        
        // Улучшенный shimmer эффект с градиентом (только когда прогресс неизвестен)
        Rectangle {
            id: shimmer
            width: parent.width * 0.5
            height: parent.height
            x: -width
            visible: root.isLoading && root.smoothProgress === 0
            
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: themeRef.transparent }
                GradientStop { position: 0.3; color: Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.1) }
                GradientStop { position: 0.5; color: Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.2) }
                GradientStop { position: 0.7; color: Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.1) }
                GradientStop { position: 1.0; color: themeRef.transparent }
            }
            
            SequentialAnimation on x {
                running: root.isLoading && root.smoothProgress === 0
                loops: Animation.Infinite
                NumberAnimation { 
                    to: parent.width + shimmer.width
                    duration: themeRef.animAmbientMedium
                    easing.type: Easing.InOutSine
                }
                PropertyAction { value: -shimmer.width }
            }
        }
    }
    
    // Центральный индикатор прогресса с адаптивным размером
    Item {
        id: progressContainer
        anchors.centerIn: parent
        width: root.indicatorSize
        height: width
        visible: root.isLoading
        
        // Плавное появление с масштабированием
        scale: root.isLoading ? 1.0 : 0.85
        opacity: root.isLoading ? 1.0 : 0.0
        
        Behavior on scale {
            NumberAnimation {
                duration: themeRef.animNormal
                easing.type: Easing.OutBack
            }
        }
        Behavior on opacity {
            NumberAnimation {
                duration: themeRef.animFast
                easing.type: Easing.OutCubic
            }
        }
        
        // Внешнее пульсирующее свечение (GPU-ускоренное)
        Rectangle {
            id: glowRing
            anchors.centerIn: parent
            width: parent.width * 1.8
            height: width
            radius: width / 2
            color: themeRef.transparent
            visible: root.isLoading
            
            // Объявить свойство перед использованием в layer.effect
            property real glowOpacity: 0.15
            
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowColor: themeRef.accent
                shadowBlur: themeRef.shadowBlurMedium * 1.2
                shadowOpacity: glowRing.glowOpacity  // Явно указать источник свойства
                shadowVerticalOffset: 0
                shadowHorizontalOffset: 0
            }
            
            SequentialAnimation on glowOpacity {
                running: root.isLoading
                loops: Animation.Infinite
                NumberAnimation { 
                    to: 0.35
                    duration: themeRef.animSlow
                    easing.type: Easing.InOutSine
                }
                NumberAnimation { 
                    to: 0.15
                    duration: themeRef.animSlow
                    easing.type: Easing.InOutSine
                }
            }
        }
        
        // Круговой прогресс-бар с улучшенной визуализацией
        Canvas {
            id: progressCanvas
            anchors.fill: parent
            
            property real progressValue: root.smoothProgress
            // Адаптивная толщина линии на основе размера индикатора
            property real lineWidth: Math.max(3, Math.min(parent.width / 10, 6))
            property real radius: (Math.min(width, height) - lineWidth) / 2
            
            antialiasing: true
            
            // Оптимизация: перерисовываем только при изменении прогресса
            onProgressValueChanged: {
                if (root.isLoading) {
                    requestPaint()
                }
            }
            
            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                
                var centerX = width / 2
                var centerY = height / 2
                
                // Фоновый круг с градиентом
                ctx.beginPath()
                ctx.arc(centerX, centerY, radius, 0, 2 * Math.PI)
                
                // Градиент для фона
                var bgGradient = ctx.createLinearGradient(0, 0, width, height)
                bgGradient.addColorStop(0, Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.12))
                bgGradient.addColorStop(1, Qt.rgba(themeRef.accent.r, themeRef.accent.g, themeRef.accent.b, 0.08))
                
                ctx.strokeStyle = bgGradient
                ctx.lineWidth = lineWidth
                ctx.lineCap = "round"
                ctx.stroke()
                
                // Прогресс круг с градиентом и свечением
                if (progressValue > 0) {
                    var startAngle = -Math.PI / 2
                    var endAngle = startAngle + (progressValue * 2 * Math.PI)
                    
                    // Создаем градиент для прогресса (от яркого к более яркому)
                    var progressGradient = ctx.createLinearGradient(
                        centerX + radius * Math.cos(startAngle),
                        centerY + radius * Math.sin(startAngle),
                        centerX + radius * Math.cos(endAngle),
                        centerY + radius * Math.sin(endAngle)
                    )
                    
                    // Более яркий в начале, немного темнее в конце
                    var accentR = themeRef.accent.r
                    var accentG = themeRef.accent.g
                    var accentB = themeRef.accent.b
                    
                    progressGradient.addColorStop(0, Qt.rgba(accentR, accentG, accentB, 1.0))
                    progressGradient.addColorStop(0.5, Qt.rgba(accentR * 1.1, accentG * 1.1, accentB * 1.1, 1.0))
                    progressGradient.addColorStop(1, Qt.rgba(accentR, accentG, accentB, 0.95))
                    
                    ctx.beginPath()
                    ctx.arc(centerX, centerY, radius, startAngle, endAngle)
                    ctx.strokeStyle = progressGradient
                    ctx.lineWidth = lineWidth
                    ctx.lineCap = "round"
                    ctx.lineJoin = "round"
                    ctx.stroke()
                    
                    // Свечение на конце прогресса (если не завершено)
                    if (progressValue < 1.0 && progressValue > 0.05) {
                        var glowAngle = endAngle
                        var glowStart = glowAngle - 0.2
                        var glowEnd = glowAngle + 0.1
                        
                        // Внешнее свечение
                        ctx.beginPath()
                        ctx.arc(centerX, centerY, radius, glowStart, glowEnd)
                        ctx.strokeStyle = Qt.rgba(accentR, accentG, accentB, 0.8)
                        ctx.lineWidth = lineWidth * 1.4
                        ctx.lineCap = "round"
                        ctx.stroke()
                        
                        // Внутреннее свечение
                        ctx.beginPath()
                        ctx.arc(centerX, centerY, radius, glowStart, glowEnd)
                        ctx.strokeStyle = Qt.rgba(accentR, accentG, accentB, 1.0)
                        ctx.lineWidth = lineWidth * 0.8
                        ctx.lineCap = "round"
                        ctx.stroke()
                    }
                }
            }
        }
        
        // Вращающийся индикатор (когда прогресс неизвестен) - оптимизированный
        Canvas {
            id: spinnerCanvas
            anchors.fill: parent
            visible: root.isLoading && root.smoothProgress === 0
            
            property real rotationAngle: 0
            property real arcLength: 0.5
            
            antialiasing: true
            
            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                
                var centerX = width / 2
                var centerY = height / 2
                var radius = (Math.min(width, height) - progressCanvas.lineWidth) / 2
                var lineWidth = progressCanvas.lineWidth
                
                var startAngle = (rotationAngle * Math.PI / 180) - Math.PI / 2
                var endAngle = startAngle + (arcLength * 2 * Math.PI)
                
                // Градиент для спиннера
                var spinnerGradient = ctx.createLinearGradient(0, 0, width, height)
                spinnerGradient.addColorStop(0, themeRef.accent)
                spinnerGradient.addColorStop(0.5, Qt.rgba(themeRef.accent.r * 1.2, themeRef.accent.g * 1.2, themeRef.accent.b * 1.2, 1.0))
                spinnerGradient.addColorStop(1, themeRef.accent)
                
                ctx.beginPath()
                ctx.arc(centerX, centerY, radius, startAngle, endAngle)
                ctx.strokeStyle = spinnerGradient
                ctx.lineWidth = lineWidth
                ctx.lineCap = "round"
                ctx.stroke()
            }
            
            NumberAnimation on rotationAngle {
                running: root.isLoading && root.smoothProgress === 0
                from: 0
                to: 360
                duration: themeRef.animVerySlow
                loops: Animation.Infinite
                easing.type: Easing.Linear
            }
            
            SequentialAnimation on arcLength {
                running: root.isLoading && root.smoothProgress === 0
                loops: Animation.Infinite
                NumberAnimation {
                    from: 0.3
                    to: 0.75
                    duration: themeRef.animSlow
                    easing.type: Easing.InOutSine
                }
                NumberAnimation {
                    from: 0.75
                    to: 0.3
                    duration: themeRef.animSlow
                    easing.type: Easing.InOutSine
                }
            }
            
            // Оптимизация: перерисовываем только при изменении
            onRotationAngleChanged: if (visible) requestPaint()
            onArcLengthChanged: if (visible) requestPaint()
        }
        
        // Процент загрузки с улучшенной типографикой
        Text {
            id: percentageText
            anchors.centerIn: parent
            text: Math.round(root.smoothProgress * 100) + "%"
            color: themeRef.textPrimary
            // Адаптивный размер шрифта на основе размера индикатора
            font.pixelSize: Math.max(themeRef.fontSizeSm, Math.min(parent.width / 4, themeRef.fontSizeLg))
            font.weight: 600  // Semibold weight
            font.family: themeRef.fontMono
            
            opacity: root.smoothProgress > 0 ? 1 : 0
            visible: root.smoothProgress > 0
            
            Behavior on opacity {
                NumberAnimation { 
                    duration: themeRef.animNormal
                    easing.type: Easing.OutCubic
                }
            }
            
            // Улучшенная тень для читаемости
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowColor: themeRef.accent
                shadowBlur: themeRef.shadowBlurSoft
                shadowOpacity: themeRef.shadowOpacitySoft * 0.6
                shadowVerticalOffset: 1
                shadowHorizontalOffset: 0
            }
        }
    }
}
