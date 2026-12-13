import QtQuick
import SoundLink 1.0

// An album of the artist page: plain when the library has it, dimmed and outlined when only YouTube does.
Rectangle {
    id: root

    // An entry of ArtistOnlineViewModel.albums.
    required property var album

    readonly property bool local: album.localCount > 0

    signal clicked
    signal menuRequested(point scenePosition)

    implicitHeight: width + 42
    radius: Theme.metrics.radiusLg
    color: hover.hovered ? Theme.palette.hoverOverlay : "transparent"

    Column {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 6

        Item {
            width: parent.width
            height: width

            Rectangle {
                anchors.fill: parent
                visible: !root.local
                radius: Theme.metrics.radiusMd + 2
                color: "transparent"
                border.width: 1
                border.color: Theme.palette.textMuted
            }
            CatalogArt {
                anchors.fill: parent
                anchors.margins: root.local ? 0 : 4
                opacity: root.local ? 1 : 0.6
                source: root.album.imageUrl
                tint: root.album.tint
                initials: root.album.initials
            }
            Rectangle {
                visible: !root.local
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 10
                width: 22; height: 18; radius: 9
                color: Qt.rgba(0, 0, 0, 0.55)

                AppIcon {
                    anchors.centerIn: parent
                    width: 11; height: 11
                    name: "globe"
                    color: Theme.palette.iconActive
                }
            }
        }

        Column {
            width: parent.width

            Text {
                width: parent.width
                elide: Text.ElideRight
                text: root.album.name
                color: Theme.palette.textPrimary
                font.family: Theme.typography.family
                font.pixelSize: Theme.typography.bodySize
                font.weight: Font.DemiBold
            }
            Text {
                width: parent.width
                elide: Text.ElideRight
                text: root.album.detail
                color: Theme.palette.textSecondary
                font.family: Theme.typography.family
                font.pixelSize: Theme.typography.tinySize
            }
        }
    }

    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: (mouse) => {
            if (mouse.button === Qt.RightButton)
                root.menuRequested(root.mapToItem(null, mouse.x, mouse.y));
            else
                root.clicked();
        }
    }
}
