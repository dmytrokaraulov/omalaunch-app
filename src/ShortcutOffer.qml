import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Asked once, the first time the window opens: a shortcut to open Omalaunch from
// anywhere, for the keyboard, and a word on the controller's hold of Back, which
// works already. Nothing changes until the person says yes.
FocusScope {
    id: offer

    property real zoom: 1
    function u(size) { return Math.round(size * zoom) }
    property string label: "Super + Alt + P"
    property string message: ""

    signal accepted()
    signal dismissed()

    property int current: 0
    function open() { current = 0; message = ""; forceActiveFocus() }
    function activate() { if (current === 0) accepted(); else dismissed() }

    Keys.onLeftPressed: current = 0
    Keys.onRightPressed: current = 1
    Keys.onUpPressed: current = 0
    Keys.onDownPressed: current = 1
    Keys.onTabPressed: current = 1 - current
    Keys.onBacktabPressed: current = 1 - current
    Keys.onReturnPressed: activate()
    Keys.onEnterPressed: activate()
    Keys.onSpacePressed: activate()
    Keys.onEscapePressed: dismissed()
    Keys.onPressed: (event) => event.accepted = true

    Rectangle { anchors.fill: parent; color: Qt.alpha(theme.background, 0.85) }
    MouseArea { anchors.fill: parent }

    component OfferButton: Rectangle {
        id: button
        property string text
        property bool marked: false
        signal pressed()
        implicitWidth: offer.u(150)
        implicitHeight: offer.u(36)
        radius: theme.radius
        color: Qt.alpha(theme.foreground, marked ? 0.10 : (hover.hovered ? 0.08 : 0.06))
        border.width: marked ? 1 : 0
        border.color: theme.accent
        Label { anchors.centerIn: parent; text: button.text; font.pixelSize: offer.u(14) }
        HoverHandler { id: hover }
        TapHandler { onTapped: button.pressed() }
    }

    Control {
        anchors.fill: parent
        font.pixelSize: offer.u(14)

        Rectangle {
            width: Math.min(parent.width - offer.u(32), offer.u(560))
            height: content.implicitHeight + offer.u(40)
            anchors.centerIn: parent
            radius: theme.radius
            color: theme.surface
            border.color: theme.accent
            border.width: 1

            ColumnLayout {
                id: content
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: offer.u(20) }
                spacing: offer.u(10)

                Label { text: qsTr("Open Omalaunch from anywhere"); font.bold: true; font.pixelSize: offer.u(16) }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("On the keyboard: press %1. It is added to your Hyprland key bindings, and Settings can take it away again.").arg(offer.label)
                    wrapMode: Text.WordWrap
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: offer.u(10)
                    PadButton { name: "back"; style: backend.padStyle; size: offer.u(22) }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("On a controller: hold Back for half a second. That works already; nothing to add.")
                        wrapMode: Text.WordWrap
                    }
                }
                Label {
                    Layout.fillWidth: true
                    visible: offer.message !== ""
                    text: offer.message
                    color: theme.accent
                    wrapMode: Text.WordWrap
                }
                RowLayout {
                    Layout.topMargin: offer.u(6)
                    Layout.alignment: Qt.AlignRight
                    spacing: offer.u(10)
                    OfferButton {
                        text: qsTr("Add shortcut")
                        marked: offer.activeFocus && offer.current === 0
                        onPressed: { offer.current = 0; offer.accepted() }
                    }
                    OfferButton {
                        text: qsTr("Not now")
                        marked: offer.activeFocus && offer.current === 1
                        onPressed: { offer.current = 1; offer.dismissed() }
                    }
                }
            }
        }
    }
}
