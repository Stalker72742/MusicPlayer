import QtQuick
import SoundLink 1.0

Rectangle {
    id: root

    property string text: ""
    property bool selected: false
    property int badge: 0 // a count after the text; 0 hides it
    property bool hovered: hover.hovered

    signal clicked

    implicitWidth: content.implicitWidth + 28
    implicitHeight: 30
    radius: Theme.metrics.radiusMd

    color: selected ? Theme.palette.pillSelected
                    : (hovered ? Theme.palette.hoverOverlay : "transparent")

    Behavior on color { ColorAnimation { duration: Theme.motion.durationFast } }

    Row {
        id: content
        anchors.centerIn: parent
        spacing: 6

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            color: root.selected ? Theme.palette.textPrimary : Theme.palette.textSecondary
            font.family: Theme.typography.family
            font.pixelSize: Theme.typography.bodySize
            font.weight: root.selected ? Font.DemiBold : Font.Normal

            Behavior on color { ColorAnimation { duration: Theme.motion.durationFast } }
        }
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            visible: root.badge > 0
            width: Math.max(height, badgeText.implicitWidth + 10)
            height: 18
            radius: height / 2
            color: Theme.palette.sliderTrack

            Text {
                id: badgeText
                anchors.centerIn: parent
                text: root.badge
                color: Theme.palette.textPrimary
                font.family: Theme.typography.family
                font.pixelSize: Theme.typography.tinySize
            }
        }
    }

    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    MouseArea { anchors.fill: parent; onClicked: root.clicked() }
}
