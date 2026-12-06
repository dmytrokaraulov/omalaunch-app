// Game controllers, through SDL: its database knows the buttons of most of them
// in every mode they have. In the window, pressing a button sends the key it
// stands for (see gamepadmap.h) to the window that has the keyboard; the
// background hotkey and the diagnostics only listen.

#pragma once

#include <QObject>
#include <QTimer>

#include "gamepadmap.h"

class Gamepad : public QObject {
    Q_OBJECT

public:
    explicit Gamepad(QObject *parent = nullptr);
    ~Gamepad() override;

    // False when SDL could not start; the app then works without controllers.
    bool start();
    // True while a key made from a button is being delivered, so it is not
    // taken for the keyboard.
    bool sending() const { return m_sending; }
    // Whether buttons become keys for the focused window (on by default).
    void setSendKeys(bool on) { m_sendKeys = on; }
    // "xbox" or "playstation", by the controller that was used last; any other
    // kind, and one SDL does not know, is drawn as an Xbox one.
    QString style() const { return m_style; }
    // How many game controllers are connected.
    int count() const { return m_count; }

signals:
    // A controller button was pressed.
    void used();
    // Any change of a button, by SDL's number, for the hotkey and diagnostics.
    void buttonChanged(int button, bool down);
    // A controller came or went; the text says which.
    void connectedChanged(const QString &description, bool connected);

private:
    void poll();
    void send(const PadMap::Press &press, bool autoRepeat = false);
    void repeat();
    void noteStyle(unsigned int joystick);

    QTimer m_poll;
    QTimer m_repeat;
    PadMap::Mapper m_mapper;
    bool m_started = false;
    bool m_sending = false;
    bool m_sendKeys = true;
    int m_count = 0;
    QString m_style = "xbox";
};
