#include "gamepad.h"

#include <QGuiApplication>
#include <QWindow>
#include <qpa/qwindowsysteminterface.h>

#include <SDL3/SDL.h>

#include "logging.h"

namespace {

PadMap::Button buttonOf(int sdl) {
    switch (sdl) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return PadMap::Button::A;
    case SDL_GAMEPAD_BUTTON_EAST: return PadMap::Button::B;
    case SDL_GAMEPAD_BUTTON_WEST: return PadMap::Button::X;
    case SDL_GAMEPAD_BUTTON_NORTH: return PadMap::Button::Y;
    case SDL_GAMEPAD_BUTTON_BACK: return PadMap::Button::Back;
    case SDL_GAMEPAD_BUTTON_START: return PadMap::Button::Start;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return PadMap::Button::LeftShoulder;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return PadMap::Button::RightShoulder;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return PadMap::Button::Up;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return PadMap::Button::Down;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return PadMap::Button::Left;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return PadMap::Button::Right;
    default: return PadMap::Button::Other;
    }
}

QString textOf(const PadMap::Press &press) {
    if (press.modifiers & Qt::ControlModifier)
        return {};
    switch (press.key) {
    case Qt::Key_Return: return QStringLiteral("\r");
    case Qt::Key_Escape: return QStringLiteral("\x1b");
    case Qt::Key_Tab: return QStringLiteral("\t");
    default: return {};
    }
}

}

Gamepad::Gamepad(QObject *parent) : QObject(parent) {
    m_poll.setInterval(16);
    connect(&m_poll, &QTimer::timeout, this, &Gamepad::poll);
    m_repeat.setSingleShot(true);
    connect(&m_repeat, &QTimer::timeout, this, &Gamepad::repeat);
}

Gamepad::~Gamepad() {
    if (m_started)
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

bool Gamepad::start() {
    // Events keep coming while no Omalaunch window has the focus; the window
    // checks that itself, and the controller's own hotkey needs them.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    // Only the kernel's own driver is read. SDL's HID drivers would switch
    // PlayStation and Switch controllers into modes of their own, which a
    // launcher listening in the background has no business doing to a pad that
    // a game is using; the kernel gives the same buttons.
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        qCWarning(lcApp) << "game controllers are off, SDL did not start:" << SDL_GetError();
        return false;
    }
    m_started = true;
    // Controllers already connected arrive as events, so they are opened below.
    m_poll.start();
    qCInfo(lcApp) << "game controllers: SDL" << SDL_GetVersion();
    return true;
}

void Gamepad::poll() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_EVENT_GAMEPAD_ADDED: {
            const SDL_JoystickID id = event.gdevice.which;
            if (SDL_Gamepad *pad = SDL_OpenGamepad(id)) {
                ++m_count;
                const QString what = QString::fromUtf8(SDL_GetGamepadName(pad)) + " (type " + QString::number(int(SDL_GetGamepadType(pad))) + ")";
                qCInfo(lcApp) << "controller connected:" << what;
                emit connectedChanged(what, true);
            } else
                qCWarning(lcApp) << "controller could not be opened:" << SDL_GetError();
            break;
        }
        case SDL_EVENT_GAMEPAD_REMOVED: {
            if (SDL_Gamepad *pad = SDL_GetGamepadFromID(event.gdevice.which)) {
                const QString what = QString::fromUtf8(SDL_GetGamepadName(pad));
                qCInfo(lcApp) << "controller disconnected:" << what;
                SDL_CloseGamepad(pad);
                m_count = qMax(0, m_count - 1);
                emit connectedChanged(what, false);
            }
            break;
        }
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP: {
            const bool down = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
            qCDebug(lcApp) << "controller button" << event.gbutton.button << (down ? "down" : "up");
            noteStyle(event.gbutton.which);
            emit buttonChanged(event.gbutton.button, down);
            if (!m_sendKeys)
                break;
            if (down)
                emit used();
            const auto presses = m_mapper.button(buttonOf(event.gbutton.button), down);
            for (const auto &press : presses) {
                send(press);
                if (press.repeats)
                    m_repeat.start(400);
            }
            if (!down && m_mapper.held().key == 0)
                m_repeat.stop();
            break;
        }
        case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
            const int axis = event.gaxis.axis;
            noteStyle(event.gaxis.which);
            if (!m_sendKeys)
                break;
            if (axis != SDL_GAMEPAD_AXIS_LEFTX && axis != SDL_GAMEPAD_AXIS_LEFTY)
                break;
            const auto presses = m_mapper.axis(axis == SDL_GAMEPAD_AXIS_LEFTY, event.gaxis.value);
            if (!presses.isEmpty())
                emit used();
            for (const auto &press : presses) {
                send(press);
                m_repeat.start(400);
            }
            if (presses.isEmpty() && m_mapper.held().key == 0)
                m_repeat.stop();
            break;
        }
        default:
            break;
        }
    }
}

void Gamepad::noteStyle(unsigned int joystick) {
    switch (SDL_GetGamepadTypeForID(joystick)) {
    case SDL_GAMEPAD_TYPE_PS3:
    case SDL_GAMEPAD_TYPE_PS4:
    case SDL_GAMEPAD_TYPE_PS5:
        m_style = "playstation";
        break;
    default:
        m_style = "xbox";
        break;
    }
}

void Gamepad::repeat() {
    const auto held = m_mapper.held();
    if (held.key == 0)
        return;
    send(held, true);
    m_repeat.start(110);
}

void Gamepad::send(const PadMap::Press &press, bool autoRepeat) {
    QWindow *window = QGuiApplication::focusWindow();
    if (!window)
        return;
    m_sending = true;
    const QString text = textOf(press);
    QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(
        window, QEvent::KeyPress, press.key, press.modifiers, text, autoRepeat);
    QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(
        window, QEvent::KeyRelease, press.key, press.modifiers, text, autoRepeat);
    m_sending = false;
}
