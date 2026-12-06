// Game controllers, through SDL: its database knows the buttons of most of them
// in every mode they have. Pressing a button sends the key it stands for (see
// gamepadmap.h) to the window that has the keyboard.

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

signals:
    // A controller button was pressed.
    void used();

private:
    void poll();
    void send(const PadMap::Press &press, bool autoRepeat = false);
    void repeat();

    QTimer m_poll;
    QTimer m_repeat;
    PadMap::Mapper m_mapper;
    bool m_started = false;
    bool m_sending = false;
};
