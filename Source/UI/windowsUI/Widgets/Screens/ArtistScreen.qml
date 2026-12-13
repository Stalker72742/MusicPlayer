pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SoundLink 1.0

// An artist: everything on disk plus what YouTube Music has (ArtistOnlineViewModel).
LibraryView {
    id: root

    property bool showLocal: true
    readonly property bool showOnline: ArtistOnlineViewModel.enabled
    readonly property TrackListModel onlineTracks: ArtistOnlineViewModel.tracks
    readonly property var shownAlbums: ArtistOnlineViewModel.albums.filter((album) => showLocal || album.localCount === 0)

    // Online tracks that are neither on disk nor being downloaded.
    property int missingCount: 0

    function updateMissing() {
        missingCount = ArtistOnlineViewModel.missingIds().length;
    }

    Component.onCompleted: updateMissing()

    Connections {
        target: DownloadsViewModel
        function onChanged() { root.updateMissing(); }
    }
    Connections {
        target: root.onlineTracks
        function onCountChanged() { root.updateMissing(); }
        function onDataChanged() { root.updateMissing(); }
        function onModelReset() { root.updateMissing(); }
    }

    readonly property bool gone: CatalogViewModel.currentKind.length === 0
    readonly property int localCount: model !== null ? model.count : 0
    // What Play and Shuffle take: the tracks on disk, or the online ones when there are none.
    readonly property TrackListModel playList: localCount > 0 ? model : onlineTracks
    readonly property bool narrow: width < 860

    title: CatalogViewModel.currentName
    model: CatalogViewModel.currentTracks
    currentTab: "overview"
    showTabs: !gone
    tabs: [
        { id: "overview", title: "Overview" },
        { id: "all", title: "Tracks " + localCount },
        { id: "albums", title: "Albums " + shownAlbums.length },
        { id: "online", title: "Only online " + onlineTracks.count },
        { id: "appears", title: "Appears on " + ArtistOnlineViewModel.appearsOn.count }
    ].filter((tab) => tab.id !== "all" || localCount > 0 || currentTab === "all")

    emptyIcon: "library"
    emptyTitle: gone ? "Nothing here anymore" : "No tracks"
    emptyText: gone ? "Its tracks have left the library." : ""

    function countText(count) {
        return count + (count === 1 ? " track" : " tracks");
    }

    function download(ids) {
        if (ids.length <= 10) {
            DownloadsViewModel.downloadTracks(ids);
            return;
        }
        downloadDialog.ask("Download " + ids.length + " tracks",
                           "They will be saved to your library and downloaded to " + DownloadsViewModel.folder + ".",
                           "Download", () => DownloadsViewModel.downloadTracks(ids));
    }

    function openAlbum(album) {
        if (album.key.length > 0)
            CatalogViewModel.open("album", album.key);
        else
            OnlinePageViewModel.openLink(album.url);
    }

    function openAlbumMenu(point, album) {
        const local = album.key.length > 0;
        const online = album.url.length > 0;
        pageMenu.openAt(point, [
            { text: "Open", icon: "library", action: () => openAlbum(album) },
            local ? { text: "Play", icon: "play", action: () => CatalogViewModel.playGroup("album", album.key) } : null,
            local ? { text: "Add to queue", icon: "queue",
                      action: () => QueueViewModel.current.addSource({ kind: "album", key: album.key }) } : null,
            online ? { separator: true } : null,
            online && local ? { text: "Show on YouTube", icon: "globe", action: () => OnlinePageViewModel.openLink(album.url) } : null,
            online ? { text: "Download from YouTube", icon: "download",
                       action: () => OnlinePageViewModel.openLink(album.url, OnlinePageViewModel.Download) } : null,
            online ? { text: "Open in browser", icon: "globe", action: () => Qt.openUrlExternally(album.url) } : null
        ]);
    }

    component Hint: Text {
        color: Theme.palette.textSecondary
        font.family: Theme.typography.family
        font.pixelSize: Theme.typography.bodySize
    }

    ContextMenu { id: pageMenu }
    CatalogMenu { id: groupMenu }
    TrackMenu { id: onlineMenu }
    ConfirmDialog { id: downloadDialog; danger: false }

    customHeader: RowLayout {
        spacing: 24

        CatalogArt {
            id: picture
            Layout.preferredWidth: root.narrow ? 96 : 132
            Layout.preferredHeight: width
            round: true
            source: CatalogViewModel.currentImage
            initials: CatalogViewModel.currentInitials
            tint: CatalogViewModel.currentTint

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.RightButton
                onClicked: (mouse) => groupMenu.openAt(picture.mapToItem(null, mouse.x, mouse.y),
                                                       "artist", CatalogViewModel.currentKey, false)
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            Hint { text: "Artist"; font.pixelSize: Theme.typography.smallSize }
            Text {
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: root.title
                color: Theme.palette.textPrimary
                font.family: Theme.typography.family
                font.pixelSize: root.narrow ? 28 : 38
                font.weight: Font.Bold
            }
            Hint {
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: (root.localCount > 0 ? root.countText(root.localCount) + " in your library" : "Not in your library")
                    + (root.onlineTracks.count > 0 ? " · " + root.onlineTracks.count + (root.localCount > 0 ? " more online" : " online") : "")
            }

            Flow {
                Layout.fillWidth: true
                Layout.topMargin: 10
                spacing: 8

                TextButton {
                    primary: true
                    enabled: root.playList.count > 0
                    iconName: "play"
                    text: "Play"
                    onClicked: PlayerViewModel.play(root.playList, 0)
                }
                TextButton {
                    enabled: root.playList.count > 0
                    iconName: "shuffle"
                    text: "Shuffle"
                    onClicked: {
                        if (!PlayerViewModel.shuffle)
                            PlayerViewModel.toggleShuffle();
                        PlayerViewModel.play(root.playList, Math.floor(Math.random() * root.playList.count));
                    }
                }
                TextButton {
                    iconName: "queue"
                    text: "Add to queue"
                    enabled: root.playList.count > 0
                    onClicked: {
                        if (root.localCount > 0)
                            QueueViewModel.current.addSource({ kind: "artist", key: CatalogViewModel.currentKey });
                        else
                            QueueViewModel.addToQueue(root.onlineTracks.allIds());
                    }
                }
                TextButton {
                    visible: root.missingCount > 0
                    iconName: "download"
                    text: "Download missing (" + root.missingCount + ")"
                    onClicked: root.download(ArtistOnlineViewModel.missingIds())
                }
                TextButton {
                    visible: ArtistOnlineViewModel.channelUrl.length > 0
                    iconName: "globe"
                    text: "YouTube channel"
                    onClicked: OnlinePageViewModel.openLink(ArtistOnlineViewModel.channelUrl)
                }
                IconButton {
                    id: moreButton
                    implicitWidth: 30; implicitHeight: 30
                    iconName: "more"
                    iconSize: 16
                    onClicked: groupMenu.openAt(moreButton.mapToItem(null, 0, moreButton.height + 4),
                                                "artist", CatalogViewModel.currentKey, false)
                }
            }
        }
    }

    // Where the page takes its tracks from.
    headerActions: Flow {
        spacing: 8

        Hint {
            height: 26
            verticalAlignment: Text.AlignVCenter
            text: "Sources"
            font.pixelSize: Theme.typography.smallSize
        }
        Chip {
            iconName: "folder"
            text: "Local files"
            count: root.localCount
            selected: root.showLocal
            onClicked: root.showLocal = !root.showLocal
        }
        Chip {
            iconName: "globe"
            text: "YouTube Music"
            count: root.showOnline ? root.onlineTracks.count : "off"
            selected: root.showOnline
            onClicked: ArtistOnlineViewModel.enabled = !ArtistOnlineViewModel.enabled
        }
        Chip {
            visible: root.showOnline
            enabled: ArtistOnlineViewModel.state !== ArtistOnlineViewModel.Loading
            iconName: "sync"
            text: ArtistOnlineViewModel.state === ArtistOnlineViewModel.Loading ? "Looking…"
                : ArtistOnlineViewModel.state === ArtistOnlineViewModel.Failed ? "Failed, try again"
                : "Updated " + ArtistOnlineViewModel.updatedText
            onClicked: ArtistOnlineViewModel.refresh()
        }
    }

    tabsTrailing: currentTab === "online" || currentTab === "appears" ? listActionsRow : null

    Component {
        id: listActionsRow

        Row {
            id: listActions

            readonly property TrackListModel list: root.currentTab === "appears" ? ArtistOnlineViewModel.appearsOn : root.onlineTracks

            visible: list.count > 0
            spacing: 6

            Chip {
                iconName: "play"
                text: root.narrow ? "" : "Play all"
                Accessible.name: "Play all"
                onClicked: PlayerViewModel.play(listActions.list, 0)
            }
            Chip {
                iconName: "queue"
                text: root.narrow ? "" : "Add all to queue"
                Accessible.name: "Add all to queue"
                onClicked: QueueViewModel.addToQueue(listActions.list.allIds())
            }
        }
    }

    tabContent: Item {
        Loader {
            anchors.fill: parent
            sourceComponent: root.currentTab === "overview" ? overviewTab
                           : root.currentTab === "albums" ? albumsTab
                           : root.currentTab === "online" ? onlineTab : appearsTab
        }
    }

    Component {
        id: overviewTab

        ArtistOverview {
            tracks: root.model
            showLocal: root.showLocal
            showOnline: root.showOnline
            albums: root.shownAlbums
            onTabRequested: (tab) => root.currentTab = tab
            onAlbumClicked: (album) => root.openAlbum(album)
            onAlbumMenuRequested: (point, album) => root.openAlbumMenu(point, album)
        }
    }

    Component {
        id: albumsTab

        Flickable {
            id: albumsView
            clip: true
            contentHeight: albumFlow.implicitHeight + 24
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: AppScrollBar {}

            Flow {
                id: albumFlow
                y: 8
                width: albumsView.width - 14

                // As many columns of at least 168 px as fit, stretched to the full width.
                readonly property int columns: Math.max(1, Math.floor(width / 168))

                Repeater {
                    model: root.shownAlbums

                    AlbumCard {
                        id: card
                        required property var modelData

                        album: modelData
                        width: Math.floor(albumFlow.width / albumFlow.columns)
                        height: implicitHeight
                        onClicked: root.openAlbum(card.album)
                        onMenuRequested: (point) => root.openAlbumMenu(point, card.album)
                    }
                }
            }
        }
    }

    component OnlineList: Item {
        id: onlineList

        property TrackListModel list: null
        property bool showArtist: false
        readonly property bool failed: ArtistOnlineViewModel.state === ArtistOnlineViewModel.Failed

        ListView {
            id: listView
            anchors.fill: parent
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: AppScrollBar {}
            model: onlineList.list

            delegate: OnlineTrackRow {
                width: listView.width - 12
                albumColWidth: listView.width > 620 ? 220 : 0
                showArtist: onlineList.showArtist
                playing: PlayerViewModel.hasTrack && PlayerViewModel.trackId === trackId
                onPlayRequested: PlayerViewModel.play(onlineList.list, index)
                onMenuRequested: (point) => onlineMenu.openAt(point, trackId)
            }
        }

        Column {
            anchors.centerIn: parent
            visible: listView.count === 0
            spacing: 12

            Hint {
                width: Math.min(implicitWidth, onlineList.width - 40)
                anchors.horizontalCenter: parent.horizontalCenter
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: !root.showOnline ? "YouTube Music is off for artists"
                    : ArtistOnlineViewModel.state === ArtistOnlineViewModel.Loading ? "Looking on YouTube Music…"
                    : onlineList.failed ? ArtistOnlineViewModel.error
                    : "Nothing else found on YouTube Music"
            }
            TextButton {
                visible: !root.showOnline || onlineList.failed
                anchors.horizontalCenter: parent.horizontalCenter
                text: root.showOnline ? "Try again" : "Turn on"
                onClicked: {
                    if (root.showOnline)
                        ArtistOnlineViewModel.refresh();
                    else
                        ArtistOnlineViewModel.enabled = true;
                }
            }
        }
    }

    Component { id: onlineTab; OnlineList { list: root.onlineTracks } }
    Component { id: appearsTab; OnlineList { list: ArtistOnlineViewModel.appearsOn; showArtist: true } }
}
