import QtQuick
import QtQuick.Controls

// A keyboard on the screen, laid out like the ones consoles have, for typing a
// search with a controller: the D-pad moves over the keys and A presses one.
// It looks like the rest of the app: the theme's colors, the monospace font, and
// the same stronger fill with a thin accent border on the key that has the keys.
FocusScope {
    id: kb

    // Drawn at the size it is meant to be, not scaled up afterwards.
    property real zoom: 1
    function u(size) { return Math.round(size * zoom) }

    signal typed(string text)
    signal erased()
    signal cleared()
    signal doneRequested()

    function letters(text) { return text.split("").map(c => ({ label: c, kind: "char", span: 1 })) }
    // Ten columns; the last row has the keys that are not letters.
    readonly property var rows: [
        letters("1234567890"),
        letters("qwertyuiop"),
        letters("asdfghjkl'"),
        letters("zxcvbnm-:."),
        [ { label: qsTr("Space"), kind: "space", span: 4 },
          { label: qsTr("Delete"), kind: "erase", span: 2 },
          { label: qsTr("Clear"), kind: "clear", span: 2 },
          { label: qsTr("Done"), kind: "done", span: 2 } ]
    ]
    property int row: 1
    property int column: 0

    function starts(r) {
        let x = 0
        return rows[r].map(key => { const s = x; x += key.span; return s })
    }
    // Up and Down keep to the same place along the row, though the rows differ.
    function move(by) {
        const target = row + by
        if (target < 0 || target >= rows.length) return
        const centre = starts(row)[column] + rows[row][column].span / 2
        const at = starts(target)
        let best = 0
        for (let i = 0; i < at.length; ++i)
            if (at[i] <= centre) best = i
        row = target
        column = best
    }
    function step(by) { column = Math.max(0, Math.min(rows[row].length - 1, column + by)) }
    function activate() {
        const key = rows[row][column]
        if (key.kind === "char") typed(key.label)
        else if (key.kind === "space") typed(" ")
        else if (key.kind === "erase") erased()
        else if (key.kind === "clear") cleared()
        else doneRequested()
    }
    function open() { row = 1; column = 0; forceActiveFocus() }

    Keys.onLeftPressed: step(-1)
    Keys.onRightPressed: step(1)
    Keys.onUpPressed: move(-1)
    Keys.onDownPressed: move(1)
    Keys.onReturnPressed: activate()
    Keys.onEnterPressed: activate()
    Keys.onPressed: (event) => {
        // A real keyboard still works while this is up.
        const command = event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)
        if (event.key === Qt.Key_Backspace) { kb.erased(); event.accepted = true; return }
        if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) { event.accepted = true; return }
        if (!command && event.text.length > 0 && event.text.charCodeAt(0) >= 32) {
            kb.typed(event.text)
            event.accepted = true
        }
    }

    readonly property int gap: u(6)
    height: content.height + 2 * u(14)

    Rectangle {
        anchors.fill: parent
        radius: theme.radius
        color: theme.surface
        border.color: theme.accent
        border.width: 1
    }
    MouseArea { anchors.fill: parent }

    Column {
        id: content
        x: u(14)
        y: u(14)
        width: kb.width - 2 * u(14)
        spacing: kb.gap

        Repeater {
            model: kb.rows.length
            delegate: Row {
                id: line
                required property int index
                spacing: kb.gap

                Repeater {
                    model: kb.rows[line.index]
                    delegate: Rectangle {
                        id: key
                        required property var modelData
                        required property int index
                        readonly property real unit: (content.width - 9 * kb.gap) / 10
                        readonly property bool marked: kb.activeFocus && kb.row === line.index && kb.column === index
                        width: modelData.span * unit + (modelData.span - 1) * kb.gap
                        height: kb.u(44)
                        radius: theme.radius
                        color: Qt.alpha(theme.foreground, marked ? 0.10 : (hover.hovered ? 0.08 : 0.06))
                        border.width: marked ? 1 : 0
                        border.color: theme.accent

                        Label {
                            anchors.centerIn: parent
                            text: key.modelData.label
                            color: key.modelData.kind === "char" ? theme.foreground : theme.accent
                            font.pixelSize: kb.u(16)
                        }
                        HoverHandler { id: hover }
                        TapHandler {
                            onTapped: { kb.row = line.index; kb.column = key.index; kb.activate() }
                        }
                    }
                }
            }
        }

        Item {
            width: parent.width
            height: kb.u(24)
            Label {
                anchors.fill: parent
                verticalAlignment: Text.AlignVCenter
                visible: !backend.usingController
                text: qsTr("Arrows and Enter, or type · Backspace deletes · Esc closes")
                color: theme.subtle
                font.pixelSize: kb.u(12)
                elide: Text.ElideRight
            }
            PadHints {
                visible: backend.usingController
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                size: kb.u(20)
                textSize: kb.u(12)
                items: [
                    { button: "a", text: qsTr("type") },
                    { button: "x", text: qsTr("delete") },
                    { button: "y", text: qsTr("space") },
                    { button: "start", text: "" },
                    { button: "b", text: qsTr("done") }
                ]
            }
        }
    }
}
