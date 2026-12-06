import QtQuick
import QtQuick.Controls

// A picture of a controller button, for the hints on screen. It is drawn in the
// theme's colors from plain shapes and one font glyph, so it is crisp at any
// size and follows the theme. Xbox style names the face buttons A B X Y and the
// shoulders LB RB; PlayStation style uses its symbols and L1 R1.
Item {
    id: button

    // a, b, x, y, lb, rb, back, start, dpad or stick
    property string name
    // "xbox" or "playstation"
    property string style: "xbox"
    // The height in pixels.
    property real size: 18

    readonly property bool face: name === "a" || name === "b" || name === "x" || name === "y"
    readonly property bool round: face || name === "dpad" || name === "stick"
    readonly property bool shoulder: name === "lb" || name === "rb"
    readonly property real line: Math.max(1, Math.round(size / 14))
    readonly property color ink: theme.foreground
    readonly property color fill: Qt.alpha(theme.foreground, 0.12)
    readonly property color edge: Qt.alpha(theme.foreground, 0.55)

    implicitWidth: round ? size : (shoulder ? Math.round(size * 1.6) : Math.round(size * 1.5))
    implicitHeight: size
    Accessible.name: name

    readonly property var symbols: ({ a: "✕", b: "○", x: "□", y: "△" })
    readonly property string label: {
        if (face)
            return style === "playstation" ? symbols[name] : name.toUpperCase()
        if (shoulder)
            return style === "playstation" ? (name === "lb" ? "L1" : "R1") : name.toUpperCase()
        return ""
    }

    // A round or pill outline for every kind of button.
    Rectangle {
        anchors.fill: parent
        radius: button.round ? width / 2 : height * 0.32
        color: button.fill
        border.width: button.line
        border.color: button.edge
    }

    // Centered by what is drawn, not by the font's line box, which sits a little
    // off for letters and much more for the PlayStation symbols.
    TextMetrics {
        id: metrics
        text: button.label
        font.family: "monospace"
        font.bold: true
        font.pixelSize: Math.round(button.size * (button.face ? (button.style === "playstation" ? 0.8 : 0.62) : 0.5))
    }
    Text {
        visible: button.label !== ""
        x: Math.round((button.width - metrics.tightBoundingRect.width) / 2 - (metrics.tightBoundingRect.x - metrics.boundingRect.x))
        y: Math.round((button.height - metrics.tightBoundingRect.height) / 2 - (metrics.tightBoundingRect.y - metrics.boundingRect.y))
        text: button.label
        color: button.ink
        font: metrics.font
    }

    // Start: the three lines of a menu.
    Column {
        visible: button.name === "start"
        anchors.centerIn: parent
        spacing: Math.max(1, Math.round(button.size * 0.09))
        Repeater {
            model: 3
            Rectangle { width: Math.round(button.size * 0.5); height: button.line; color: button.ink }
        }
    }

    // Back: two squares, one over the other.
    Item {
        visible: button.name === "back"
        anchors.centerIn: parent
        width: Math.round(button.size * 0.5)
        height: width
        Rectangle {
            x: 0; y: 0; width: parent.width * 0.7; height: width
            color: "transparent"; border.width: button.line; border.color: button.ink
        }
        Rectangle {
            x: parent.width * 0.3; y: parent.height * 0.3; width: parent.width * 0.7; height: width
            color: button.fill; border.width: button.line; border.color: button.ink
        }
    }

    // The D-pad: a plus.
    Item {
        visible: button.name === "dpad"
        anchors.centerIn: parent
        width: Math.round(button.size * 0.55)
        height: width
        Rectangle { anchors.centerIn: parent; width: parent.width; height: Math.max(2, Math.round(button.size * 0.17)); color: button.ink }
        Rectangle { anchors.centerIn: parent; width: Math.max(2, Math.round(button.size * 0.17)); height: parent.height; color: button.ink }
    }

    // A stick: a round cap in the ring.
    Rectangle {
        visible: button.name === "stick"
        anchors.centerIn: parent
        width: Math.round(button.size * 0.42)
        height: width
        radius: width / 2
        color: button.ink
    }
}
