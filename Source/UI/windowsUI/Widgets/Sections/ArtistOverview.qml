pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SoundLink 1.0

// Overview tab of an artist: the first tracks on disk, what only YouTube Music has, albums and other artists.
Flickable {
    id: root

    property TrackListModel tracks: null
    property bool showLocal: true
    property bool showOnline: true

    signal tabRequested(string tab)
    // Entries of ArtistOnlineViewModel.albums, already filtered by the sources shown.
    property var albums: []

    signal albumClicked(var album)
    signal albumMenuRequested(point scenePosition, var album)

    readonly property int localShown: showLocal && tracks !== null ? Math.min(5, tracks.count) : 0
    readonly property int onlineShown: showOnline ? Math.min(localShown > 0 ? 4 : 10, ArtistOnlineViewModel.tracks.count) : 0
    readonly property bool wide: width >= 860

    contentHeight: content.implicitHeight + 32
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: AppScrollBar {}

    component Heading: RowLayout {
        id: heading

        property string text: ""
        property string tab: ""

        Text {
            Layout.fillWidth: true
            text: heading.text
            color: Theme.palette.textPrimary
            font.family: Theme.typography.family
            font.pixelSize: 16
            font.weight: Font.Bold
        }
        Text {
            visible: heading.tab.length > 0
            text: "See all"
            color: seeAllHover.hovered ? Theme.palette.textPrimary : Theme.palette.textSecondary
            font.family: Theme.typography.family
            font.pixelSize: Theme.typography.smallSize

            HoverHandler { id: seeAllHover; cursorShape: Qt.PointingHandCursor }
            MouseArea { anchors.fill: parent; anchors.margins: -6; onClicked: root.tabRequested(heading.tab) }
        }
    }

    TrackMenu { id: trackMenu }

    GridLayout {
        id: content
        y: 8
        width: root.width - 14
        columns: root.wide ? 2 : 1
        columnSpacing: 32
        rowSpacing: 28

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            spacing: 6

            Heading {
                visible: root.localShown > 0
                Layout.fillWidth: true
                text: "Tracks"
                tab: "all"
            }

            ListView {
                id: localList
                visible: root.localShown > 0
                Layout.fillWidth: true
                Layout.preferredHeight: root.localShown * Theme.metrics.rowHeight
                clip: true
                interactive: false
                cacheBuffer: 0
                model: root.tracks

                delegate: TrackRow {
                    id: row
                    width: localList.width
                    playing: PlayerViewModel.hasTrack && PlayerViewModel.trackId === trackId
                    indexColWidth: 44
                    albumColWidth: localList.width > 620 ? 170 : 0
                    dateColWidth: 0
                    durationColWidth: 50
                    onDoubleClicked: PlayerViewModel.play(root.tracks, index)
                    onLikeClicked: LibraryViewModel.toggleLiked(trackId)
                    onMoreClicked: (anchor) => trackMenu.openFor(anchor, row)
                    onContextRequested: (scenePosition) => trackMenu.openAt(scenePosition, trackId)
                }
            }

            Heading {
                visible: root.onlineShown > 0
                Layout.fillWidth: true
                Layout.topMargin: root.localShown > 0 ? 16 : 0
                text: "Not in your library"
                tab: "online"
            }

            ListView {
                id: onlineList
                visible: root.onlineShown > 0
                Layout.fillWidth: true
                Layout.preferredHeight: root.onlineShown * Theme.metrics.rowHeight
                clip: true
                interactive: false
                cacheBuffer: 0
                model: ArtistOnlineViewModel.tracks

                delegate: OnlineTrackRow {
                    width: onlineList.width
                    indexColWidth: 44
                    albumColWidth: onlineList.width > 620 ? 170 : 0
                    actionsColWidth: 90
                    playing: PlayerViewModel.hasTrack && PlayerViewModel.trackId === trackId
                    onPlayRequested: PlayerViewModel.play(ArtistOnlineViewModel.tracks, index)
                    onMenuRequested: (point) => trackMenu.openAt(point, trackId)
                }
            }

            Text {
                readonly property bool loading: ArtistOnlineViewModel.state === ArtistOnlineViewModel.Loading
                readonly property bool nothing: root.localShown === 0 && root.onlineShown === 0

                visible: root.showOnline && loading || nothing
                Layout.fillWidth: true
                Layout.topMargin: 12
                wrapMode: Text.Wrap
                text: !root.showOnline ? "YouTube Music is off for artists: turn it on next to “Sources”."
                    : loading ? "Looking on YouTube Music…"
                    : ArtistOnlineViewModel.state === ArtistOnlineViewModel.Failed ? ArtistOnlineViewModel.error
                    : "YouTube Music has no songs of this author."
                      + (ArtistOnlineViewModel.channelUrl.length > 0 ? " Their videos are on the YouTube channel, see above." : "")
                color: Theme.palette.textTertiary
                font.family: Theme.typography.family
                font.pixelSize: Theme.typography.smallSize
            }
        }

        ColumnLayout {
            Layout.alignment: Qt.AlignTop
            Layout.fillWidth: !root.wide
            Layout.preferredWidth: root.wide ? 300 : -1
            Layout.maximumWidth: root.wide ? 300 : Number.POSITIVE_INFINITY
            spacing: 8

            Heading {
                visible: root.albums.length > 0
                Layout.fillWidth: true
                text: "Albums"
                tab: "albums"
            }

            Grid {
                id: albumGrid
                Layout.fillWidth: true
                columns: root.wide ? 2 : 4

                Repeater {
                    model: root.albums.slice(0, root.wide ? 6 : 4)

                    AlbumCard {
                        id: card
                        required property var modelData

                        album: modelData
                        width: Math.floor(albumGrid.width / albumGrid.columns)
                        height: implicitHeight
                        onClicked: root.albumClicked(card.album)
                        onMenuRequested: (point) => root.albumMenuRequested(point, card.album)
                    }
                }
            }

            Heading {
                Layout.fillWidth: true
                Layout.topMargin: 12
                visible: others.count > 1
                text: "Also in your library"
            }

            // A short still list: only the rows in view ask for their pictures.
            ListView {
                id: others
                visible: count > 1
                Layout.fillWidth: true
                Layout.preferredHeight: 5 * 48
                clip: true
                interactive: false
                cacheBuffer: 0
                model: CatalogViewModel.artists

                delegate: Rectangle {
                    id: other

                    required property string key
                    required property string name
                    required property string subtitle
                    required property url imageUrl
                    required property string initials
                    required property color tint

                    visible: key !== Navigation.collectionKey
                    width: others.width
                    height: visible ? 48 : 0
                    radius: Theme.metrics.radiusMd
                    color: otherHover.hovered ? Theme.palette.hoverOverlay : "transparent"

                    CatalogArt {
                        id: otherArt
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        width: 34; height: 34
                        round: true
                        source: other.imageUrl
                        initials: other.initials
                        tint: other.tint
                    }
                    Column {
                        anchors.left: otherArt.right
                        anchors.leftMargin: 12
                        anchors.right: parent.right
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter

                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: other.name
                            color: Theme.palette.textPrimary
                            font.family: Theme.typography.family
                            font.pixelSize: Theme.typography.bodySize
                        }
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: other.subtitle
                            color: Theme.palette.textSecondary
                            font.family: Theme.typography.family
                            font.pixelSize: Theme.typography.tinySize
                        }
                    }

                    HoverHandler { id: otherHover; cursorShape: Qt.PointingHandCursor }
                    MouseArea { anchors.fill: parent; onClicked: CatalogViewModel.open("artist", other.key) }
                }
            }
        }
    }
}
