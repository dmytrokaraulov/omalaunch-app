import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The shops Omalaunch knows, what state each is in, and a button for what can
// be done about it. It covers the games window; Esc closes it. Nothing here is
// required: a shop someone does not use can simply be left alone.
FocusScope {
    id: panel

    signal closeRequested()

    // Drawn at the size it is meant to be, not scaled up afterwards: a scaled
    // picture goes soft and jagged on the software renderer.
    property real zoom: 1
    function u(size) { return Math.round(size * zoom) }

    signal settingsRequested()

    // The buttons that can take the keys, top to bottom, the Close button last.
    property int current: 0
    readonly property var shops: backend.shops
    readonly property var actionable: shops.filter(shop => shop.action !== "")
    readonly property int count: actionable.length + 1
    onCountChanged: current = Math.min(current, count - 1)

    function activate(index) {
        if (index >= actionable.length) {
            panel.closeRequested()
            return
        }
        const shop = actionable[index]
        if (shop.action === "install") backend.installShop(shop.id)
        else if (shop.action === "open") backend.openStore(shop.id)
        else panel.settingsRequested()
    }
    function step(by) { current = (current + by + count) % count }

    // Up and Down stop at the ends, so a held stick does not spin round; Tab goes round.
    Keys.onUpPressed: current = Math.max(0, current - 1)
    Keys.onDownPressed: current = Math.min(count - 1, current + 1)
    Keys.onTabPressed: (event) => step(event.modifiers & Qt.ShiftModifier ? -1 : 1)
    Keys.onBacktabPressed: step(-1)
    Keys.onReturnPressed: activate(current)
    Keys.onEnterPressed: activate(current)
    Keys.onSpacePressed: activate(current)
    Keys.onEscapePressed: panel.closeRequested()
    // Typing belongs to the search line, which is behind this.
    Keys.onPressed: (event) => event.accepted = true

    Rectangle { anchors.fill: parent; color: theme.background }
    MouseArea { anchors.fill: parent }

    component PanelButton: Rectangle {
        id: button
        property string text
        property bool marked: false
        signal pressed()
        implicitWidth: panel.u(110)
        implicitHeight: panel.u(36)
        radius: theme.radius
        color: Qt.alpha(theme.foreground, marked ? 0.10 : (hover.hovered ? 0.08 : 0.06))
        border.width: marked ? 1 : 0
        border.color: theme.accent
        Label { anchors.centerIn: parent; text: button.text }
        HoverHandler { id: hover }
        TapHandler { onTapped: button.pressed() }
    }

    Control {
        anchors.fill: parent
        font.pixelSize: panel.u(14)
    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - panel.u(48), panel.u(620))
        spacing: panel.u(10)

        Label { text: qsTr("Set up your shops"); font.pixelSize: panel.u(18); font.bold: true }
        Label {
            Layout.fillWidth: true
            text: qsTr("Omalaunch shows the games installed in these. Set up only the ones you use.")
            color: theme.subtle
            wrapMode: Text.WordWrap
        }

        Repeater {
            model: panel.shops
            delegate: Rectangle {
                id: row
                required property var modelData
                readonly property int slot: panel.actionable.findIndex(shop => shop.id === modelData.id)
                Layout.fillWidth: true
                implicitHeight: panel.u(60)
                radius: theme.radius
                color: Qt.alpha(theme.foreground, 0.04)
                RowLayout {
                    anchors { fill: parent; leftMargin: panel.u(14); rightMargin: panel.u(12) }
                    spacing: panel.u(14)
                    // Drawn like the buttons in the bottom bar: a glyph in the
                    // theme's text color, else the icon theme's picture, else
                    // the shop's first letter.
                    Item {
                        // As tall as the name and status beside it, so the room
                        // above and below matches the room to the left.
                        implicitWidth: panel.u(32)
                        implicitHeight: panel.u(32)
                        readonly property bool hasGlyph: row.modelData.glyph !== ""
                        readonly property bool hasIcon: !hasGlyph && row.modelData.icon !== ""
                        Label {
                            anchors.centerIn: parent
                            visible: !parent.hasIcon
                            text: parent.hasGlyph ? row.modelData.glyph : row.modelData.name.charAt(0)
                            font.family: parent.hasGlyph ? backend.glyphFont : "monospace"
                            font.pixelSize: panel.u(parent.hasGlyph ? 32 : 20)
                        }
                        ToolButton {
                            anchors.fill: parent
                            visible: parent.hasIcon
                            enabled: false
                            padding: 0
                            background: null
                            display: AbstractButton.IconOnly
                            icon.name: row.modelData.icon
                            icon.width: panel.u(30)
                            icon.height: panel.u(30)
                            icon.color: "transparent"
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: panel.u(2)
                        Label { text: row.modelData.name }
                        Label {
                            Layout.fillWidth: true
                            text: row.modelData.status
                            color: row.modelData.ready ? theme.accent : theme.subtle
                            font.pixelSize: panel.u(12)
                            elide: Text.ElideRight
                        }
                    }
                    PanelButton {
                        visible: row.modelData.action !== ""
                        text: row.modelData.actionText
                        marked: panel.activeFocus && panel.current === row.slot
                        onPressed: { panel.current = row.slot; panel.activate(row.slot) }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: panel.u(8)
            Item {
                Layout.fillWidth: true
                implicitHeight: panel.u(22)
                readonly property bool pad: backend.usingController && !backend.status
                Label {
                    anchors.fill: parent
                    verticalAlignment: Text.AlignVCenter
                    visible: !parent.pad
                    text: backend.status ? backend.status : qsTr("F5 checks again, Esc closes")
                    color: theme.subtle
                    font.pixelSize: panel.u(12)
                    elide: Text.ElideRight
                }
                PadHints {
                    visible: parent.pad
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    size: panel.u(18)
                    textSize: panel.u(12)
                    items: [
                        { button: "a", text: qsTr("choose") },
                        { button: "b", text: qsTr("close") }
                    ]
                }
            }
            PanelButton {
                text: qsTr("Close")
                marked: panel.activeFocus && panel.current === panel.actionable.length
                onPressed: panel.closeRequested()
            }
        }
    }
    }
}
