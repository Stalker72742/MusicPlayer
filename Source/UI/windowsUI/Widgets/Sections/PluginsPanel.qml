pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import SoundLink 1.0

// Settings › Plugins: the list of plugins and, next to it, the open one with its switch and settings.
// When there is no room for both, one at a time.
Item {
    id: root

    // Key of the setting to flash; see SettingsScreen.
    property string flashedKey: ""

    readonly property bool wide: width >= 720
    property bool detailOpen: false

    function saveState() {
        return { plugin: PluginsViewModel.currentId, detailOpen: root.detailOpen };
    }

    function open(id) {
        PluginsViewModel.currentId = id;
        root.detailOpen = true;
    }

    // Opens the plugin a settings key belongs to, at that setting.
    function pointAt(key) {
        const id = PluginsViewModel.pluginOf(key);
        if (id.length === 0)
            return;

        pluginFilter.text = "";
        filterField.text = "";
        pluginFilter.state = PluginFilter.All;
        root.open(id);
        root.showCurrent();

        const row = settingsFilter.rowOf(key);
        if (row >= 0)
            settingsList.positionViewAtIndex(row, ListView.Contain);
    }

    function showCurrent() {
        const row = pluginFilter.rowOf(PluginsViewModel.currentId);
        if (row >= 0)
            pluginList.positionViewAtIndex(row, ListView.Contain);
    }

    Component.onCompleted: {
        const state = Navigation.pageState;
        if (state.plugin)
            PluginsViewModel.currentId = state.plugin;
        root.detailOpen = state.detailOpen === true;
        Qt.callLater(root.showCurrent);
    }

    Rectangle {
        width: parent.width
        height: 1
        color: Theme.palette.border
    }

    // ─── List ────────────────────────────────────────────
    ColumnLayout {
        id: listPane
        visible: root.wide || !root.detailOpen
        width: root.wide ? 288 : root.width
        height: root.height
        spacing: 10

        InputField {
            id: filterField
            Layout.fillWidth: true
            Layout.topMargin: 14
            Layout.rightMargin: root.wide ? 14 : 0
            placeholder: PluginsViewModel.count === 1 ? "Filter 1 plugin" : "Filter " + PluginsViewModel.count + " plugins"
            onTextEdited: pluginFilter.text = text
        }

        Row {
            spacing: 2

            Repeater {
                model: [
                    { title: "All", state: PluginFilter.All },
                    { title: "On", state: PluginFilter.On },
                    { title: "Off", state: PluginFilter.Off },
                    { title: "Changed", state: PluginFilter.Changed }
                ]

                TabPill {
                    required property var modelData

                    implicitHeight: 26
                    text: modelData.title
                    selected: pluginFilter.state === modelData.state
                    onClicked: pluginFilter.state = modelData.state
                }
            }
        }

        ListView {
            id: pluginList
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.rightMargin: root.wide ? 2 : 0
            clip: true
            spacing: 2
            bottomMargin: 16
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: AppScrollBar {}
            model: PluginFilter { id: pluginFilter }

            delegate: Rectangle {
                id: pluginRow

                required property string pluginId
                required property string title
                required property string description
                required property string iconName
                required property bool pluginEnabled
                required property bool pending
                required property bool modified
                required property bool failed

                readonly property bool selected: root.wide && pluginId === PluginsViewModel.currentId

                width: pluginList.width - 12
                height: 50
                radius: Theme.metrics.radiusMd
                color: selected ? Theme.palette.pillSelected
                     : rowMouse.containsMouse ? Theme.palette.hoverOverlay : "transparent"

                Accessible.role: Accessible.ListItem
                Accessible.name: title

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 10
                    spacing: 10

                    Rectangle {
                        Layout.preferredWidth: 30
                        Layout.preferredHeight: 30
                        radius: Theme.metrics.radiusMd
                        color: Theme.palette.fieldBg

                        AppIcon {
                            anchors.centerIn: parent
                            width: 15; height: 15
                            name: pluginRow.iconName
                            color: pluginRow.pluginEnabled ? Theme.palette.iconActive : Theme.palette.iconMuted
                        }
                    }
                    Column {
                        Layout.fillWidth: true
                        spacing: 1

                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: pluginRow.title
                            color: pluginRow.pluginEnabled ? Theme.palette.textPrimary : Theme.palette.iconDefault
                            font.family: Theme.typography.family
                            font.pixelSize: Theme.typography.bodySize
                            font.weight: Font.DemiBold
                        }
                        Text {
                            width: parent.width
                            elide: Text.ElideRight
                            text: pluginRow.description
                            color: Theme.palette.textSecondary
                            font.family: Theme.typography.family
                            font.pixelSize: Theme.typography.smallSize
                        }
                    }

                    // Has changed settings.
                    Rectangle {
                        Layout.preferredWidth: 6
                        Layout.preferredHeight: 6
                        visible: pluginRow.modified
                        radius: 3
                        color: Theme.palette.textPrimary
                    }
                    // Brighter while the switch waits for a restart.
                    Text {
                        readonly property bool showsFailure: pluginRow.failed && pluginRow.pluginEnabled

                        visible: pluginRow.pending || !pluginRow.pluginEnabled || pluginRow.failed
                        text: showsFailure ? "Failed" : pluginRow.pluginEnabled ? "On" : "Off"
                        color: showsFailure ? Theme.palette.badge
                             : pluginRow.pending ? Theme.palette.textPrimary : Theme.palette.textSecondary
                        font.family: Theme.typography.family
                        font.pixelSize: Theme.typography.tinySize
                    }
                }

                MouseArea {
                    id: rowMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.open(pluginRow.pluginId)
                }
            }

            Text {
                visible: pluginList.count === 0
                x: 8
                y: 16
                text: "No plugins match"
                color: Theme.palette.textSecondary
                font.family: Theme.typography.family
                font.pixelSize: Theme.typography.bodySize
            }
        }
    }

    Rectangle {
        visible: root.wide
        x: listPane.width
        width: 1
        height: root.height
        color: Theme.palette.border
    }

    // ─── Open plugin ─────────────────────────────────────
    ColumnLayout {
        id: detailPane
        visible: root.wide || root.detailOpen
        x: root.wide ? listPane.width + 32 : 0
        width: Math.min(root.width - x, 772)
        height: root.height
        spacing: 0

        TextButton {
            Layout.topMargin: 14
            visible: !root.wide
            iconName: "chevron-left"
            text: "All plugins"
            onClicked: root.detailOpen = false
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 18
            Layout.bottomMargin: 16
            Layout.rightMargin: 12
            spacing: 14

            Rectangle {
                Layout.preferredWidth: 44
                Layout.preferredHeight: 44
                Layout.alignment: Qt.AlignTop
                radius: Theme.metrics.radiusLg
                color: Theme.palette.fieldBg

                AppIcon {
                    anchors.centerIn: parent
                    width: 20; height: 20
                    name: PluginsViewModel.currentIcon
                    color: Theme.palette.iconActive
                }
            }
            Column {
                Layout.fillWidth: true
                spacing: 3

                Text {
                    width: parent.width
                    elide: Text.ElideRight
                    text: PluginsViewModel.currentTitle
                    color: Theme.palette.textPrimary
                    font.family: Theme.typography.family
                    font.pixelSize: 20
                    font.weight: Font.Bold
                }
                Text {
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: PluginsViewModel.currentDescription
                    color: Theme.palette.textSecondary
                    font.family: Theme.typography.family
                    font.pixelSize: Theme.typography.bodySize
                }
            }
            TextButton {
                visible: PluginsViewModel.currentModified
                text: "Reset all"
                onClicked: PluginsViewModel.resetSettings(PluginsViewModel.currentId)
            }
            Text {
                text: (PluginsViewModel.currentEnabled ? "On" : "Off") + (PluginsViewModel.currentPending ? " after restart" : "")
                color: Theme.palette.textSecondary
                font.family: Theme.typography.family
                font.pixelSize: Theme.typography.bodySize
            }
            ToggleSwitch {
                checked: PluginsViewModel.currentEnabled
                onToggled: (checked) => PluginsViewModel.setEnabled(PluginsViewModel.currentId, checked)

                Accessible.name: "Enable " + PluginsViewModel.currentTitle
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.rightMargin: 12
            Layout.preferredHeight: 1
            color: Theme.palette.borderStrong
        }

        Text {
            Layout.fillWidth: true
            Layout.topMargin: 14
            Layout.rightMargin: 12
            visible: PluginsViewModel.currentError.length > 0
            wrapMode: Text.Wrap
            text: "The plugin did not load. " + PluginsViewModel.currentError
            color: Theme.palette.badge
            font.family: Theme.typography.family
            font.pixelSize: Theme.typography.bodySize
        }

        Text {
            Layout.fillWidth: true
            Layout.topMargin: 14
            Layout.rightMargin: 12
            visible: text.length > 0
            wrapMode: Text.WordWrap
            text: PluginsViewModel.currentError.length > 0 && settingsList.count === 0 ? ""
                : settingsList.count === 0 ? "This plugin has no settings."
                : !PluginsViewModel.currentEnabled ? "The plugin is off. Its settings are kept and apply when you turn it on."
                : ""
            color: Theme.palette.textSecondary
            font.family: Theme.typography.family
            font.pixelSize: Theme.typography.bodySize
        }

        ListView {
            id: settingsList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            bottomMargin: 16
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: AppScrollBar {}
            opacity: PluginsViewModel.currentEnabled ? 1 : 0.5
            model: SettingsCategoryFilter {
                id: settingsFilter
                category: "plugins"
                section: PluginsViewModel.currentSection
            }

            delegate: SettingRow {
                width: settingsList.width - 12
                flashed: root.flashedKey === key
            }
        }
    }
}
