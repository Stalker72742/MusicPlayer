pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import SoundLink 1.0

// Right side of the queue screen: what the queue is built from and how it is mixed.
Rectangle {
    id: root

    required property QueueModel queue

    signal addSourceClicked

    readonly property var orders: [
        { id: "interleave", title: "Interleave" },
        { id: "inTurn", title: "In turn" },
        { id: "shuffle", title: "Shuffle" }
    ]

    function kindIcon(kind) {
        return kind === "tags" ? "tag" : kind === "artist" ? "artist" : kind === "exclude" ? "ban" : "list";
    }

    // Entries of a menu setting one of the mixing options; the current value is checked.
    function choices(values, current, textOf, apply) {
        return values.map((value) => ({ text: textOf(value), icon: value === current ? "check" : "", action: () => apply(value) }));
    }

    function gapText(tracks) { return tracks === 0 ? "Off" : tracks + " tracks"; }
    function playedText(hours) { return hours === 0 ? "Off" : hours + " h"; }
    function stopText(tracks) { return tracks === 0 ? "Off" : tracks === 1 ? "This track" : tracks + " tracks"; }

    color: Theme.palette.sideBar

    Rectangle {
        width: 1
        height: parent.height
        color: Theme.palette.border
    }

    ContextMenu { id: menu }
    TextPromptDialog { id: recipeDialog; placeholder: "Recipe name" }

    component Heading: Text {
        color: Theme.palette.textPrimary
        font.family: Theme.typography.family
        font.pixelSize: Theme.typography.sectionSize
        font.weight: Font.DemiBold
    }

    component Hint: Text {
        color: Theme.palette.textSecondary
        font.family: Theme.typography.family
        font.pixelSize: Theme.typography.smallSize
    }

    component OptionRow: Item {
        property alias label: optionLabel.text
        default property alias control: controlCell.data

        width: parent.width
        height: 30

        Hint {
            id: optionLabel
            anchors.left: parent.left
            anchors.right: controlCell.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            elide: Text.ElideRight
        }
        Item {
            id: controlCell
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: childrenRect.width
            height: childrenRect.height
        }
    }

    Flickable {
        id: scroller
        anchors.fill: parent
        anchors.leftMargin: 20
        anchors.rightMargin: 6
        contentHeight: content.implicitHeight + 40
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: AppScrollBar {}

        Column {
            id: content
            y: 24
            width: scroller.width - 14
            spacing: 8

            Heading { text: "Built from" }

            Hint {
                visible: root.queue.sources.count === 0
                width: parent.width
                wrapMode: Text.WordWrap
                text: "Playlists, tags and artists added here stay linked to their tracks and can be taken out again."
            }

            Repeater {
                model: root.queue.sources

                Rectangle {
                    id: card

                    required property int sourceId
                    required property string kind
                    required property string name
                    required property string detail
                    required property color tint
                    required property int total
                    required property int inQueue

                    readonly property bool excluding: kind === "exclude"

                    width: content.width
                    height: 50
                    radius: Theme.metrics.radiusMd
                    color: cardHover.hovered ? Theme.palette.pillSelected : Theme.palette.fieldBg

                    Rectangle {
                        id: stripe
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        width: 3
                        height: 28
                        radius: 1.5
                        color: card.tint
                    }
                    AppIcon {
                        id: kindMark
                        anchors.left: stripe.right
                        anchors.leftMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        width: 15; height: 15
                        name: root.kindIcon(card.kind)
                        color: Theme.palette.iconDefault
                    }
                    Column {
                        anchors.left: kindMark.right
                        anchors.leftMargin: 10
                        anchors.right: countText.left
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter

                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: card.name
                            color: Theme.palette.textPrimary
                            font.family: Theme.typography.family
                            font.pixelSize: Theme.typography.bodySize
                        }
                        Hint {
                            width: parent.width
                            elide: Text.ElideRight
                            text: card.detail
                            font.pixelSize: Theme.typography.tinySize
                        }
                    }
                    Hint {
                        id: countText
                        anchors.right: removeButton.left
                        anchors.rightMargin: 4
                        anchors.verticalCenter: parent.verticalCenter
                        text: card.excluding ? "−" + card.total : card.inQueue + " of " + card.total
                    }
                    IconButton {
                        id: removeButton
                        anchors.right: parent.right
                        anchors.rightMargin: 6
                        anchors.verticalCenter: parent.verticalCenter
                        implicitWidth: 26; implicitHeight: 26
                        iconName: "close"
                        iconSize: 13
                        onClicked: root.queue.removeSource(card.sourceId)
                    }

                    HoverHandler { id: cardHover }
                }
            }

            Row {
                spacing: 8

                TextButton {
                    iconName: "plus"
                    text: "Add source"
                    onClicked: root.addSourceClicked()
                }
                TextButton {
                    id: excludeButton
                    enabled: QueueViewModel.tags.length > 0
                    iconName: "ban"
                    text: "Exclude…"
                    onClicked: menu.openAt(excludeButton.mapToItem(null, 0, excludeButton.height + 4),
                        QueueViewModel.tags.map((tag) => ({ text: "#" + tag.name, icon: "tag", action: () => root.queue.exclude(tag.name) })))
                }
            }

            Item { width: 1; height: 8 }

            Heading { text: "Mixing" }

            Row {
                spacing: 2

                Repeater {
                    model: root.orders

                    TabPill {
                        required property var modelData

                        text: modelData.title
                        selected: root.queue.order === modelData.id
                        onClicked: root.queue.order = modelData.id
                    }
                }
            }

            OptionRow {
                label: "Same artist not closer than"

                Chip {
                    id: gapChip
                    text: root.gapText(root.queue.artistGap)
                    onClicked: menu.openAt(gapChip.mapToItem(null, 0, gapChip.height + 4),
                        root.choices([0, 2, 3, 5, 8], root.queue.artistGap, root.gapText, (value) => root.queue.artistGap = value))
                }
            }
            OptionRow {
                label: "Skip played in the last"

                Chip {
                    id: playedChip
                    text: root.playedText(root.queue.skipPlayedHours)
                    onClicked: menu.openAt(playedChip.mapToItem(null, 0, playedChip.height + 4),
                        root.choices([0, 1, 2, 6, 24], root.queue.skipPlayedHours, root.playedText, (value) => root.queue.skipPlayedHours = value))
                }
            }
            OptionRow {
                label: "Stop after"

                Chip {
                    id: stopChip
                    text: root.stopText(root.queue.stopAfterTracks)
                    onClicked: menu.openAt(stopChip.mapToItem(null, 0, stopChip.height + 4),
                        root.choices([0, 5, 10, 20], root.queue.stopAfterTracks, root.stopText, (value) => root.queue.stopAfterTracks = value))
                }
            }
            OptionRow {
                label: "Include tracks that stream"

                ToggleSwitch {
                    checked: root.queue.includeOnline
                    onToggled: (checked) => root.queue.includeOnline = checked
                }
            }

            Item { width: 1; height: 8 }

            Row {
                spacing: 8

                TextButton {
                    enabled: root.queue.sources.count > 0
                    iconName: "shuffle"
                    text: "Re-roll"
                    onClicked: root.queue.remix()
                }
                TextButton {
                    enabled: root.queue.sources.count > 0
                    iconName: "save"
                    text: "Save recipe"
                    onClicked: recipeDialog.ask("Save recipe", root.queue.name, (name) => QueueViewModel.saveRecipe(name.trim(), root.queue))
                }
            }

            Hint {
                width: parent.width
                wrapMode: Text.WordWrap
                text: "A recipe keeps the sources and the mixing, not the tracks: it opens in New queue."
                color: Theme.palette.textTertiary
                font.pixelSize: Theme.typography.tinySize
            }
        }
    }
}
