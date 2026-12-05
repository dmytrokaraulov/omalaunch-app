import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    // A fixed size is what makes Hyprland (and most tiling compositors) open the
    // window floating and centered, like Omarchy's own apps, with no window rule
    // for the user to add. It shrinks to fit small screens.
    readonly property int fixedWidth: Math.min(1100, Math.round(Screen.desktopAvailableWidth * 0.9))
    readonly property int fixedHeight: Math.min(760, Math.round(Screen.desktopAvailableHeight * 0.9))
    width: fixedWidth
    height: fixedHeight
    // Couch mode takes the whole screen, so the fixed size is let go then.
    minimumWidth: couch ? 0 : fixedWidth
    maximumWidth: couch ? 16777215 : fixedWidth
    minimumHeight: couch ? 0 : fixedHeight
    maximumHeight: couch ? 16777215 : fixedHeight
    visible: true

    // Couch mode: full screen, with everything large enough to be read from a
    // sofa. Sizes follow the screen, so a TV at any resolution looks the same.
    property bool couch: false
    readonly property real zoom: couch ? Math.max(1.4, Screen.height / 720) : 1
    function px(size) { return Math.round(size * zoom) }
    // Labels and controls inherit this; outside couch mode the style's own size stays.
    Binding { target: win; property: "font.pixelSize"; value: win.px(14); when: win.couch }
    function applyCouch() {
        if (couch) {
            showFullScreen()
        } else {
            showNormal()
            width = fixedWidth
            height = fixedHeight
        }
        Qt.callLater(grid.reveal)
    }
    onCouchChanged: { backend.note("couch mode " + (couch ? "on" : "off")); applyCouch() }
    title: qsTr("Games")
    color: theme.background

    // The system's monospace font, which Omarchy sets for its own bar and menus
    // (`omarchy font set`). Every Label and Control below inherits it.
    font.family: "monospace"

    // Everything is painted from the Omarchy theme, and follows it live.
    Material.theme: theme.dark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    // The setup panel comes up by itself only when there is nothing to show.
    property bool setupVisible: false
    function openSetup() {
        backend.reload()
        helpVisible = false
        setupVisible = true
        setup.current = 0
        setup.forceActiveFocus()
    }
    function closeSetup() {
        setupVisible = false
        backend.note("setup closed")
        grid.forceActiveFocus()
    }

    // What the window does goes in the log too.
    onVisibleChanged: backend.note("window " + (visible ? "shown" : "hidden"))
    // The time to the first picture, which is what a person waits for.
    property bool firstFrame: true
    onFrameSwapped: if (firstFrame) { firstFrame = false; backend.frameShown() }
    onActiveChanged: {
        backend.note("window " + (active ? "focused" : "lost focus"))
        if (!active) return
        // Coming back from an installer or a shop: look again.
        if (setupVisible) { backend.reload(); setup.forceActiveFocus() }
        else ensureFocus()
    }
    onSetupVisibleChanged: if (setupVisible) backend.note("setup opened")
    onHelpVisibleChanged: backend.note("help " + (helpVisible ? "opened" : "closed"))

    // Closing the window (Super+W, the close button) ends the app, as it does for
    // Omarchy's own apps. While a Battle.net game runs the window is destroyed,
    // not closed, so this never ends that supervision. The one exception is a
    // Battle.net kept ready for the next game: the app still has to stop it, so
    // closing then only removes the window (see leave()).
    //
    // Qt.quit() asks every window to close, which comes back here; `quitting`
    // lets that second round through instead of refusing it forever.
    property bool quitting: false
    onClosing: function(close) {
        if (win.quitting)
            return
        if (backend.keeping()) {
            close.accepted = false
            win.leaveRequested()
        } else {
            win.quitting = true
            Qt.callLater(Qt.quit)
        }
    }

    // Leaving ends the app, unless it still has to stop a Battle.net it keeps
    // ready for the next game: then only the window goes, and the app waits.
    signal leaveRequested()
    function leave() {
        if (backend.keeping()) {
            win.leaveRequested()
        } else {
            win.quitting = true
            Qt.quit()
        }
    }

    // Whatever happened to the focus, the arrow keys must always find the games:
    // when the window gets focus and neither the search nor the grid holds it,
    // the grid takes it.
    function ensureFocus() {
        if (!search.activeFocus && !grid.activeFocus && !bar.activeFocus)
            grid.forceActiveFocus()
    }

    // The screen is three regions in a loop: the search line on top, the games,
    // and the bottom bar with the shops and the settings. Down and Up walk the
    // loop one way and the other, and Tab and Shift+Tab walk it from anywhere.
    // Leaving the games for the bar remembers the column, so Up comes back to
    // the same card in the last row.
    property int barColumn: 0
    function goToSearch() { search.forceActiveFocus() }
    function goToGames() { grid.forceActiveFocus() }
    function goToBar() {
        barColumn = grid.currentIndex >= 0 ? grid.currentIndex % grid.columns : 0
        bar.current = Math.min(bar.current, bar.count - 1)
        bar.forceActiveFocus()
    }
    // Tab goes games, shops, settings, search: the shops and the settings are two
    // stops of their own, though Left and Right also walk across both.
    function goToShops() {
        barColumn = grid.currentIndex >= 0 ? grid.currentIndex % grid.columns : 0
        bar.current = bar.shops > 0 ? Math.min(bar.lastShop, bar.shops - 1) : 0
        bar.forceActiveFocus()
    }
    function goToSettings() {
        bar.current = bar.shops
        bar.forceActiveFocus()
    }
    function goToLastRow() {
        if (grid.count > 0) {
            const lastRowStart = Math.floor((grid.count - 1) / grid.columns) * grid.columns
            grid.currentIndex = Math.min(grid.count - 1, lastRowStart + barColumn)
        }
        grid.forceActiveFocus()
    }

    // The settings window is made when asked for and destroyed when closed. It
    // belongs to this window, so it goes away with it.
    // What a bar button looks like when it has the keys: the stronger fill and thin
    // accent border the search line gets, so focus reads the same everywhere.
    component FocusMark: Rectangle {
        property bool active: false
        anchors.fill: parent
        radius: theme.radius
        color: Qt.alpha(theme.foreground, active ? 0.10 : 0)
        border.width: active ? 1 : 0
        border.color: theme.accent
    }

    property var settingsWindow: null
    Component { id: settingsComponent; SettingsWindow {} }
    function openSettings() {
        if (settingsWindow) {
            settingsWindow.raise()
            settingsWindow.requestActivate()
            return
        }
        backend.note("settings opened")
        settingsWindow = settingsComponent.createObject(win, { "transientParent": win })
        settingsWindow.setupRequested.connect(function() {
            win.settingsWindow.close()
            Qt.callLater(win.openSetup)
        })
        settingsWindow.visibleChanged.connect(function() {
            if (win.settingsWindow && !win.settingsWindow.visible) {
                backend.note("settings closed")
                win.settingsWindow.destroy()
                win.settingsWindow = null
            }
        })
    }

    function bringBack() {
        if (win.couch) win.showFullScreen(); else win.show()
        win.raise(); win.requestActivate()
    }

    // Typing never needs a shortcut key: any letter goes to the search box.
    Shortcut { sequence: "Ctrl+Q"; context: Qt.ApplicationShortcut; onActivated: { win.quitting = true; Qt.quit() } }
    // Qt counts the settings window as part of this one for shortcuts, so while it
    // is open these two step aside and its own Escape closes only it.
    Shortcut { sequence: "F1"; context: Qt.WindowShortcut; enabled: !win.settingsWindow && !win.setupVisible; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Ctrl+,"; context: Qt.WindowShortcut; onActivated: win.openSettings() }
    Shortcut { sequence: "F11"; context: Qt.WindowShortcut; enabled: !win.settingsWindow; onActivated: win.couch = !win.couch }
    Shortcut { sequence: "F5"; context: Qt.ApplicationShortcut; onActivated: backend.reload() }
    // Escape peels one layer off at a time, like Omarchy's own launcher: the help,
    // then the search text, then the app.
    Shortcut {
        sequence: "Escape"
        context: Qt.WindowShortcut
        enabled: !win.settingsWindow
        onActivated: {
            if (win.helpVisible) win.helpVisible = false
            else if (win.setupVisible) win.closeSetup()
            else if (search.text.length > 0) search.text = ""
            else win.leave()
        }
    }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        // Like the Omarchy menu: start typing anywhere and the letters land
        // in the search box. Keys the grid does not use bubble up to here.
        Keys.onPressed: (event) => {
            // An arrow key that reaches here means no list has the focus: give
            // it back to the games instead of leaving the keys dead.
            if (!win.helpVisible && !search.activeFocus && !grid.activeFocus && !bar.activeFocus
                    && (event.key === Qt.Key_Up || event.key === Qt.Key_Down
                        || event.key === Qt.Key_Left || event.key === Qt.Key_Right)) {
                grid.forceActiveFocus()
                event.accepted = true
                return
            }
            const printable = event.text.length > 0 && event.text.charCodeAt(0) >= 32
            const command = event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)
            if (win.helpVisible || !printable || command || search.activeFocus)
                return
            search.forceActiveFocus()
            search.text += event.text
            search.cursorPosition = search.length
            event.accepted = true
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: win.px(16)
            spacing: win.px(12)

            RowLayout {
                Layout.fillWidth: true
                // The cards sit 8 px inside their grid cells; the search line and the
                // hint below line up with the card edges, not with the grid cells.
                Layout.leftMargin: win.px(8)
                Layout.rightMargin: win.px(8)
                spacing: 12

                // The search line looks like the one in Omarchy's app launcher: a flat
                // box tinted with the text color, in the menu's monospace font.
                Rectangle {
                    id: searchBox
                    Layout.fillWidth: true
                    Layout.preferredHeight: win.px(40)
                    radius: theme.radius
                    // Like Omarchy's own text fields: a stronger fill and a thin
                    // accent border show that the search line has the keys.
                    color: Qt.alpha(theme.foreground, search.activeFocus ? 0.10 : 0.06)
                    border.width: search.activeFocus ? 1 : 0
                    border.color: theme.accent

                    // A TextInput, not a Text, so input methods (fcitx5) can compose into it.
                    TextInput {
                        id: search
                        objectName: "search"
                        anchors {
                            left: parent.left; right: parent.right
                            verticalCenter: parent.verticalCenter
                            leftMargin: 12; rightMargin: 12
                        }
                        color: theme.foreground
                        font.family: "monospace"
                        font.pixelSize: win.px(16)
                        clip: true
                        selectByMouse: false
                        text: backend.filter
                        onTextChanged: { backend.filter = text; grid.currentIndex = 0 }

                        // Like the Omarchy menu, typing only appends: the caret stays
                        // hidden at the end and Backspace takes letters away.
                        cursorDelegate: Item {}
                        onCursorPositionChanged: if (cursorPosition !== length) cursorPosition = length
                        onSelectedTextChanged: if (selectedText) deselect()

                        Text {
                            anchors.fill: parent
                            visible: search.text.length === 0 && search.preeditText.length === 0
                            text: qsTr("Search games…")
                            color: theme.foreground
                            opacity: 0.58
                            font: search.font
                            elide: Text.ElideRight
                        }

                        // Enter plays the selected game, as in the Omarchy menu. Down
                        // or Tab moves into the games to pick one with the arrows.
                        // Escape is handled for the whole window, above.
                        // Down or Tab goes to the games, Up or Shift+Tab to the bottom bar;
                        // the games' first row and the bar's Down come here. Left and
                        // Right have nothing to move in a search line, so they do nothing.
                        Keys.onDownPressed: win.goToGames()
                        Keys.onTabPressed: (event) => { if (event.modifiers & Qt.ShiftModifier) win.goToSettings(); else win.goToGames() }
                        Keys.onUpPressed: win.goToBar()
                        Keys.onBacktabPressed: win.goToSettings()
                        Keys.onReturnPressed: backend.launch(grid.currentIndex)
                    }
                }

                Label {
                    text: qsTr("%n games", "", backend.count)
                    color: theme.subtle
                }
            }

            // The games, in rows that are as tall as their longest name needs, as a
            // CSS flex row would be. GridView gives every cell one height, so this
            // is a Grid, and it does the keys and the scrolling itself.
            Flickable {
                id: grid
                objectName: "games"
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                focus: true
                boundsBehavior: Flickable.StopAtBounds
                contentWidth: width
                contentHeight: cards.height

                property int currentIndex: 0
                readonly property int count: repeater.count
                // Whole columns that fill the width, so the grid has no ragged edge.
                readonly property int columns: Math.max(1, Math.floor(width / win.px(200)))
                readonly property int cellWidth: Math.floor(width / columns)

                // Bumped when a name's height changes, so the rows measure again.
                property int measured: 0
                function nameHeight(row) {
                    let tallest = 0
                    for (let i = row * columns; i < Math.min(count, (row + 1) * columns); ++i) {
                        const card = repeater.itemAt(i)
                        if (card) tallest = Math.max(tallest, card.nameNeeds)
                    }
                    return tallest
                }

                // Scrolls just far enough for the selected card to be whole.
                function reveal() {
                    cards.forceLayout()
                    const card = repeater.itemAt(currentIndex)
                    if (!card) return
                    if (card.y < contentY) contentY = card.y
                    else if (card.y + card.height > contentY + height) contentY = card.y + card.height - height
                    contentY = Math.max(0, Math.min(contentY, contentHeight - height))
                }
                onCurrentIndexChanged: reveal()
                onHeightChanged: Qt.callLater(reveal)
                onContentHeightChanged: Qt.callLater(reveal)
                function move(by) {
                    const next = currentIndex + by
                    if (next >= 0 && next < count) currentIndex = next
                }
                Connections {
                    target: backend.games
                    function onModelReset() { grid.currentIndex = 0; grid.contentY = 0 }
                }

                Keys.onReturnPressed: backend.launch(currentIndex)
                Keys.onSpacePressed: backend.launch(currentIndex)
                Keys.onLeftPressed: move(-1)
                Keys.onRightPressed: move(1)
                // Up from the first row goes to the search box.
                Keys.onUpPressed: { if (currentIndex < columns) win.goToSearch(); else move(-columns) }
                // Down from the last row, where no card is below, goes to the bar.
                Keys.onDownPressed: { if (count === 0 || currentIndex + columns >= count) win.goToBar(); else move(columns) }
                // Shift+Tab arrives as Backtab on most keyboards, as Tab with Shift on others.
                Keys.onTabPressed: (event) => { if (event.modifiers & Qt.ShiftModifier) win.goToSearch(); else win.goToShops() }
                Keys.onBacktabPressed: win.goToSearch()

                ScrollBar.vertical: ScrollBar {}

                Grid {
                    id: cards
                    columns: grid.columns

                    Repeater {
                        id: repeater
                        model: backend.games
                        onItemAdded: grid.measured++
                        onItemRemoved: grid.measured++

                        delegate: Item {
                            id: cell
                            objectName: "card" + index
                            required property int index
                            required property string name
                            required property string store
                            required property string cover

                            readonly property int gap: win.px(8)      // around the card
                            readonly property int inset: win.couch ? win.px(4) : 3   // around the picture
                            readonly property int padding: win.px(10) // above and below the name
                            readonly property int artHeight: Math.round((width - 2 * (gap + inset)) * 1.5)
                            readonly property real nameNeeds: title.implicitHeight
                            onNameNeedsChanged: grid.measured++
                            readonly property real nameRoom: {
                                grid.measured
                                return Math.max(nameNeeds, grid.nameHeight(Math.floor(index / grid.columns)))
                            }
                            // Covers are only held for the rows on screen and next to it.
                            readonly property bool near: y + height > grid.contentY - grid.height
                                                         && y < grid.contentY + 2 * grid.height
                            readonly property bool selected: grid.currentIndex === index

                            width: grid.cellWidth
                            height: 2 * gap + inset + artHeight + 2 * padding + Math.ceil(nameRoom)

                            Rectangle {
                                anchors.fill: parent
                                anchors.margins: cell.gap
                                radius: theme.radius
                                color: theme.surface
                                // Thicker in couch mode, to be found from across the room.
                                border.width: cell.selected && grid.activeFocus ? (win.couch ? win.px(4) : 2) : 0
                                border.color: theme.accent

                                // The cover when there is one, otherwise the name's first letter.
                                Item {
                                    id: art
                                    anchors { top: parent.top; left: parent.left; right: parent.right; margins: cell.inset }
                                    height: cell.artHeight
                                    clip: true

                                    Rectangle {
                                        anchors.fill: parent
                                        color: theme.selection
                                        visible: image.status !== Image.Ready
                                        Label {
                                            anchors.centerIn: parent
                                            text: cell.name.charAt(0).toUpperCase()
                                            font.pixelSize: win.px(64)
                                            color: theme.subtle
                                        }
                                    }
                                    Image {
                                        id: image
                                        anchors.fill: parent
                                        source: cell.cover && cell.near ? "file://" + cell.cover : ""
                                        fillMode: Image.PreserveAspectCrop
                                        asynchronous: true
                                        sourceSize.width: win.px(400)
                                    }
                                }

                                // In the middle of the room under the picture, so there is
                                // as much space above the name as below it.
                                Label {
                                    id: title
                                    anchors { left: parent.left; right: parent.right; leftMargin: cell.gap; rightMargin: cell.gap }
                                    y: art.y + art.height + (parent.height - art.y - art.height - height) / 2
                                    text: cell.name
                                    color: theme.foreground
                                    wrapMode: Text.WordWrap
                                    maximumLineCount: 3
                                    elide: Text.ElideRight
                                    font.pixelSize: win.px(12)
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: { grid.currentIndex = cell.index; grid.forceActiveFocus() }
                                onDoubleClicked: backend.launch(cell.index)
                            }
                        }
                    }
                }

                Label {
                    parent: grid
                    anchors.centerIn: parent
                    visible: grid.count === 0
                    color: theme.subtle
                    text: backend.filter ? qsTr("No games match")
                                         : qsTr("No installed games found. Set up shops in the settings (Ctrl+,).")
                }
            }

            // The bottom bar: the shops installed here on the left, to open one on
            // its own; the settings on the right. It is a region of its own for the
            // keyboard: Left and Right pick, Enter opens, Up goes back to the games,
            // Down on to the search line.
            FocusScope {
                id: bar
                objectName: "bar" + current
                Layout.fillWidth: true
                Layout.leftMargin: win.px(8)
                Layout.rightMargin: win.px(8)
                implicitHeight: win.px(34)

                // The buttons in order: every shop, then the settings.
                readonly property int count: backend.stores.length + 1
                readonly property int shops: backend.stores.length
                property int current: 0
                // The shop that had the keys last, where Tab comes back to.
                property int lastShop: 0
                onCurrentChanged: if (current < shops) lastShop = current
                function activate() {
                    if (current < backend.stores.length) backend.openStore(backend.stores[current].id)
                    else win.openSettings()
                }
                Keys.onLeftPressed: current = Math.max(0, current - 1)
                Keys.onRightPressed: current = Math.min(count - 1, current + 1)
                Keys.onReturnPressed: activate()
                Keys.onEnterPressed: activate()
                Keys.onSpacePressed: activate()
                Keys.onUpPressed: win.goToLastRow()
                Keys.onDownPressed: win.goToSearch()
                // Tab: shops, then settings, then search. Shift+Tab: back the same way.
                function forward() { if (current < shops) win.goToSettings(); else win.goToSearch() }
                function backward() {
                    if (current >= shops && shops > 0) current = Math.min(lastShop, shops - 1)
                    else win.goToLastRow()
                }
                Keys.onTabPressed: (event) => { if (event.modifiers & Qt.ShiftModifier) backward(); else forward() }
                Keys.onBacktabPressed: backward()
                onCountChanged: current = Math.min(current, count - 1)

                RowLayout {
                    anchors.fill: parent
                    spacing: win.px(6)

                    Repeater {
                        model: backend.stores
                        delegate: ToolButton {
                            id: storeButton
                            required property var modelData
                            required property int index
                            // The bar holds the keyboard focus, not the button, so a
                            // click never takes the keys away from the games.
                            focusPolicy: Qt.NoFocus
                            implicitWidth: win.px(34)
                            implicitHeight: win.px(34)
                            padding: 0
                            // The glyph's left edge lines up with the cards' edge, not the
                            // edge of the button around it.
                            Layout.leftMargin: index === 0 ? -win.px(8) : 0
                            // In order of preference: a brand glyph from the Nerd Font, which
                            // takes the theme's text color like Omarchy's own icons; the
                            // icon theme's picture; the shop's first letter.
                            readonly property bool hasGlyph: modelData.glyph !== ""
                            text: hasGlyph ? modelData.glyph : modelData.name.charAt(0)
                            font.family: hasGlyph ? backend.glyphFont : win.font.family
                            font.pixelSize: win.px(hasGlyph ? 18 : 14)
                            icon.name: hasGlyph ? "" : modelData.icon
                            icon.width: win.px(22)
                            icon.height: win.px(22)
                            // Keep the icon's own colors; the Material style would tint it.
                            icon.color: "transparent"
                            display: (hasGlyph || !modelData.icon) ? AbstractButton.TextOnly : AbstractButton.IconOnly
                            ToolTip.visible: hovered
                            ToolTip.delay: 400
                            ToolTip.text: qsTr("Open %1").arg(modelData.name)
                            onClicked: backend.openStore(modelData.id)
                            FocusMark { active: bar.activeFocus && bar.current === storeButton.index }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        Layout.leftMargin: 4
                        text: backend.status ? backend.status : qsTr("Type to search, Enter to play, Esc to close, F1 for help")
                        color: theme.subtle
                        elide: Text.ElideRight
                    }

                    ToolButton {
                        id: settingsButton
                        focusPolicy: Qt.NoFocus
                        implicitWidth: win.px(34)
                        implicitHeight: win.px(34)
                        padding: 0
                        // The glyph's right edge lines up with the last card's edge.
                        Layout.rightMargin: -win.px(8)
                        // Omarchy's own settings icon, the one its menu uses for Setup.
                        text: backend.glyphFont ? "\uE615" : "\u2699"
                        font.family: backend.glyphFont ? backend.glyphFont : win.font.family
                        font.pixelSize: win.px(18)
                        ToolTip.visible: hovered
                        ToolTip.delay: 400
                        ToolTip.text: qsTr("Settings (Ctrl+,)")
                        onClicked: win.openSettings()
                        FocusMark { active: bar.activeFocus && bar.current === backend.stores.length }
                    }
                }
            }
        }
    }

    SetupPanel {
        id: setup
        width: parent.width / win.zoom
        height: parent.height / win.zoom
        scale: win.zoom
        transformOrigin: Item.TopLeft
        visible: win.setupVisible
        onCloseRequested: win.closeSetup()
        onSettingsRequested: win.openSettings()
    }

    Rectangle {
        width: parent.width / win.zoom
        height: parent.height / win.zoom
        scale: win.zoom
        transformOrigin: Item.TopLeft
        visible: win.helpVisible
        color: Qt.alpha(theme.background, 0.85)

        MouseArea { anchors.fill: parent; onClicked: win.helpVisible = false }

        Rectangle {
            anchors.centerIn: parent
            width: Math.min(parent.width - 32, 540)
            height: help.implicitHeight + 40
            radius: theme.radius
            color: theme.surface
            border.color: theme.accent
            border.width: 1

            ColumnLayout {
                id: help
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 20 }
                spacing: 8

                Label { text: qsTr("Shortcuts"); font.bold: true; font.pixelSize: 16 }
                Repeater {
                    model: [
                        [qsTr("Type"), qsTr("Search")],
                        [qsTr("Down, Tab"), qsTr("From search to the games")],
                        [qsTr("Up"), qsTr("From the first row to search")],
                        [qsTr("Tab"), qsTr("Next area: games, shops, settings, search")],
                        [qsTr("Arrows"), qsTr("Move between games")],
                        [qsTr("Enter"), qsTr("Play the selected game")],
                        [qsTr("Escape"), qsTr("Clear search, then quit")],
                        [qsTr("Ctrl+,"), qsTr("Settings")],
                        [qsTr("F5"), qsTr("Rescan games")],
                        [qsTr("F11"), qsTr("Couch mode on or off")],
                        [qsTr("F1"), qsTr("Show or hide this help")],
                        [qsTr("Ctrl+Q"), qsTr("Quit")]
                    ]
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        Label { text: modelData[0]; Layout.preferredWidth: 130; color: theme.accent }
                        Label { text: modelData[1]; Layout.fillWidth: true; elide: Text.ElideRight }
                    }
                }
            }
        }
    }

    Component.onCompleted: {
        if (couch) applyCouch()
        if (backend.installedCount() === 0) {
            setupVisible = true
            setup.forceActiveFocus()
        } else {
            grid.forceActiveFocus()
        }
    }
}
