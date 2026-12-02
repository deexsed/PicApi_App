pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Shapes

Item {
    id: root

    required property QtObject themeRef
    required property string imageId
    required property string imageUrl
    property string previewUrl: ""
    required property string sourceApi
    required property string tag
    required property bool favorite
    required property bool concealed
    required property bool loadMedia
    required property bool inViewport
    required property bool autoplay
    required property int captionHeight
    required property bool presented

    readonly property bool thumbnailReady: media.ready
        && (concealed ? blurred.status : still.status) === Image.Ready
    readonly property bool imageReady: thumbnailReady && (presented || media.previouslyShown)
    readonly property bool previewFailed: media.failed
        || (concealed ? blurred.status : still.status) === Image.Error
    readonly property int artworkRadius: themeRef.radiusXl
    readonly property string galleryFont: "Inter"

    signal clicked()
    signal favoriteClicked()

    onImageReadyChanged: {
        if (imageReady && presented && !media.previouslyShown)
            imageManager.markPreviewShown(media.imageId)
    }

    MediaSource {
        id: media
        imageId: root.previewUrl ? root.imageId + "-preview" : root.imageId
        imageUrl: root.previewUrl || root.imageUrl
        active: root.loadMedia
        highPriority: root.inViewport
    }

    AbstractButton {
        id: open
        anchors.fill: parent
        Accessible.name: root.concealed ? qsTr("Blurred NSFW preview")
                       : root.tag || root.sourceApi || qsTr("Open image")
        onClicked: root.clicked()

        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }

    Item {
        id: artwork
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: caption.top
        clip: true

        Rectangle {
            anchors.fill: parent
            color: root.themeRef.surface
        }

        Image {
            id: still
            anchors.fill: parent
            source: root.concealed ? "" : media.thumbnailSource
            fillMode: Image.PreserveAspectCrop
            visible: !root.concealed && root.imageReady
            cache: false
        }

        Image {
            id: blurred
            anchors.fill: parent
            source: {
                const thumbnail = media.thumbnailSource.toString()
                return root.concealed && thumbnail ? thumbnail + "-blurred" : ""
            }
            fillMode: Image.PreserveAspectCrop
            visible: root.concealed && root.imageReady
            cache: false
        }

        Loader {
            anchors.fill: parent
            active: !root.concealed && root.imageReady && media.animated && root.autoplay && root.inViewport
            visible: !root.concealed
            asynchronous: true
            sourceComponent: AnimatedImage {
                source: media.source
                asynchronous: true
                sourceSize: Qt.size(384, 288)
                fillMode: Image.PreserveAspectCrop
                cache: false
                playing: true
                visible: status === AnimatedImage.Ready
            }
        }

        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.margins: 10
            visible: !root.concealed && root.imageReady && media.animated
            width: formatLabel.implicitWidth + 14
            height: 22
            radius: height / 2
            color: "#b51b1820"

            Text {
                id: formatLabel
                anchors.centerIn: parent
                text: "GIF"
                color: "white"
                font.family: root.galleryFont
                font.pixelSize: 10
                font.weight: Font.DemiBold
            }
        }

        Rectangle {
            anchors.centerIn: parent
            visible: root.concealed && root.imageReady
            width: Math.min(parent.width - 16, blurredLabel.implicitWidth + 24)
            height: 28
            radius: height / 2
            color: "#df1b1820"

            Text {
                id: blurredLabel
                anchors.centerIn: parent
                width: parent.width - 16
                text: qsTr("Blurred NSFW preview")
                color: "white"
                font.family: root.galleryFont
                font.pixelSize: 11
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
            }
        }

        Column {
            anchors.centerIn: parent
            width: parent.width - 12
            spacing: 6
            visible: !root.imageReady

            ToolButton {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 30
                height: 30
                enabled: false
                Accessible.ignored: true
                background: null
                icon.source: "qrc:/qt/qml/picapiApp/resources/icons/" + (root.concealed ? "eye-off"
                    : root.previewFailed ? "warning" : "image") + ".svg"
                icon.width: 19
                icon.height: 19
                icon.color: root.themeRef.textMuted
            }

            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: root.previewFailed ? qsTr("Preview unavailable")
                      : root.inViewport ? qsTr("Loading preview…") : ""
                visible: text !== ""
                color: root.themeRef.textSecondary
                font.pixelSize: root.themeRef.fontSizeXs
            }
        }

        // Paint only the corners over the images, avoiding an offscreen layer per tile.
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                strokeWidth: -1
                fillColor: root.themeRef.background
                fillRule: ShapePath.OddEvenFill

                PathRectangle { width: artwork.width; height: artwork.height }
                PathRectangle {
                    width: artwork.width
                    height: artwork.height
                    radius: root.artworkRadius
                }
            }
        }
    }

    Rectangle {
        anchors.fill: artwork
        visible: open.activeFocus
        radius: root.artworkRadius
        color: "transparent"
        border.width: 2
        border.color: root.themeRef.borderFocus
    }

    ToolButton {
        id: favoriteButton
        anchors.top: artwork.top
        anchors.right: artwork.right
        anchors.margins: 9
        width: 32
        height: 32
        padding: 0
        hoverEnabled: true
        Accessible.name: root.favorite ? qsTr("Remove from favorites") : qsTr("Add to favorites")
        onClicked: root.favoriteClicked()

        background: Rectangle {
            radius: width / 2
            color: favoriteButton.down || favoriteButton.hovered || favoriteButton.activeFocus
                ? "#ef1b1820" : "#aa1b1820"
            border.width: favoriteButton.activeFocus ? 2 : 0
            border.color: "white"
        }
        icon.source: root.favorite ? "qrc:/qt/qml/picapiApp/resources/icons/star.svg"
                                   : "qrc:/qt/qml/picapiApp/resources/icons/heart.svg"
        icon.width: 16
        icon.height: 16
        icon.color: root.favorite ? "#ffcc80" : "white"

        ToolTip.text: Accessible.name
        ToolTip.visible: hovered
        ToolTip.delay: 500
    }

    RowLayout {
        id: caption
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 2
        anchors.rightMargin: 2
        height: root.captionHeight
        spacing: 8

        Text {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            text: root.tag || root.sourceApi
            color: root.themeRef.textPrimary
            font.family: root.galleryFont
            font.pixelSize: 13
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }

        Text {
            Layout.maximumWidth: caption.width * 0.42
            visible: root.tag !== "" && root.sourceApi !== "" && root.tag !== root.sourceApi
            text: root.sourceApi
            color: root.themeRef.textSecondary
            font.family: root.galleryFont
            font.pixelSize: 11
            elide: Text.ElideRight
        }
    }
}
