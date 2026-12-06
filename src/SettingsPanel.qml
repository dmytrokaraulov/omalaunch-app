import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The settings, over the games window like the setup panel, so they look and
// work the same in couch mode. Every change is written to games.toml at once
// (only that line), so there is nothing to save. Esc closes it.
FocusScope {
    id: win

    signal closeRequested()

    // Drawn at the size it is meant to be, not scaled up afterwards: a scaled
    // picture goes soft and jagged on the software renderer.
    property real zoom: 1
    function u(size) { return Math.round(size * zoom) }

    // Asks the games window to show the setup panel.
    signal setupRequested()

    // The first control has the keys when the panel opens.
    function open() { keepRow.forceActiveFocus(); flick.contentY = 0 }

    Rectangle { anchors.fill: parent; color: theme.background }
    MouseArea { anchors.fill: parent }
    Keys.onEscapePressed: win.closeRequested()
    // Typing belongs to the search line, which is behind this.
    Keys.onPressed: (event) => event.accepted = true

    // What is in games.toml now; refreshed after every change.
    property var values: backend.settings()
    property string shortcutProblem: ""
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
        implicitHeight: win.u(40)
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
            anchors { fill: parent; leftMargin: win.u(12); rightMargin: win.u(12) }
            spacing: win.u(12)
            Rectangle {
                implicitWidth: win.u(38)
                implicitHeight: win.u(20)
                radius: height / 2
                color: row.on ? theme.accent : Qt.alpha(theme.foreground, 0.25)
                Rectangle {
                    width: win.u(14); height: width; radius: width / 2
                    anchors.verticalCenter: parent.verticalCenter
                    x: row.on ? parent.width - width - win.u(3) : win.u(3)
                    color: row.on ? theme.background : theme.foreground
                }
            }
            Label {
                Layout.fillWidth: true
                text: row.text
                elide: Text.ElideRight
            }
        }
        TapHandler { onTapped: { row.forceActiveFocus(); row.chosen(!row.on) } }
    }

    // The content scrolls when the window is too short for it, following the focus.
    Control {
        anchors.fill: parent
        font.pixelSize: win.u(14)
    Flickable {
        id: flick
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: content.implicitHeight + win.u(48)
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        function reveal() {
            const item = win.Window.window ? win.Window.window.activeFocusItem : null
            if (!item || !win.visible || !win.activeFocus) return
            const p = item.mapToItem(content, 0, 0)
            const top = content.y + p.y - win.u(12)
            const bottom = top + item.height + win.u(24)
            if (top < contentY) contentY = Math.max(0, top)
            else if (bottom > contentY + height) contentY = bottom - height
        }
        Connections {
            target: win.Window.window
            function onActiveFocusItemChanged() { flick.reveal() }
        }

    ColumnLayout {
        id: content
        x: Math.round((flick.width - width) / 2)
        y: win.u(24)
        width: Math.min(flick.width - win.u(48), win.u(600))
        spacing: win.u(10)

        Label { text: qsTr("Settings"); font.pixelSize: win.u(18); font.bold: true }

        // ---- Battle.net
        Label { text: qsTr("Battle.net"); color: theme.accent; Layout.topMargin: win.u(8) }

        // Battle.net is found by itself; this only says where.
        Label {
            Layout.fillWidth: true
            elide: Text.ElideMiddle
            text: win.values.battlenetPrefix ? qsTr("Found in %1").arg(win.values.battlenetPrefix)
                                             : qsTr("No installed Battle.net found")
            color: theme.subtle
            font.pixelSize: win.u(12)
        }

        Label { text: qsTr("Keep Battle.net running after a game closes"); color: theme.subtle; Layout.topMargin: win.u(4) }
        // A row of choices, not a drop-down: nothing pops up, Left and Right pick,
        // and the choice is saved at once. It is one stop for Tab.
        FocusScope {
            id: keepRow
            objectName: "keepRow"
            Layout.fillWidth: true
            implicitHeight: win.u(40)
            activeFocusOnTab: true
            KeyNavigation.tab: coversRow
            KeyNavigation.down: coversRow
            KeyNavigation.backtab: closeButton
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
                anchors.margins: win.u(4)
                spacing: win.u(4)
                Repeater {
                    model: win.keepChoices
                    delegate: Rectangle {
                        id: choice
                        required property int modelData
                        required property int index
                        width: (parent.width - win.u(4) * (win.keepChoices.length - 1)) / win.keepChoices.length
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
            font.pixelSize: win.u(12)
            wrapMode: Text.WordWrap
        }

        // ---- Covers
        Label { text: qsTr("Cover art"); color: theme.accent; Layout.topMargin: win.u(12) }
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
        Label { text: qsTr("Heroic (Epic and GOG)"); color: theme.accent; Layout.topMargin: win.u(12) }
        SwitchRow {
            id: heroicRow
            objectName: "heroicRow"
            KeyNavigation.tab: couchRow
            KeyNavigation.down: couchRow
            KeyNavigation.backtab: coversRow
            KeyNavigation.up: coversRow
            text: qsTr("Show games installed in Heroic")
            on: win.values.heroicEnabled
            onChosen: (value) => backend.setSetting("heroic.enabled", value)
        }
        Label {
            visible: !win.values.heroicFound
            text: qsTr("Heroic was not found on this computer")
            color: theme.subtle
            font.pixelSize: win.u(12)
        }

        // ---- Couch mode
        Label { text: qsTr("Couch mode"); color: theme.accent; Layout.topMargin: win.u(12) }
        SwitchRow {
            id: couchRow
            objectName: "couchRow"
            KeyNavigation.tab: couchPadRow
            KeyNavigation.down: couchPadRow
            KeyNavigation.backtab: heroicRow
            KeyNavigation.up: heroicRow
            text: qsTr("Always open in couch mode")
            on: win.values.couchDefault
            onChosen: (value) => backend.setSetting("couch.default", value)
        }
        SwitchRow {
            id: couchPadRow
            objectName: "couchPadRow"
            KeyNavigation.tab: shortcutRow
            KeyNavigation.down: shortcutRow
            KeyNavigation.backtab: couchRow
            KeyNavigation.up: couchRow
            text: qsTr("Open in couch mode when opened with the controller")
            on: win.values.couchController
            onChosen: (value) => backend.setSetting("couch.controller", value)
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("F11 switches couch mode on or off at any time. `omalaunch --couch` opens it from a menu entry or key binding.")
            color: theme.subtle
            font.pixelSize: win.u(12)
            wrapMode: Text.WordWrap
        }

        // ---- Keyboard shortcut (only where Hyprland can be given one)
        Label {
            visible: shortcutRow.visible
            text: qsTr("Keyboard")
            color: theme.accent
            Layout.topMargin: win.u(12)
        }
        SwitchRow {
            id: shortcutRow
            objectName: "shortcutRow"
            readonly property bool offered: win.values.shortcutState === "added" || win.values.shortcutState === "absent"
            visible: offered
            KeyNavigation.tab: hotkeyRow
            KeyNavigation.down: hotkeyRow
            KeyNavigation.backtab: couchPadRow
            KeyNavigation.up: couchPadRow
            text: qsTr("Shortcut %1 opens Omalaunch").arg(win.values.shortcutLabel)
            on: win.values.shortcutState === "added"
            onChosen: (value) => { win.shortcutProblem = backend.setShortcut(value) }
        }
        Label {
            Layout.fillWidth: true
            visible: shortcutRow.visible && win.shortcutProblem !== ""
            text: win.shortcutProblem
            color: theme.accent
            wrapMode: Text.WordWrap
            font.pixelSize: win.u(12)
        }

        // ---- Controller
        Label { text: qsTr("Controller"); color: theme.accent; Layout.topMargin: win.u(12) }
        SwitchRow {
            id: hotkeyRow
            objectName: "hotkeyRow"
            KeyNavigation.tab: guideRow
            KeyNavigation.down: guideRow
            KeyNavigation.backtab: shortcutRow
            KeyNavigation.up: shortcutRow
            text: qsTr("Holding Back for half a second opens Omalaunch")
            on: win.values.gamepadHotkey
            onChosen: (value) => backend.setSetting("gamepad.hotkey", value)
        }
        SwitchRow {
            id: guideRow
            objectName: "guideRow"
            KeyNavigation.tab: overGamesRow
            KeyNavigation.down: overGamesRow
            KeyNavigation.backtab: hotkeyRow
            KeyNavigation.up: hotkeyRow
            text: qsTr("Use a tap of the Guide button instead (Steam also uses it)")
            on: win.values.gamepadGuide
            onChosen: (value) => backend.setSetting("gamepad.use_guide", value)
        }
        SwitchRow {
            id: overGamesRow
            objectName: "overGamesRow"
            KeyNavigation.tab: setupButton
            KeyNavigation.down: setupButton
            KeyNavigation.backtab: guideRow
            KeyNavigation.up: guideRow
            text: qsTr("Also while a game is in front")
            on: win.values.gamepadOverGames
            onChosen: (value) => backend.setSetting("gamepad.over_games", value)
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("It listens only while a controller is connected. Run `omalaunch --controllers` to see what the app makes of yours.")
            color: theme.subtle
            font.pixelSize: win.u(12)
            wrapMode: Text.WordWrap
        }

        // ---- Footer
        Label {
            Layout.fillWidth: true
            Layout.topMargin: win.u(12)
            text: qsTr("Saved in %1").arg(win.values.configPath)
            color: theme.subtle
            font.pixelSize: win.u(12)
            elide: Text.ElideMiddle
        }
        RowLayout {
            Layout.fillWidth: true
            Item {
                Layout.fillWidth: true
                implicitHeight: win.u(22)
                Label {
                    anchors.fill: parent
                    verticalAlignment: Text.AlignVCenter
                    visible: !backend.usingController
                    text: qsTr("Tab or Up and Down to move, Esc to close")
                    color: theme.subtle
                    font.pixelSize: win.u(12)
                    elide: Text.ElideRight
                }
                PadHints {
                    visible: backend.usingController
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    size: win.u(18)
                    textSize: win.u(12)
                    items: [
                        { button: "dpad", text: qsTr("move") },
                        { button: "a", text: qsTr("choose") },
                        { button: "b", text: qsTr("close") }
                    ]
                }
            }
            FocusScope {
                id: setupButton
                objectName: "setupButton"
                implicitWidth: win.u(140)
                implicitHeight: win.u(36)
                activeFocusOnTab: true
                KeyNavigation.tab: closeButton
                KeyNavigation.down: closeButton
                KeyNavigation.right: closeButton
                KeyNavigation.backtab: overGamesRow
                KeyNavigation.up: overGamesRow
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
                implicitWidth: win.u(96)
                implicitHeight: win.u(36)
                activeFocusOnTab: true
                KeyNavigation.tab: keepRow
                KeyNavigation.left: setupButton
                KeyNavigation.backtab: setupButton
                KeyNavigation.up: setupButton
                Keys.onReturnPressed: win.closeRequested()
                Keys.onSpacePressed: win.closeRequested()
                Rectangle {
                    anchors.fill: parent
                    radius: theme.radius
                    color: Qt.alpha(theme.foreground, closeButton.activeFocus ? 0.10 : (closeHover.hovered ? 0.08 : 0.06))
                    border.width: closeButton.activeFocus ? 1 : 0
                    border.color: theme.accent
                }
                Label { anchors.centerIn: parent; text: qsTr("Close") }
                HoverHandler { id: closeHover }
                TapHandler { onTapped: win.closeRequested() }
            }
        }
    }
    }
    }
}
