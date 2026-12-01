import QtQuick

QtObject {
    id: root

    required property string imageId
    required property bool active
    property bool highPriority: false

    readonly property url source: state.source
    readonly property bool animated: state.animated
    readonly property bool ready: state.finished && state.source.toString().length > 0
    readonly property bool failed: state.finished && !ready
    readonly property bool loading: active && imageId.length > 0 && !state.finished

    property QtObject state: QtObject {
        property string requestedId
        property url source
        property bool animated: false
        property bool finished: false
        property bool initialized: false
    }

    function syncRequest() {
        if (!state.initialized)
            return

        const nextId = active ? imageId : ""
        const previousId = state.requestedId
        if (previousId === nextId)
            return

        state.requestedId = nextId
        state.source = ""
        state.animated = false
        state.finished = false
        if (previousId)
            imageManager.releasePreview(previousId)
        if (nextId)
            imageManager.retainPreview(nextId, highPriority)
    }

    onImageIdChanged: syncRequest()
    onActiveChanged: syncRequest()
    Component.onCompleted: {
        state.initialized = true
        syncRequest()
    }
    Component.onDestruction: {
        if (state.requestedId)
            imageManager.releasePreview(state.requestedId)
    }

    property Connections resultConnection: Connections {
        target: imageManager

        function onPreviewFinished(imageId, source, animated) {
            if (imageId === state.requestedId) {
                state.animated = animated
                state.source = source
                state.finished = true
            }
        }
    }
}
