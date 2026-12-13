import QtQuick
import SoundLink 1.0

// A small toggle or label: an optional icon or color dot, text, a dimmer count and a close cross.
Rectangle {
    id: root

    property string text: ""
    property string count: ""
    property string iconName: ""
    property color dotColor: "transparent"
    property bool selected: false
    property bool danger: false
    property bool closable: false
    readonly property bool hovered: hover.hovered

    signal clicked
    signal closeClicked

    implicitWidth: content.implicitWidth + 20
    implicitHeight: 26
    radius: height / 2
    opacity: enabled ? 1 : 0.5
    color: selected ? Theme.palette.pillSelected : hovered ? Theme.palette.hoverOverlay : "transparent"
    border.width: 1
    border.color: danger ? Qt.alpha(Theme.palette.badge, 0.4)
                : selected ? Theme.palette.textMuted : Theme.palette.borderStrong

    Accessible.role: Accessible.Button
    Accessible.name: text

    HoverHandler { id: hover; enabled: root.enabled; cursorShape: Qt.PointingHandCursor }
    MouseArea { anchors.fill: parent; enabled: root.enabled; onClicked: root.clicked() }

    Row {
        id: content
        anchors.centerIn: parent
        spacing: 6

        Rectangle {
            visible: root.dotColor.a > 0
            anchors.verticalCenter: parent.verticalCenter
            width: 8; height: 8; radius: 4
            color: root.dotColor
        }
        AppIcon {
            visible: root.iconName.length > 0
            anchors.verticalCenter: parent.verticalCenter
            width: 13; height: 13
            name: root.iconName
            color: root.danger ? Theme.palette.badge : root.selected ? Theme.palette.iconActive : Theme.palette.iconDefault
        }
        Text {
            visible: root.text.length > 0
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            color: root.danger ? Theme.palette.badge : root.selected ? Theme.palette.textPrimary : Theme.palette.textSecondary
            font.family: Theme.typography.family
            font.pixelSize: Theme.typography.smallSize
        }
        Text {
            visible: root.count.length > 0
            anchors.verticalCenter: parent.verticalCenter
            text: root.count
            color: root.selected ? Theme.palette.textSecondary : Theme.palette.textTertiary
            font.family: Theme.typography.family
            font.pixelSize: Theme.typography.smallSize
        }
        AppIcon {
            visible: root.closable
            anchors.verticalCenter: parent.verticalCenter
            width: 12; height: 12
            name: "close"
            color: closeHover.hovered ? Theme.palette.iconActive : Theme.palette.iconMuted

            HoverHandler { id: closeHover }
            MouseArea { anchors.fill: parent; anchors.margins: -5; onClicked: root.closeClicked() }
        }
    }
}
