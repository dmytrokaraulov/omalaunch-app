// The two things that run without a window: the listener that opens Omalaunch
// from a controller's Guide button, and a diagnostic that says what the
// controllers connected to this machine look like.

#pragma once

#include <QJsonObject>

namespace GamepadService {

// Whether a window from hyprctl looks like a game: a Steam or gamescope
// window, or anything full screen except Omalaunch's own couch mode.
bool gameHasFocus(const QJsonObject &window);

// `omalaunch --gamepad-service`: started by udev when a controller connects,
// ends a little after the last one goes.
int run(int argc, char *argv[]);

// `omalaunch --controllers`: lists the controllers and prints their buttons as
// they are pressed, for fifteen seconds.
int diagnose(int argc, char *argv[]);

}
