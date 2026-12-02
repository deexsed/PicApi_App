pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "../styles"

Item {
    id: root

    required property Theme themeRef
    required property string imageId
    required property string imageUrl
    required property string previewUrl
    required property string sourceApi
    required property string tag
    required property bool favorite
    required property bool concealed
    required property bool loadMedia
    required property bool inViewport
    required property bool autoplay
    required property bool scrolling
    required property int captionHeight
    required property bool presented

    readonly property bool thumbnailReady: media.ready
        && (concealed ? obscuredPreview.status : preview.status) === Image.Ready
    readonly property bool imageReady: thumbnailReady && (presented || media.previouslyShown)
    readonly property bool previewFailed: media.failed
        || (concealed ? obscuredPreview.status : preview.status) === Image.Error
    readonly property color frameColor: themeRef.surface
    readonly property bool canPlay: autoplay && inViewport && imageReady && !concealed && media.animated
    readonly property bool startPlayback: canPlay && !scrolling
    property bool keepPlayback: false

    signal clicked()
    signal favoriteClicked()

    onImageReadyChanged: {
        if (imageReady && presented && !media.previouslyShown)
            imageManager.markPreviewShown(media.imageId)
    }
    onCanPlayChanged: if (!canPlay) keepPlayback = false
    onStartPlaybackChanged: if (startPlayback) keepPlayback = true
    onImageIdChanged: keepPlayback = startPlayback

    MediaSource {
        id: media
        imageId: root.previewUrl ? root.imageId + "-preview" : root.imageId
        imageUrl: root.previewUrl || root.imageUrl
        active: root.loadMedia
        highPriority: root.inViewport
    }

    Rectangle {
        anchors.fill: parent
        radius: root.themeRef.radiusLg
        color: root.frameColor
    }

    AbstractButton {
        id: openButton
        anchors.fill: parent
        hoverEnabled: true
        Accessible.name: root.concealed ? qsTr("Blurred NSFW preview")
            : root.tag || root.sourceApi || qsTr("Open image")
        onClicked: root.clicked()

        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }

    Item {
        id: artwork
        x: 1
        y: 1
        width: Math.max(0, parent.width - 2)
        height: Math.max(0, parent.height - root.captionHeight - 1)
        clip: true

        Rectangle {
            anchors.fill: parent
            color: root.themeRef.mediaCanvas
        }

        Item {
            anchors.fill: parent
            opacity: root.imageReady ? 1 : 0
            visible: opacity > 0

            Behavior on opacity {
                enabled: root.themeRef.motionEnabled && root.imageReady
                    && !media.previouslyShown && root.inViewport && !root.scrolling && !root.concealed
                NumberAnimation { duration: 140; easing.type: Easing.OutCubic }
            }

            Image {
                id: preview
                anchors.fill: parent
                source: root.concealed ? "" : media.thumbnailSource
                fillMode: Image.PreserveAspectCrop
                visible: !root.concealed && status === Image.Ready
                asynchronous: true
                cache: false
            }

            Image {
                id: obscuredPreview
                anchors.fill: parent
                source: root.concealed && media.ready ? media.thumbnailSource.toString() + "-blurred" : ""
                fillMode: Image.PreserveAspectCrop
                visible: root.concealed && status === Image.Ready
                asynchronous: true
                cache: false
            }

            Loader {
                anchors.fill: parent
                asynchronous: true
                active: root.canPlay && root.keepPlayback
                sourceComponent: AnimatedImage {
                    source: media.source
                    asynchronous: true
                    sourceSize: Qt.size(384, 288)
                    fillMode: Image.PreserveAspectCrop
                    cache: false
                    playing: !root.scrolling
                    paused: root.themeRef.windowGeometryChanging
                    visible: status === AnimatedImage.Ready
                }
            }
        }

        Column {
            anchors.centerIn: parent
            width: Math.max(0, parent.width - 20)
            spacing: 6
            visible: !root.imageReady

            ToolButton {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 24
                height: 24
                padding: 0
                enabled: false
                Accessible.ignored: true
                background: null
                icon.source: "qrc:/qt/qml/picapiApp/resources/icons/" + (root.concealed ? "eye-off"
                    : root.previewFailed ? "warning" : "image") + ".svg"
                icon.width: 18
                icon.height: 18
                icon.color: root.themeRef.textSecondary
            }

            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: root.previewFailed ? qsTr("Preview unavailable")
                    : root.inViewport ? qsTr("Loading preview…") : ""
                visible: text !== ""
                color: root.themeRef.textSecondary
                font.family: root.themeRef.fontPrimary
                font.pixelSize: 11
            }
        }

        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.margins: 10
            visible: !root.concealed && root.imageReady && media.animated
            width: formatLabel.implicitWidth + 14
            height: 22
            radius: 5
            color: "#db14191b"

            Text {
                id: formatLabel
                anchors.centerIn: parent
                text: "GIF"
                color: "white"
                font.family: root.themeRef.fontMono
                font.pixelSize: 11
                font.weight: Font.DemiBold
            }
        }

        Rectangle {
            anchors.centerIn: parent
            visible: root.concealed && root.imageReady
            width: Math.max(0, Math.min(parent.width - 16, obscuredLabel.implicitWidth + 24))
            height: 28
            radius: 6
            color: "#eb14191b"

            Text {
                id: obscuredLabel
                anchors.centerIn: parent
                width: parent.width - 16
                text: qsTr("Blurred NSFW preview")
                color: "white"
                font.family: root.themeRef.fontPrimary
                font.pixelSize: 11
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
            }
        }

        MediaCorners {
            anchors.fill: parent
            surround: root.themeRef.background
            cornerRadius: root.themeRef.radiusLg - 1
            topOnly: true
        }
    }

    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 11
        anchors.rightMargin: 11
        height: root.captionHeight
        spacing: 0

        Item { Layout.fillHeight: true }

        Text {
            Layout.fillWidth: true
            text: root.tag || root.sourceApi || qsTr("Open image")
            color: root.themeRef.textPrimary
            font.family: root.themeRef.fontPrimary
            font.pixelSize: 13
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }

        Text {
            Layout.fillWidth: true
            visible: root.tag !== "" && root.sourceApi !== "" && root.tag !== root.sourceApi
            text: root.sourceApi
            color: root.themeRef.textSecondary
            font.family: root.themeRef.fontMono
            font.pixelSize: 11
            elide: Text.ElideRight
        }

        Item { Layout.fillHeight: true }
    }

    Rectangle {
        anchors.fill: parent
        radius: root.themeRef.radiusLg
        color: openButton.down ? Qt.rgba(0, 0, 0, 0.08) : "transparent"
        border.width: openButton.visualFocus ? 2 : 1
        border.color: openButton.visualFocus ? root.themeRef.borderFocus
            : openButton.hovered ? root.themeRef.textSecondary : root.themeRef.border
    }

    ToolButton {
        id: favoriteButton
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 7
        width: 40
        height: 40
        padding: 0
        hoverEnabled: true
        Accessible.name: root.favorite ? qsTr("Remove from favorites") : qsTr("Add to favorites")
        onClicked: root.favoriteClicked()

        background: Item {
            Rectangle {
                anchors.centerIn: parent
                width: 32
                height: width
                radius: width / 2
                color: root.favorite
                    ? (favoriteButton.down ? root.themeRef.accentPressed : root.themeRef.accent)
                    : favoriteButton.down || favoriteButton.hovered || favoriteButton.visualFocus
                        ? "#f014191b" : "#c214191b"
                border.width: favoriteButton.visualFocus ? 2 : 1
                border.color: favoriteButton.visualFocus ? "#ffffff" : "#45ffffff"
            }
        }

        icon.source: "qrc:/qt/qml/picapiApp/resources/icons/heart.svg"
        icon.width: 16
        icon.height: 16
        icon.color: root.favorite ? root.themeRef.textOnAccent : "white"
        ToolTip.text: Accessible.name
        ToolTip.visible: hovered
        ToolTip.delay: 500
    }
}
