// What a game controller's buttons mean in Omalaunch: each one stands for a
// key the window already understands, so search, the games, the bottom bar and
// the panels all work with a controller without a second set of code. This part
// knows nothing about SDL, so it can be tested.

#pragma once

#include <QList>
#include <Qt>

namespace PadMap {

enum class Button { A, B, X, Y, Back, Start, LeftShoulder, RightShoulder, Up, Down, Left, Right, Other };

struct Press {
    int key = 0;
    Qt::KeyboardModifiers modifiers = Qt::NoModifier;
    // A direction repeats while it is held, like an arrow key.
    bool repeats = false;
};

class Mapper {
public:
    // The keys a change of a button stands for. Nothing when it is let go.
    //   D-pad: arrows        A: Enter        B: Escape       Y: F1 (help)
    //   X: Ctrl+F (search)
    //   Start: Ctrl+,        Back + Start: F11 (couch mode)
    //   LB / RB: Shift+Tab / Tab, to the previous / next area
    QList<Press> button(Button button, bool down);

    // A stick axis, -32768 to 32767. A push past half way is a press of an
    // arrow, and letting it come back past a quarter is the release.
    QList<Press> axis(bool vertical, int value);

    // The arrow still held, to repeat; key is 0 when none is.
    Press held() const;

private:
    QList<Press> direction(int key, bool down);

    bool m_back = false;
    bool m_pad[4] = {false, false, false, false};   // Up, Down, Left, Right
    int m_stick[2] = {0, 0};                        // horizontal, vertical: -1, 0, 1
    int m_held = 0;
};

}
