import QtQuick

QtObject {
    id: root

    required property string imageId
    property string imageUrl: ""
    required property bool active
    property bool highPriority: false

    readonly property url source: state.source
    readonly property url thumbnailSource: ready ? state.thumbnailSource : ""
    readonly property bool animated: state.animated
    readonly property bool previouslyShown: ready && state.previouslyShown
    readonly property bool ready: active && state.requestedId === imageId && state.finished && state.source.toString().length > 0
    readonly property bool failed: active && state.requestedId === imageId && state.finished && !ready
    readonly property bool loading: active && imageId.length > 0 && !ready && !failed

    property QtObject state: QtObject {
        property string requestedId
        property url source
        property url thumbnailSource
        property bool animated: false
        property bool previouslyShown: false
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

        state.finished = false
        state.source = ""
        state.thumbnailSource = ""
        state.animated = false
        state.previouslyShown = false
        state.requestedId = nextId
        if (previousId)
            imageManager.releasePreview(previousId)
        if (nextId)
            imageManager.retainPreview(nextId, imageUrl, highPriority)
    }

    function scheduleRequest() {
        Qt.callLater(syncRequest)
    }

    onImageIdChanged: scheduleRequest()
    onImageUrlChanged: scheduleRequest()
    onActiveChanged: scheduleRequest()
    onHighPriorityChanged: {
        if (highPriority && active && state.requestedId === imageId && imageId)
            imageManager.prioritizePreview(imageId)
    }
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

        function onPreviewFinished(imageId, source, animated, previouslyShown) {
            if (imageId === state.requestedId) {
                state.animated = animated
                state.previouslyShown = previouslyShown
                state.source = source
                state.thumbnailSource = source.toString().length > 0
                    ? "image://cached/" + imageId + "/thumbnail" : ""
                state.finished = true
            }
        }
    }
}
