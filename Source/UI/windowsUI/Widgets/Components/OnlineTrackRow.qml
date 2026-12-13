import QtQuick
import SoundLink 1.0

// A YouTube Music track on the page of an artist: dimmed until it is on disk, with a download button.
Rectangle {
    id: root

    required property int index
    required property int trackId
    required property string title
    required property string artist
    required property string album
    required property string duration
    required property color artTint
    required property string artUrl
    required property bool downloaded

    // Whose track it is, for lists with tracks of several artists.
    property bool showArtist: false
    property bool playing: false
    property int number: index + 1
    property real indexColWidth: 60
    property real albumColWidth: 170
    // Wider than the buttons need when the columns have to line up with TrackRow.
    property real actionsColWidth: 64
    readonly property bool onDisk: downloaded || jobState === DownloadListModel.Done
    readonly property bool busy: !onDisk && (jobState === DownloadListModel.Queued || jobState === DownloadListModel.Downloading)
    readonly property bool failed: !onDisk && jobState === DownloadListModel.Failed

    // DownloadListModel.State of the download job, -1 without one.
    property int jobState: -1
    property real progress: -1

    function updateJob() {
        jobState = DownloadsViewModel.stateOf(trackId);
        progress = DownloadsViewModel.progressOf(trackId);
    }

    onTrackIdChanged: updateJob()
    Component.onCompleted: updateJob()

    Connections {
        target: DownloadsViewModel
        function onChanged() { root.updateJob(); }
    }

    signal playRequested
    signal menuRequested(point scenePosition)

    implicitHeight: Theme.metrics.rowHeight
    radius: Theme.metrics.radiusMd
    color: hover.hovered ? Theme.palette.hoverOverlay : "transparent"

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: (mouse) => {
            if (mouse.button === Qt.RightButton)
                root.menuRequested(root.mapToItem(null, mouse.x, mouse.y));
        }
        onDoubleClicked: (mouse) => {
            if (mouse.button === Qt.LeftButton)
                root.playRequested();
        }
    }

    Text {
        id: numberCell
        width: root.indexColWidth
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        horizontalAlignment: Text.AlignHCenter
        text: root.number
        color: Theme.palette.textTertiary
        font.family: Theme.typography.family
        font.pixelSize: Theme.typography.bodySize
    }

    AlbumArt {
        id: art
        anchors.left: numberCell.right
        anchors.verticalCenter: parent.verticalCenter
        width: 36; height: 36
        tint: root.artTint
        source: root.artUrl
        opacity: root.onDisk || root.playing ? 1 : 0.55
    }

    Column {
        anchors.left: art.right
        anchors.leftMargin: 12
        anchors.right: albumCell.left
        anchors.rightMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2

        Text {
            width: parent.width
            elide: Text.ElideRight
            text: root.title
            color: root.playing ? Theme.palette.accent : root.onDisk ? Theme.palette.textPrimary : Theme.palette.iconDefault
            font.family: Theme.typography.family
            font.pixelSize: Theme.typography.bodySize
            font.weight: Font.DemiBold
        }
        Row {
            width: parent.width
            spacing: 5

            AppIcon {
                id: sourceMark
                anchors.verticalCenter: parent.verticalCenter
                width: 11; height: 11
                name: root.onDisk ? "download" : "globe"
                color: Theme.palette.textTertiary
            }
            Text {
                width: parent.width - sourceMark.width - parent.spacing
                elide: Text.ElideRight
                text: (root.showArtist ? root.artist : "YouTube") + " · "
                    + (root.onDisk ? "downloaded" : root.failed ? "download failed" : "not downloaded")
                color: Theme.palette.textTertiary
                font.family: Theme.typography.family
                font.pixelSize: Theme.typography.smallSize
            }
        }
    }

    Text {
        id: albumCell
        width: root.albumColWidth
        visible: width > 0
        anchors.right: durationCell.left
        anchors.rightMargin: 32
        anchors.verticalCenter: parent.verticalCenter
        elide: Text.ElideRight
        text: root.album
        color: Theme.palette.textSecondary
        font.family: Theme.typography.family
        font.pixelSize: Theme.typography.bodySize
    }

    Text {
        id: durationCell
        width: 50
        anchors.right: actions.left
        anchors.rightMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        text: root.duration
        color: Theme.palette.textSecondary
        font.family: Theme.typography.family
        font.pixelSize: Theme.typography.bodySize
    }

    Item {
        id: actions

        readonly property real buttonsX: width - 64

        width: root.actionsColWidth
        height: 30
        anchors.right: parent.right
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter

        IconButton {
            visible: !root.onDisk && !root.busy
            x: actions.buttonsX
            implicitWidth: 30; implicitHeight: 30
            iconName: "download"
            iconSize: 16
            onClicked: root.failed ? DownloadsViewModel.retry(root.trackId) : DownloadsViewModel.download(root.trackId)
        }
        Text {
            visible: root.busy
            x: actions.buttonsX
            width: 30
            height: parent.height
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: root.progress >= 0 && root.jobState === DownloadListModel.Downloading ? Math.round(root.progress * 100) + "%" : "…"
            color: Theme.palette.textPrimary
            font.family: Theme.typography.family
            font.pixelSize: Theme.typography.tinySize
        }
        AppIcon {
            visible: root.onDisk
            x: actions.buttonsX + 7; y: 7
            width: 16; height: 16
            name: "check"
            color: Theme.palette.iconActive
        }
        IconButton {
            id: moreButton
            anchors.right: parent.right
            implicitWidth: 30; implicitHeight: 30
            iconName: "more"
            iconSize: 16
            onClicked: root.menuRequested(moreButton.mapToItem(null, 0, moreButton.height + 4))
        }
    }

    HoverHandler { id: hover }
}
