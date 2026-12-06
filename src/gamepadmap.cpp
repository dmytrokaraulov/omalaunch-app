#include "gamepadmap.h"

namespace PadMap {

namespace {

constexpr int Keys[4] = {Qt::Key_Up, Qt::Key_Down, Qt::Key_Left, Qt::Key_Right};

int indexOf(int key) {
    for (int i = 0; i < 4; ++i)
        if (Keys[i] == key)
            return i;
    return -1;
}

}

QList<Press> Mapper::direction(int key, bool down) {
    const int i = indexOf(key);
    if (down) {
        m_held = key;
        return {{key, Qt::NoModifier, true}};
    }
    // Let go: if the held arrow was this one, fall back to another still down.
    if (m_held == key) {
        m_held = 0;
        for (int other = 0; other < 4 && !m_held; ++other)
            if (other != i && (m_pad[other] ||
                               (other < 2 && m_stick[1] == (other == 0 ? -1 : 1)) ||
                               (other >= 2 && m_stick[0] == (other == 2 ? -1 : 1))))
                m_held = Keys[other];
    }
    return {};
}

QList<Press> Mapper::button(Button button, bool down) {
    switch (button) {
    case Button::Up: case Button::Down: case Button::Left: case Button::Right: {
        const int i = int(button) - int(Button::Up);
        m_pad[i] = down;
        return direction(Keys[i], down);
    }
    case Button::Back:
        m_back = down;
        return {};
    default:
        break;
    }
    if (!down)
        return {};
    switch (button) {
    case Button::A: return {{Qt::Key_Return}};
    case Button::B: return {{Qt::Key_Escape}};
    case Button::X: return {{Qt::Key_F, Qt::ControlModifier}};
    case Button::Y: return {{Qt::Key_F1}};
    case Button::Start:
        // Back and Start together switch couch mode, which F11 does.
        return m_back ? QList<Press>{{Qt::Key_F11}} : QList<Press>{{Qt::Key_Comma, Qt::ControlModifier}};
    case Button::LeftShoulder: return {{Qt::Key_Backtab, Qt::ShiftModifier}};
    case Button::RightShoulder: return {{Qt::Key_Tab}};
    default: return {};
    }
}

QList<Press> Mapper::axis(bool vertical, int value) {
    int &state = m_stick[vertical ? 1 : 0];
    int now = state;
    if (value > 16384) now = 1;
    else if (value < -16384) now = -1;
    else if (value > -8192 && value < 8192) now = 0;
    if (now == state)
        return {};
    const int before = state;
    state = now;
    const int minus = vertical ? Qt::Key_Up : Qt::Key_Left;
    const int plus = vertical ? Qt::Key_Down : Qt::Key_Right;
    if (before != 0)
        direction(before < 0 ? minus : plus, false);
    if (now != 0)
        return direction(now < 0 ? minus : plus, true);
    return {};
}

Press Mapper::held() const {
    return {m_held, Qt::NoModifier, m_held != 0};
}

}
