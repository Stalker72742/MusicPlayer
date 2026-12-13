import QtQuick
import SoundLink 1.0

Rectangle {
    id: root

    property string text: ""
    property string iconName: ""
    property bool primary: false
    property bool hovered: hover.hovered

    signal clicked

    implicitWidth: content.implicitWidth + 28
    implicitHeight: 30
    radius: Theme.metrics.radiusMd
    opacity: enabled ? 1 : 0.5

    color: primary ? (hovered ? Theme.palette.textPrimary : Theme.palette.accent)
                   : (hovered ? Theme.palette.pillSelected : Theme.palette.fieldBg)
    border.width: primary ? 0 : 1
    border.color: Theme.palette.fieldBorder

    Accessible.role: Accessible.Button
    Accessible.name: text

    Behavior on color { ColorAnimation { duration: Theme.motion.durationFast } }

    Row {
        id: content
        anchors.centerIn: parent
        spacing: 7

        AppIcon {
            visible: root.iconName.length > 0
            anchors.verticalCenter: parent.verticalCenter
            width: 14; height: 14
            name: root.iconName
            color: root.primary ? Theme.palette.content : Theme.palette.iconDefault
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.text
            color: root.primary ? Theme.palette.content : Theme.palette.textPrimary
            font.family: Theme.typography.family
            font.pixelSize: Theme.typography.bodySize
            font.weight: Font.DemiBold
        }
    }

    HoverHandler { id: hover; enabled: root.enabled; cursorShape: Qt.PointingHandCursor }
    MouseArea { anchors.fill: parent; enabled: root.enabled; onClicked: root.clicked() }
}
