pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SoundLink 1.0

// The queue as a temporary playlist: what plays, tracks added by hand, the rest, and the panel it is built with.
// draft: the queue being put together while the current one plays.
Item {
    id: root

    property bool draft: false
    readonly property QueueModel queue: draft ? QueueViewModel.draft : QueueViewModel.current

    readonly property bool wide: width >= 860
    property bool builderOpen: false
    readonly property bool builderShown: wide || builderOpen
    readonly property bool empty: queue.count === 0

    function rename() {
        nameDialog.ask("Rename queue", queue.name, (name) => queue.name = name.trim());
    }

    function saveAsPlaylist() {
        nameDialog.ask("Save as playlist", queue.name, (name) => {
            queue.saveAsPlaylist(name.trim());
            notice.show("Saved as “" + name.trim() + "”");
        });
    }

    function startDraft() {
        QueueViewModel.playDraft();
        Navigation.navigate(Navigation.Queue);
    }

    function openRowMenu(point, list, index) {
        const inRows = list === queue.rows;
        const row = list.get(index);
        const id = row.trackId;
        rowMenu.openAt(point, [
            draft ? null : { text: "Jump to this track", icon: "play", action: () => queue.jumpTo(id) },
            inRows ? { text: "Play next", icon: "queue", action: () => queue.playNext(id) } : null,
            inRows && index > 0 ? { text: "Move to the top", icon: "chevron-up", action: () => queue.moveRow(index, 0) } : null,
            inRows && index < list.count - 1
                ? { text: "Move to the end", icon: "chevron-down", action: () => queue.moveRow(index, list.count - 1) } : null,
            { separator: true },
            CatalogViewModel.hasOfTrack("artist", id)
                ? { text: "More by " + row.artist, icon: "artist", action: () => queue.addArtistOf(id) } : null,
            { text: "Track menu…", icon: "more", action: () => trackMenu.openAt(point, id) },
            { separator: true },
            { text: "Remove from queue", icon: "close", action: () => queue.removeTrack(id) }
        ]);
    }

    function openQueueMenu(point) {
        rowMenu.openAt(point, [
            { text: "Rename…", icon: "pencil", action: () => rename() },
            draft ? { text: "Save as playlist…", icon: "save", action: () => saveAsPlaylist() } : null,
            { separator: true },
            { text: "Clear queue", icon: "trash", action: () => queue.clear() }
        ]);
    }

    component Hint: Text {
        color: Theme.palette.textSecondary
        font.family: Theme.typography.family
        font.pixelSize: Theme.typography.smallSize
    }

    component SectionHeading: Item {
        id: heading

        property string text: ""
        property string detail: ""
        signal clearClicked

        width: parent.width
        height: 34

        Text {
            id: headingText
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            text: heading.text
            color: Theme.palette.textPrimary
            font.family: Theme.typography.family
            font.pixelSize: Theme.typography.sectionSize
            font.weight: Font.DemiBold
        }
        Hint {
            anchors.left: headingText.right
            anchors.leftMargin: 10
            anchors.right: clearText.left
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            elide: Text.ElideRight
            text: heading.detail
        }
        Hint {
            id: clearText
            anchors.right: parent.right
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            text: "Clear"
            color: clearHover.hovered ? Theme.palette.textPrimary : Theme.palette.textSecondary

            HoverHandler { id: clearHover; cursorShape: Qt.PointingHandCursor }
            MouseArea { anchors.fill: parent; anchors.margins: -6; onClicked: heading.clearClicked() }
        }
    }

    TextPromptDialog { id: nameDialog; placeholder: "Name" }
    AddToQueueDialog { id: addDialog }
    ContextMenu { id: rowMenu }
    TrackMenu { id: trackMenu }

    ListView {
        id: list
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: root.wide ? builder.left : parent.right
        anchors.leftMargin: 32
        anchors.rightMargin: root.wide ? 12 : 20
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: AppScrollBar {}
        model: root.queue.rows

        // Drag state: the row taken, the gap it would go to (0..count) and the pointer for auto-scroll.
        property int dragFrom: -1
        property int dropIndex: -1
        property real dragY: 0

        // The header sits above y 0 of contentItem, so the rows start at 0.
        function updateDrop(scenePosition) {
            dragY = list.mapFromItem(null, scenePosition.x, scenePosition.y).y;
            const y = list.contentItem.mapFromItem(null, scenePosition.x, scenePosition.y).y;
            dropIndex = Math.max(0, Math.min(count, Math.round(y / Theme.metrics.rowHeight)));
        }

        function finishDrag() {
            const from = dragFrom;
            const to = dropIndex > from ? dropIndex - 1 : dropIndex;
            dragFrom = -1;
            dropIndex = -1;
            if (from >= 0 && to >= 0 && to !== from)
                root.queue.moveRow(from, to);
        }

        // Near the edges the list scrolls by itself while dragging.
        Timer {
            interval: 16
            repeat: true
            running: list.dragFrom >= 0
            onTriggered: {
                const edge = 48;
                const step = list.dragY < edge ? -(edge - list.dragY) / 3
                           : list.dragY > list.height - edge ? (list.dragY - list.height + edge) / 3 : 0;
                if (step === 0)
                    return;
                const maxY = Math.max(0, list.contentHeight - list.height) + list.originY;
                list.contentY = Math.max(list.originY, Math.min(maxY, list.contentY + step));
            }
        }

        // Where the dragged row would land.
        Rectangle {
            parent: list.contentItem
            visible: list.dragFrom >= 0 && list.dropIndex >= 0
            y: list.dropIndex * Theme.metrics.rowHeight - 1
            z: 10
            width: list.width
            height: 2
            radius: 1
            color: Theme.palette.accent
        }

        delegate: QueueRow {
            required property int trackId

            width: list.width - 12
            dragging: list.dragFrom === index
            onActivated: root.queue.jumpTo(trackId)
            onRemoveClicked: root.queue.removeTrack(trackId)
            onMenuRequested: (point) => root.openRowMenu(point, root.queue.rows, index)
            onDragStarted: {
                list.dropIndex = index;
                list.dragFrom = index;
            }
            onDragMoved: (point) => list.updateDrop(point)
            onDragEnded: list.finishDrag()
        }

        // The header grows and shrinks with Play next; a list at the top stays there.
        property bool atTop: true
        onMovementEnded: atTop = atYBeginning

        header: Column {
            width: list.width - 12
            topPadding: 32
            bottomPadding: 2
            spacing: 14
            onHeightChanged: if (list.atTop) Qt.callLater(list.positionViewAtBeginning)

            Column {
                width: parent.width
                spacing: 4

                Hint { text: root.draft ? "New queue · plays when you press Play" : "Queue · temporary mix" }

                Item {
                    width: parent.width
                    height: nameText.implicitHeight

                    Text {
                        id: nameText
                        width: Math.min(implicitWidth, parent.width - 40)
                        elide: Text.ElideRight
                        text: root.queue.name.length > 0 ? root.queue.name : root.draft ? "New queue" : "Untitled mix"
                        color: Theme.palette.textPrimary
                        font.family: Theme.typography.family
                        font.pixelSize: Theme.typography.titleSize
                        font.weight: Theme.typography.weightTitle
                    }
                    IconButton {
                        anchors.left: nameText.right
                        anchors.leftMargin: 8
                        anchors.verticalCenter: nameText.verticalCenter
                        implicitWidth: 28; implicitHeight: 28
                        iconName: "pencil"
                        iconSize: 14
                        onClicked: root.rename()
                    }
                }

                Hint {
                    width: parent.width
                    elide: Text.ElideRight
                    text: root.queue.summary
                    font.pixelSize: Theme.typography.bodySize
                }
            }

            Flow {
                width: parent.width
                spacing: 8

                TextButton {
                    visible: root.draft
                    primary: true
                    enabled: !root.empty
                    iconName: "play"
                    text: "Play now"
                    onClicked: root.startDraft()
                }
                TextButton {
                    enabled: root.queue.rows.count > 1
                    iconName: "shuffle"
                    text: root.draft ? "Shuffle" : "Shuffle rest"
                    onClicked: root.queue.shuffleRest()
                }
                TextButton {
                    visible: !root.draft
                    enabled: !root.empty
                    iconName: "save"
                    text: "Save as playlist"
                    onClicked: root.saveAsPlaylist()
                }
                TextButton {
                    visible: !root.wide
                    iconName: "funnel"
                    text: "Sources and mixing"
                    onClicked: root.builderOpen = true
                }
                IconButton {
                    id: moreButton
                    implicitWidth: 30; implicitHeight: 30
                    iconName: "more"
                    iconSize: 16
                    onClicked: root.openQueueMenu(moreButton.mapToItem(null, 0, moreButton.height + 4))
                }
            }

            // Add bar
            Rectangle {
                width: parent.width
                height: addFlow.implicitHeight + 16
                radius: Theme.metrics.radiusLg
                color: Theme.palette.sideBar
                border.width: 1
                border.color: Theme.palette.border

                Flow {
                    id: addFlow
                    x: 8
                    y: 8
                    width: parent.width - 16
                    spacing: 6

                    readonly property real buttonsWidth: playlistsButton.width + tagsButton.width + tracksButton.width + 3 * spacing

                    InputField {
                        id: addField
                        width: addFlow.width - addFlow.buttonsWidth >= 200 ? addFlow.width - addFlow.buttonsWidth : addFlow.width
                        placeholder: "Add anything: title, pl: playlist, #tag, @artist"
                        onTextEdited: suggestions.refresh()
                        onAccepted: suggestions.take(0)

                        Popup {
                            id: suggestions

                            property var items: []

                            function refresh() {
                                items = QueueViewModel.suggestions(addField.text);
                                if (items.length > 0)
                                    open();
                                else
                                    close();
                            }

                            function take(index) {
                                items = QueueViewModel.suggestions(addField.text);
                                if (index >= items.length)
                                    return;
                                const item = items[index];
                                addField.text = "";
                                close();
                                // A source joins as the mixing says, a track found by its title plays next.
                                if (item.source)
                                    root.queue.addSource(item.source);
                                else
                                    root.queue.add([item.trackId], "next");
                            }

                            y: addField.height + 4
                            width: addField.width
                            padding: 4
                            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

                            background: Rectangle {
                                color: Theme.palette.fieldBg
                                radius: Theme.metrics.radiusLg
                                border.width: 1
                                border.color: Theme.palette.borderStrong
                            }

                            contentItem: Column {
                                Repeater {
                                    model: suggestions.items

                                    Rectangle {
                                        id: suggestion

                                        required property int index
                                        required property var modelData

                                        width: parent.width
                                        height: 32
                                        radius: Theme.metrics.radiusMd
                                        color: suggestionHover.hovered || index === 0 ? Theme.palette.hoverOverlay : "transparent"

                                        AppIcon {
                                            id: suggestionIcon
                                            anchors.left: parent.left
                                            anchors.leftMargin: 8
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: 14; height: 14
                                            name: suggestion.modelData.icon
                                            color: Theme.palette.iconDefault
                                        }
                                        Hint {
                                            anchors.left: suggestionIcon.right
                                            anchors.leftMargin: 10
                                            anchors.right: suggestionDetail.left
                                            anchors.rightMargin: 10
                                            anchors.verticalCenter: parent.verticalCenter
                                            elide: Text.ElideRight
                                            text: suggestion.modelData.text
                                            color: Theme.palette.textPrimary
                                        }
                                        Hint {
                                            id: suggestionDetail
                                            anchors.right: parent.right
                                            anchors.rightMargin: 8
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: suggestion.modelData.detail
                                        }

                                        HoverHandler { id: suggestionHover; cursorShape: Qt.PointingHandCursor }
                                        MouseArea { anchors.fill: parent; onClicked: suggestions.take(suggestion.index) }
                                    }
                                }
                            }
                        }
                    }
                    TextButton {
                        id: playlistsButton
                        iconName: "list"
                        text: "Playlists"
                        onClicked: addDialog.openFor(root.queue, "playlists")
                    }
                    TextButton {
                        id: tagsButton
                        iconName: "tag"
                        text: "Tags"
                        onClicked: addDialog.openFor(root.queue, "tags")
                    }
                    TextButton {
                        id: tracksButton
                        iconName: "check"
                        text: "Pick tracks"
                        onClicked: addDialog.openFor(root.queue, "tracks")
                    }
                }
            }

            // Now playing
            Rectangle {
                visible: !root.draft && PlayerViewModel.hasTrack
                width: parent.width
                height: 72
                radius: Theme.metrics.radiusLg
                color: Theme.palette.fieldBg

                AlbumArt {
                    id: currentArt
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    width: 52; height: 52
                    tint: PlayerViewModel.artTint
                    source: PlayerViewModel.artUrl
                }
                Column {
                    anchors.left: currentArt.right
                    anchors.leftMargin: 14
                    anchors.right: currentTime.left
                    anchors.rightMargin: 14
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 1

                    Hint {
                        text: PlayerViewModel.playing ? "Now playing" : "Paused"
                        font.pixelSize: Theme.typography.tinySize
                    }
                    Text {
                        width: parent.width
                        elide: Text.ElideRight
                        text: PlayerViewModel.title
                        color: Theme.palette.textPrimary
                        font.family: Theme.typography.family
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                    }
                    Hint {
                        width: parent.width
                        elide: Text.ElideRight
                        text: PlayerViewModel.artist
                    }
                }
                Hint {
                    id: currentTime
                    anchors.right: currentButton.left
                    anchors.rightMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                    text: PlayerViewModel.elapsedText + " / " + PlayerViewModel.totalText
                }
                IconButton {
                    id: currentButton
                    anchors.right: parent.right
                    anchors.rightMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: PlayerViewModel.playing ? "pause" : "play"
                    onClicked: PlayerViewModel.togglePlay()
                }
            }

            Column {
                visible: root.queue.next.count > 0
                width: parent.width

                SectionHeading {
                    text: "Play next"
                    detail: "Added by hand, not reshuffled"
                    onClearClicked: root.queue.clearNext()
                }
                Repeater {
                    model: root.queue.next

                    QueueRow {
                        required property int trackId

                        width: parent.width
                        pinned: true
                        onActivated: root.queue.jumpTo(trackId)
                        onRemoveClicked: root.queue.removeTrack(trackId)
                        onMenuRequested: (point) => root.openRowMenu(point, root.queue.next, index)
                    }
                }
            }

            SectionHeading {
                visible: root.queue.rows.count > 0
                text: root.draft ? "Tracks" : "Up next"
                detail: "Drag to reorder"
                onClearClicked: root.queue.clearRows()
            }

            Column {
                visible: root.empty
                width: parent.width
                topPadding: 40
                spacing: 16

                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.draft ? "Start a queue from" : "Nothing is queued. Add from"
                    color: Theme.palette.textPrimary
                    font.family: Theme.typography.family
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 8

                    Repeater {
                        model: addDialog.tabs

                        TextButton {
                            required property var modelData

                            iconName: modelData.icon
                            text: modelData.title
                            onClicked: addDialog.openFor(root.queue, modelData.id)
                        }
                    }
                }
                Hint {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: root.draft ? "The current queue keeps playing until you press Play now." : ""
                }
            }
        }

        footer: Item {
            width: list.width - 12
            height: 96

            Flow {
                visible: !root.empty
                x: 10
                y: 20
                width: parent.width - 20
                spacing: 8

                Hint {
                    height: 26
                    verticalAlignment: Text.AlignVCenter
                    text: "When the queue ends"
                }
                Repeater {
                    model: [
                        { id: "refill", title: "Keep adding from sources" },
                        { id: "stop", title: "Stop" },
                        { id: "repeat", title: "Repeat queue" }
                    ]

                    Chip {
                        required property var modelData

                        text: modelData.title
                        selected: root.queue.atEnd === modelData.id
                        onClicked: root.queue.atEnd = modelData.id
                    }
                }
            }
        }
    }

    // Narrow window: the panel lies over the list, a click beside it closes it.
    MouseArea {
        anchors.fill: parent
        visible: !root.wide && root.builderOpen
        hoverEnabled: true
        onClicked: root.builderOpen = false
        onWheel: (wheel) => wheel.accepted = true

        Rectangle { anchors.fill: parent; color: Qt.rgba(0, 0, 0, 0.55) }
    }

    QueueBuilderPanel {
        id: builder
        visible: root.builderShown
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: Math.min(320, parent.width)
        queue: root.queue
        onAddSourceClicked: addDialog.openFor(root.queue, "playlists")

        // Keeps clicks from reaching the list below.
        MouseArea { anchors.fill: parent; z: -1 }
    }

    // A short message at the bottom.
    Rectangle {
        id: notice

        function show(text) {
            noticeText.text = text;
            opacity = 1;
            noticeTimer.restart();
        }

        anchors.horizontalCenter: list.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 20
        width: noticeText.implicitWidth + 28
        height: 34
        radius: 17
        opacity: 0
        visible: opacity > 0
        color: Theme.palette.pillSelected
        border.width: 1
        border.color: Theme.palette.borderStrong

        Behavior on opacity { NumberAnimation { duration: Theme.motion.durationNormal } }

        Hint {
            id: noticeText
            anchors.centerIn: parent
            color: Theme.palette.textPrimary
        }
        Timer { id: noticeTimer; interval: 2600; onTriggered: notice.opacity = 0 }
    }
}
