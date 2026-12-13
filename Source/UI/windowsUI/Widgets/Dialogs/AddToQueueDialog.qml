pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SoundLink 1.0

// Fills a queue from playlists, tags, artists or picked tracks: openFor(queue, tab).
Popup {
    id: root

    property QueueModel queue: null
    // "playlists", "tags", "artists" or "tracks".
    property string tab: "playlists"

    // Playlists or artists to choose from: maps with key, name and count.
    property var choices: []
    property string playlist: ""
    property string artist: ""
    property var includedTags: []
    property var excludedTags: []
    property bool matchAll: false
    property bool keepSource: true

    // Ids of the previewed tracks, and the ticked ones in the order they were ticked.
    property var candidates: []
    property var picked: []
    readonly property var pickedSet: new Set(picked)

    readonly property var tabs: [
        { id: "playlists", title: "Playlists", icon: "list" },
        { id: "tags", title: "Tags", icon: "tag" },
        { id: "artists", title: "Artists", icon: "artist" },
        { id: "tracks", title: "Pick tracks", icon: "check" }
    ]

    function openFor(target, initialTab) {
        queue = target;
        playlist = "";
        artist = "";
        includedTags = [];
        excludedTags = [];
        showTab(initialTab);
        open();
    }

    function showTab(id) {
        tab = id;
        filter.text = "";
        loadChoices();
        pickAll();
    }

    // The first playlist or artist is chosen until another one is.
    function loadChoices() {
        choices = tab === "playlists" ? QueueViewModel.playlists() : tab === "artists" ? QueueViewModel.artists(filter.text.trim(), 60) : [];
        if (choices.length === 0)
            return;
        if (tab === "playlists" && playlist === "")
            playlist = choices[0].key;
        else if (tab === "artists" && artist === "")
            artist = choices[0].key;
    }

    // What is shown, as QueueViewModel.findTracks() takes it.
    function shown() {
        if (tab === "playlists")
            return { kind: "playlist", key: playlist };
        if (tab === "artists")
            return { kind: "artist", key: artist };
        if (tab === "tags")
            return { kind: "tags", tags: includedTags, without: excludedTags, matchAll: matchAll };
        return { kind: "tracks", text: filter.text };
    }

    function refresh() {
        QueueViewModel.findTracks(shown());
        candidates = QueueViewModel.found.allIds();
    }

    // Everything that is not queued yet; picking by hand starts from nothing.
    function pickAll() {
        refresh();
        picked = tab === "tracks" ? [] : queue.missing(candidates);
    }

    function togglePicked(id) {
        picked = pickedSet.has(id) ? picked.filter((item) => item !== id) : picked.concat([id]);
    }

    function toggled(list, tag) {
        return list.indexOf(tag) >= 0 ? list.filter((item) => item !== tag) : list.concat([tag]);
    }

    function toggleIncluded(tag) {
        includedTags = toggled(includedTags, tag);
        excludedTags = excludedTags.filter((item) => item !== tag);
        pickAll();
    }

    function toggleExcluded(tag) {
        excludedTags = toggled(excludedTags, tag);
        includedTags = includedTags.filter((item) => item !== tag);
        pickAll();
    }

    function commit(where) {
        if (tab === "tracks")
            queue.add(picked, where);
        else {
            const ordered = candidates.filter((id) => pickedSet.has(id));
            if (keepSource)
                queue.addFrom(shown(), ordered, where);
            else
                queue.add(ordered, where);
        }
        close();
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(720, parent.width - 40)
    height: Math.min(640, parent.height - 40)
    padding: 20
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }

    background: Rectangle {
        color: Theme.palette.content
        radius: Theme.metrics.radiusXl
        border.width: 1
        border.color: Theme.palette.borderStrong
    }

    component Hint: Text {
        color: Theme.palette.textSecondary
        font.family: Theme.typography.family
        font.pixelSize: Theme.typography.smallSize
    }

    contentItem: ColumnLayout {
        spacing: 12

        RowLayout {
            Layout.fillWidth: true

            Text {
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: root.queue && root.queue.draft ? "Add to new queue" : "Add to queue"
                color: Theme.palette.textPrimary
                font.family: Theme.typography.family
                font.pixelSize: 17
                font.weight: Font.Bold
            }
            IconButton {
                iconName: "close"
                iconSize: 14
                onClicked: root.close()
            }
        }

        Row {
            spacing: 4

            Repeater {
                model: root.tabs

                TabPill {
                    required property var modelData

                    text: modelData.title
                    selected: root.tab === modelData.id
                    onClicked: root.showTab(modelData.id)
                }
            }
        }

        InputField {
            id: filter
            visible: root.tab === "tracks" || root.tab === "artists"
            Layout.fillWidth: true
            placeholder: root.tab === "artists" ? "Find an artist" : "Filter by title or artist"
            onTextEdited: root.tab === "artists" ? root.loadChoices() : root.refresh()
        }

        Flickable {
            visible: root.choices.length > 0
            Layout.fillWidth: true
            implicitHeight: Math.min(104, choiceFlow.implicitHeight)
            contentHeight: choiceFlow.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: AppScrollBar {}

            Flow {
                id: choiceFlow
                width: parent.width - 12
                spacing: 6

                Repeater {
                    model: root.choices

                    Chip {
                        required property var modelData

                        readonly property bool ofPlaylists: root.tab === "playlists"

                        iconName: ofPlaylists ? "list" : "artist"
                        text: modelData.name
                        count: modelData.count
                        selected: modelData.key === (ofPlaylists ? root.playlist : root.artist)
                        onClicked: {
                            if (ofPlaylists)
                                root.playlist = modelData.key;
                            else
                                root.artist = modelData.key;
                            root.pickAll();
                        }
                    }
                }
            }
        }

        ColumnLayout {
            visible: root.tab === "tags"
            Layout.fillWidth: true
            spacing: 8

            RowLayout {
                spacing: 6

                Hint { text: "Tracks with" }
                Chip {
                    text: "any"
                    selected: !root.matchAll
                    onClicked: { root.matchAll = false; root.pickAll(); }
                }
                Chip {
                    text: "all"
                    selected: root.matchAll
                    onClicked: { root.matchAll = true; root.pickAll(); }
                }
                Hint { text: "of these tags" }
            }
            Flow {
                Layout.fillWidth: true
                spacing: 6

                Repeater {
                    model: QueueViewModel.tags

                    Chip {
                        required property var modelData

                        text: "#" + modelData.name
                        count: modelData.count
                        selected: root.includedTags.indexOf(modelData.name) >= 0
                        onClicked: root.toggleIncluded(modelData.name)
                    }
                }
            }
            Hint {
                visible: QueueViewModel.tags.length === 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: "No track has a tag yet. Add tags in Properties… of a track."
            }
            Hint { text: "But not"; visible: QueueViewModel.tags.length > 0 }
            Flow {
                Layout.fillWidth: true
                spacing: 6

                Repeater {
                    model: QueueViewModel.tags

                    Chip {
                        required property var modelData

                        readonly property bool excluded: root.excludedTags.indexOf(modelData.name) >= 0

                        text: "#" + modelData.name
                        iconName: excluded ? "ban" : ""
                        danger: excluded
                        onClicked: root.toggleExcluded(modelData.name)
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Hint {
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: root.candidates.length + (root.candidates.length === 1 ? " track · " : " tracks · ") + root.picked.length + " selected"
            }
            Chip {
                text: "Take all"
                onClicked: root.picked = root.queue.missing(root.candidates)
            }
            Chip {
                text: "10 random"
                onClicked: root.picked = QueueViewModel.pickRandom(root.queue.missing(root.candidates), 10)
            }
            Chip {
                text: "None"
                onClicked: root.picked = []
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.metrics.radiusLg
            color: Theme.palette.sideBar
            border.width: 1
            border.color: Theme.palette.border

            EmptyState {
                anchors.fill: parent
                visible: root.candidates.length === 0
                iconName: root.tab === "tags" ? "tag" : "search"
                title: root.tab === "tags" && root.includedTags.length === 0 ? "Choose a tag" : "Nothing found"
            }

            ListView {
                id: preview
                anchors.fill: parent
                anchors.margins: 6
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: AppScrollBar {}
                model: QueueViewModel.found

                delegate: Rectangle {
                    id: line

                    required property int trackId
                    required property string title
                    required property string artist
                    required property string durationText
                    required property color tint
                    required property string artUrl
                    required property string tagsText

                    readonly property bool queued: {
                        if (root.queue === null)
                            return false;
                        root.queue.revision;
                        return root.queue.contains(trackId);
                    }

                    width: preview.width - 12
                    height: 44
                    radius: Theme.metrics.radiusMd
                    color: lineHover.hovered && !queued ? Theme.palette.hoverOverlay : "transparent"
                    opacity: queued ? 0.45 : 1

                    CheckMark {
                        id: mark
                        anchors.left: parent.left
                        anchors.leftMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        checked: line.queued || root.pickedSet.has(line.trackId)
                    }
                    AlbumArt {
                        id: art
                        anchors.left: mark.right
                        anchors.leftMargin: 12
                        anchors.verticalCenter: parent.verticalCenter
                        width: 30; height: 30
                        tint: line.tint
                        source: line.artUrl
                    }
                    Column {
                        anchors.left: art.right
                        anchors.leftMargin: 10
                        anchors.right: tagsText.left
                        anchors.rightMargin: 12
                        anchors.verticalCenter: parent.verticalCenter

                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: line.title
                            color: Theme.palette.textPrimary
                            font.family: Theme.typography.family
                            font.pixelSize: Theme.typography.bodySize
                        }
                        Hint {
                            width: parent.width
                            elide: Text.ElideRight
                            text: line.artist
                            font.pixelSize: Theme.typography.tinySize
                        }
                    }
                    Hint {
                        id: tagsText
                        width: 170
                        anchors.right: durationText.left
                        anchors.rightMargin: 12
                        anchors.verticalCenter: parent.verticalCenter
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideRight
                        text: line.queued ? "Already in the queue" : line.tagsText
                        color: Theme.palette.textTertiary
                    }
                    Hint {
                        id: durationText
                        width: 36
                        anchors.right: parent.right
                        anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        horizontalAlignment: Text.AlignRight
                        text: line.durationText
                    }

                    HoverHandler { id: lineHover }
                    MouseArea {
                        anchors.fill: parent
                        enabled: !line.queued
                        onClicked: root.togglePicked(line.trackId)
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Item {
                Layout.fillWidth: true
                implicitHeight: 30

                Row {
                    visible: root.tab !== "tracks"
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8

                    CheckMark {
                        anchors.verticalCenter: parent.verticalCenter
                        checked: root.keepSource
                    }
                    Hint { text: "Keep as a source" }
                }
                MouseArea {
                    enabled: root.tab !== "tracks"
                    width: 140
                    height: parent.height
                    onClicked: root.keepSource = !root.keepSource
                }
            }
            TextButton {
                enabled: root.picked.length > 0
                text: "Play next"
                onClicked: root.commit("next")
            }
            TextButton {
                enabled: root.picked.length > 0
                iconName: "shuffle"
                text: "Shuffle in"
                onClicked: root.commit("shuffle")
            }
            TextButton {
                primary: true
                enabled: root.picked.length > 0
                text: "Add " + root.picked.length + " to end"
                onClicked: root.commit("end")
            }
        }
    }
}
