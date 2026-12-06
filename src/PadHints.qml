import QtQuick
import QtQuick.Controls

// A line of hints for a controller: a button picture and what it does, in a
// row. An entry with no text is only a picture, as in "Back + Start".
Row {
    id: hints

    // [{ button: "a", text: qsTr("play") }, ...]
    property var items: []
    property real size: 18
    property real textSize: 14
    property color textColor: theme.subtle

    spacing: Math.round(size * 0.9)
    clip: true

    Repeater {
        model: hints.items
        delegate: Row {
            id: entry
            required property var modelData
            spacing: Math.round(hints.size * 0.35)

            PadButton {
                anchors.verticalCenter: parent.verticalCenter
                name: entry.modelData.button
                style: backend.padStyle
                size: hints.size
            }
            Label {
                visible: entry.modelData.text !== ""
                anchors.verticalCenter: parent.verticalCenter
                text: entry.modelData.text
                color: hints.textColor
                font.pixelSize: hints.textSize
            }
        }
    }
}
