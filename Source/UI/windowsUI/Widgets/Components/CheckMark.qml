import QtQuick
import SoundLink 1.0

// The box of a check row; the row itself takes the clicks.
Rectangle {
    id: root

    property bool checked: false

    implicitWidth: 16
    implicitHeight: 16
    radius: Theme.metrics.radiusSm
    color: checked ? Theme.palette.accent : "transparent"
    border.width: checked ? 0 : 1
    border.color: Theme.palette.textTertiary

    AppIcon {
        anchors.centerIn: parent
        visible: root.checked
        width: 12; height: 12
        name: "check"
        color: Theme.palette.content
    }
}
