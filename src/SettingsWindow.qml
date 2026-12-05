import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The settings, in a window of their own. Every change is written to
// games.toml at once (only that line), so there is nothing to save.
ApplicationWindow {
    id: win

    // Asks the games window to show the setup panel.
    signal setupRequested()

    // A fixed size, like the games window, so Hyprland floats it centered with
    // no window rule. The height follows the content.
    readonly property int fixedWidth: 600
    readonly property int fixedHeight: content.implicitHeight + 48
    width: fixedWidth
    height: fixedHeight
    minimumWidth: fixedWidth
    maximumWidth: fixedWidth
    minimumHeight: fixedHeight
    maximumHeight: fixedHeight
    visible: true
    title: qsTr("Games settings")
    color: theme.background
    font.family: "monospace"

    Material.theme: theme.dark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    Material.roundedScale: theme.radius

    // What is in games.toml now; refreshed after every change.
    property var values: backend.settings()
    Connections {
        target: backend
        function onSettingsChanged() { win.values = backend.settings() }
    }

    // Minutes Battle.net can be kept running after a game. A value the person
    // wrote into the file by hand is kept in the list.
    readonly property var keepChoices: {
        const base = [0, 5, 10, 30, 60]
        const now = values.keepMinutes
        return base.indexOf(now) < 0 ? base.concat([now]).sort((a, b) => a - b) : base
    }
    function keepLabel(minutes) {
        return minutes === 0 ? qsTr("Off") : minutes === 60 ? qsTr("1 hour") : qsTr("%1 min").arg(minutes)
    }

    // Drawn here, not a Material Switch: that one shows its focus circle in the
    // corner of the window instead of on itself. Space, Enter, Left and Right
    // change it; it looks focused the way the other controls do.
    component SwitchRow: FocusScope {
        id: row
        property bool on: false
        property string text
        signal chosen(bool value)
        Layout.fillWidth: true
        implicitHeight: 40
        activeFocusOnTab: true
        Keys.onSpacePressed: chosen(!on)
        Keys.onReturnPressed: chosen(!on)
        Keys.onLeftPressed: chosen(false)
        Keys.onRightPressed: chosen(true)

        Rectangle {
            anchors.fill: parent
            radius: theme.radius
            color: Qt.alpha(theme.foreground, row.activeFocus ? 0.10 : 0.06)
            border.width: row.activeFocus ? 1 : 0
            border.color: theme.accent
        }
        RowLayout {
            anchors { fill: parent; leftMargin: 12; rightMargin: 12 }
            spacing: 12
            Rectangle {
                implicitWidth: 38
                implicitHeight: 20
                radius: height / 2
                color: row.on ? theme.accent : Qt.alpha(theme.foreground, 0.25)
                Rectangle {
                    width: 14; height: 14; radius: 7
                    anchors.verticalCenter: parent.verticalCenter
                    x: row.on ? parent.width - width - 3 : 3
                    color: row.on ? theme.background : theme.foreground
                }
            }
            Label {
                Layout.fillWidth: true
                text: row.text
            }
        }
        TapHandler { onTapped: { row.forceActiveFocus(); row.chosen(!row.on) } }
    }

    ColumnLayout {
        id: content
        // Escape closes the window from whichever field has the keys: it is not a
        // shortcut, which would clash with the games window's own Escape.
        focus: true
        Keys.onEscapePressed: win.close()
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 24 }
        spacing: 10

        Label { text: qsTr("Settings"); font.pixelSize: 18; font.bold: true }

        // ---- Battle.net
        Label { text: qsTr("Battle.net"); color: theme.accent; Layout.topMargin: 8 }

        Label { text: qsTr("Client"); color: theme.subtle }
        TextField {
            id: exeField
            objectName: "exeField"
            Layout.fillWidth: true
            KeyNavigation.tab: prefixField
            KeyNavigation.down: prefixField
            KeyNavigation.backtab: closeButton
            KeyNavigation.up: closeButton
            text: win.values.exe
            placeholderText: qsTr("Found automatically; or path to Battle.net.exe")
            selectByMouse: true
            Component.onCompleted: cursorPosition = 0
            // Leaving a field without changing it writes nothing.
            onEditingFinished: if (text !== win.values.exe) backend.setSetting("battlenet.exe", text)
        }
        Label {
            Layout.fillWidth: true
            elide: Text.ElideMiddle
            text: win.values.replaced ? qsTr("Omarchy's Battle.net is used instead of the Steam one")
                  : win.values.exeFound ? (win.values.exe ? qsTr("Found") : qsTr("Found: %1").arg(win.values.usedExe))
                                      : (win.values.exe ? qsTr("Not found at this path") : qsTr("No installed Battle.net found"))
            color: win.values.exeFound ? theme.subtle : Material.color(Material.Orange)
            font.pixelSize: 12
        }

        Label { text: qsTr("Wine prefix"); color: theme.subtle; Layout.topMargin: 4 }
        TextField {
            id: prefixField
            objectName: "prefixField"
            Layout.fillWidth: true
            KeyNavigation.tab: keepRow
            KeyNavigation.down: keepRow
            KeyNavigation.backtab: exeField
            KeyNavigation.up: exeField
            text: win.values.prefix
            placeholderText: qsTr("Found automatically; or the folder with pfx/")
            selectByMouse: true
            Component.onCompleted: cursorPosition = 0
            // Leaving a field without changing it writes nothing.
            onEditingFinished: if (text !== win.values.prefix) backend.setSetting("battlenet.prefix", text)
        }
        Label {
            Layout.fillWidth: true
            elide: Text.ElideMiddle
            text: win.values.replaced ? qsTr("Using: %1").arg(win.values.usedPrefix)
                  : win.values.prefixFound ? (win.values.prefix ? qsTr("Found") : qsTr("Found: %1").arg(win.values.usedPrefix))
                                         : (win.values.prefix ? qsTr("No pfx folder at this path") : qsTr("No Wine prefix found"))
            color: win.values.prefixFound ? theme.subtle : Material.color(Material.Orange)
            font.pixelSize: 12
        }

        Label { text: qsTr("Keep Battle.net running after a game closes"); color: theme.subtle; Layout.topMargin: 4 }
        // A row of choices, not a drop-down: nothing pops up, Left and Right pick,
        // and the choice is saved at once. It is one stop for Tab.
        FocusScope {
            id: keepRow
            objectName: "keepRow"
            Layout.fillWidth: true
            implicitHeight: 40
            activeFocusOnTab: true
            KeyNavigation.tab: coversRow
            KeyNavigation.down: coversRow
            KeyNavigation.backtab: prefixField
            KeyNavigation.up: prefixField
            readonly property int index: Math.max(0, win.keepChoices.indexOf(win.values.keepMinutes))
            function pick(i) {
                const n = Math.max(0, Math.min(win.keepChoices.length - 1, i))
                backend.setSetting("battlenet.keep_running", win.keepChoices[n])
            }
            Keys.onLeftPressed: pick(index - 1)
            Keys.onRightPressed: pick(index + 1)

            Rectangle {
                anchors.fill: parent
                radius: theme.radius
                color: Qt.alpha(theme.foreground, keepRow.activeFocus ? 0.10 : 0.06)
                border.width: keepRow.activeFocus ? 1 : 0
                border.color: theme.accent
            }
            Row {
                anchors.fill: parent
                anchors.margins: 4
                spacing: 4
                Repeater {
                    model: win.keepChoices
                    delegate: Rectangle {
                        id: choice
                        required property int modelData
                        required property int index
                        width: (parent.width - 4 * (win.keepChoices.length - 1)) / win.keepChoices.length
                        height: parent.height
                        radius: theme.radius
                        readonly property bool chosen: modelData === win.values.keepMinutes
                        color: chosen ? Qt.alpha(theme.accent, 0.25) : (hover.hovered ? Qt.alpha(theme.foreground, 0.08) : "transparent")
                        border.width: chosen ? 1 : 0
                        border.color: theme.accent
                        Label {
                            anchors.centerIn: parent
                            text: win.keepLabel(choice.modelData)
                            color: choice.chosen ? theme.foreground : theme.subtle
                        }
                        HoverHandler { id: hover }
                        TapHandler { onTapped: { keepRow.forceActiveFocus(); keepRow.pick(choice.index) } }
                    }
                }
            }
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("Starting Battle.net takes 6 to 10 seconds. Kept running it uses memory, but the next game starts at once.")
            color: theme.subtle
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }

        // ---- Covers
        Label { text: qsTr("Cover art"); color: theme.accent; Layout.topMargin: 12 }
        SwitchRow {
            id: coversRow
            objectName: "coversRow"
            KeyNavigation.tab: heroicRow
            KeyNavigation.down: heroicRow
            KeyNavigation.backtab: keepRow
            KeyNavigation.up: keepRow
            text: qsTr("Download covers that are missing")
            on: win.values.onlineCovers
            onChosen: (value) => backend.setSetting("covers.online", value)
        }

        // ---- Heroic
        Label { text: qsTr("Heroic (Epic games)"); color: theme.accent; Layout.topMargin: 12 }
        SwitchRow {
            id: heroicRow
            objectName: "heroicRow"
            KeyNavigation.tab: setupButton
            KeyNavigation.down: setupButton
            KeyNavigation.backtab: coversRow
            KeyNavigation.up: coversRow
            text: qsTr("Show Epic games installed in Heroic")
            on: win.values.heroicEnabled
            onChosen: (value) => backend.setSetting("heroic.enabled", value)
        }
        Label {
            visible: !win.values.heroicFound
            text: qsTr("Heroic was not found on this computer")
            color: theme.subtle
            font.pixelSize: 12
        }

        // ---- Footer
        Label {
            Layout.fillWidth: true
            Layout.topMargin: 12
            text: qsTr("Saved in %1").arg(win.values.configPath)
            color: theme.subtle
            font.pixelSize: 12
            elide: Text.ElideMiddle
        }
        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: qsTr("Tab or Up and Down to move, Esc to close")
                color: theme.subtle
                font.pixelSize: 12
                elide: Text.ElideRight
            }
            FocusScope {
                id: setupButton
                objectName: "setupButton"
                implicitWidth: 140
                implicitHeight: 36
                activeFocusOnTab: true
                KeyNavigation.tab: closeButton
                KeyNavigation.down: closeButton
                KeyNavigation.backtab: heroicRow
                KeyNavigation.up: heroicRow
                Keys.onReturnPressed: win.setupRequested()
                Keys.onSpacePressed: win.setupRequested()
                Rectangle {
                    anchors.fill: parent
                    radius: theme.radius
                    color: Qt.alpha(theme.foreground, setupButton.activeFocus ? 0.10 : (setupHover.hovered ? 0.08 : 0.06))
                    border.width: setupButton.activeFocus ? 1 : 0
                    border.color: theme.accent
                }
                Label { anchors.centerIn: parent; text: qsTr("Set up shops") }
                HoverHandler { id: setupHover }
                TapHandler { onTapped: win.setupRequested() }
            }
            FocusScope {
                id: closeButton
                objectName: "closeButton"
                implicitWidth: 96
                implicitHeight: 36
                activeFocusOnTab: true
                KeyNavigation.tab: exeField
                KeyNavigation.down: exeField
                KeyNavigation.backtab: setupButton
                KeyNavigation.up: setupButton
                Keys.onReturnPressed: win.close()
                Keys.onSpacePressed: win.close()
                Rectangle {
                    anchors.fill: parent
                    radius: theme.radius
                    color: Qt.alpha(theme.foreground, closeButton.activeFocus ? 0.10 : (closeHover.hovered ? 0.08 : 0.06))
                    border.width: closeButton.activeFocus ? 1 : 0
                    border.color: theme.accent
                }
                Label { anchors.centerIn: parent; text: qsTr("Close") }
                HoverHandler { id: closeHover }
                TapHandler { onTapped: win.close() }
            }
        }
    }

    // The first field has the keys when the window opens, so Tab and the arrows
    // work at once.
    Component.onCompleted: exeField.forceActiveFocus()
}
