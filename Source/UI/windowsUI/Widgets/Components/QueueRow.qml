import QtQuick
import SoundLink 1.0

// A track of a queue: grip, title, the source it came from (its color and name), duration and actions.
Rectangle {
    id: root

    required property int index
    required property string title
    required property string artist
    required property string durationText
    required property color tint
    required property string artUrl
    required property bool online
    required property string sourceName
    required property color sourceTint

    // Rows added by hand are pinned: no grip.
    property bool pinned: false
    property bool dragging: false
    readonly property bool hovered: hover.hovered
    readonly property bool narrow: width < 560

    signal activated
    signal removeClicked
    signal menuRequested(point scenePosition)
    signal dragStarted
    signal dragMoved(point scenePosition)
    signal dragEnded

    implicitHeight: Theme.metrics.rowHeight
    radius: Theme.metrics.radiusMd
    color: hovered ? Theme.palette.hoverOverlay : "transparent"
    opacity: dragging ? 0.4 : 1

    // First child, so the row's buttons stay above it.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: (mouse) => {
            if (mouse.button === Qt.RightButton)
                root.menuRequested(root.mapToItem(null, mouse.x, mouse.y));
        }
        onDoubleClicked: (mouse) => {
            if (mouse.button === Qt.LeftButton)
                root.activated();
        }
    }

    Item {
        id: gripCell
        width: 36
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom

        readonly property bool gripShown: !root.pinned && (root.hovered || root.dragging)

        AppIcon {
            anchors.centerIn: parent
            visible: gripCell.gripShown
            width: 16; height: 16
            name: "grip"
            color: Theme.palette.iconActive
        }
        Text {
            anchors.centerIn: parent
            visible: !gripCell.gripShown
            text: root.index + 1
            color: Theme.palette.textTertiary
            font.family: Theme.typography.family
            font.pixelSize: Theme.typography.bodySize
        }

        HoverHandler {
            enabled: !root.pinned
            cursorShape: gripDrag.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        }
        DragHandler {
            id: gripDrag
            enabled: !root.pinned
            target: null
            xAxis.enabled: false
            // The list must not turn this drag into a flick.
            grabPermissions: PointerHandler.CanTakeOverFromAnything

            onActiveChanged: active ? root.dragStarted() : root.dragEnded()
            onCentroidChanged: if (active) root.dragMoved(centroid.scenePosition)
        }
    }

    AlbumArt {
        id: art
        anchors.left: gripCell.right
        anchors.leftMargin: 4
        anchors.verticalCenter: parent.verticalCenter
        width: 36; height: 36
        tint: root.tint
        source: root.artUrl
    }

    Column {
        anchors.left: art.right
        anchors.leftMargin: 12
        anchors.right: root.narrow ? durationCell.left : sourceCell.left
        anchors.rightMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2

        Text {
            width: parent.width
            elide: Text.ElideRight
            text: root.title
            color: Theme.palette.textPrimary
            font.family: Theme.typography.family
            font.pixelSize: Theme.typography.bodySize
            font.weight: Font.DemiBold
        }
        Row {
            width: parent.width
            spacing: 5

            AppIcon {
                id: onlineMark
                visible: root.online
                anchors.verticalCenter: parent.verticalCenter
                width: 11; height: 11
                name: "globe"
                color: Theme.palette.textTertiary
            }
            Text {
                width: parent.width - (root.online ? onlineMark.width + parent.spacing : 0)
                elide: Text.ElideRight
                text: root.artist
                color: Theme.palette.textSecondary
                font.family: Theme.typography.family
                font.pixelSize: Theme.typography.smallSize
            }
        }
    }

    Item {
        id: sourceCell
        visible: !root.narrow
        width: 150
        height: parent.height
        anchors.right: durationCell.left
        anchors.rightMargin: 12

        Rectangle {
            id: sourceDot
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: 8; height: 8; radius: 4
            color: root.sourceTint
        }
        Text {
            anchors.left: sourceDot.right
            anchors.leftMargin: 8
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            elide: Text.ElideRight
            text: root.sourceName
            color: Theme.palette.textSecondary
            font.family: Theme.typography.family
            font.pixelSize: Theme.typography.smallSize
        }
    }

    Text {
        id: durationCell
        width: 44
        anchors.right: actions.left
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        horizontalAlignment: Text.AlignRight
        text: root.durationText
        color: Theme.palette.textSecondary
        font.family: Theme.typography.family
        font.pixelSize: Theme.typography.bodySize
    }

    Row {
        id: actions
        anchors.right: parent.right
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2
        opacity: root.hovered ? 1 : 0

        Behavior on opacity { NumberAnimation { duration: Theme.motion.durationFast } }

        IconButton {
            implicitWidth: 30; implicitHeight: 30
            iconName: "close"
            iconSize: 14
            onClicked: root.removeClicked()
        }
        IconButton {
            id: moreButton
            implicitWidth: 30; implicitHeight: 30
            iconName: "more"
            iconSize: 16
            onClicked: root.menuRequested(moreButton.mapToItem(null, 0, moreButton.height + 4))
        }
    }

    HoverHandler { id: hover }
}
