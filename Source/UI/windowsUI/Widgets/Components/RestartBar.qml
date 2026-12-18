import QtQuick
import QtQuick.Layouts
import SoundLink 1.0

// Offers the restart that applies the plugins switched on and off; there while any are waiting for it.
Rectangle {
    id: root

    visible: PluginsViewModel.pendingText.length > 0
    implicitHeight: content.implicitHeight + 20
    radius: Theme.metrics.radiusLg
    color: Theme.palette.pillSelected
    border.width: 1
    border.color: Theme.palette.sliderTrack

    RowLayout {
        id: content
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 14
        anchors.rightMargin: 10
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8

        AppIcon {
            Layout.preferredWidth: 16
            Layout.preferredHeight: 16
            Layout.rightMargin: 4
            name: "sync"
            color: Theme.palette.iconActive
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: PluginsViewModel.pendingText + ". Restart the app to apply?"
            color: Theme.palette.textPrimary
            font.family: Theme.typography.family
            font.pixelSize: Theme.typography.bodySize
        }
        TextButton {
            text: "Undo"
            onClicked: PluginsViewModel.undoPending()
        }
        TextButton {
            primary: true
            text: "Restart now"
            onClicked: PluginsViewModel.restart()
        }
    }
}
