#pragma once

#include <QString>

// The small pill at the bottom center of the screen that Omarchy's shell shows
// while an app is starting ("Launching Firefox…"). The same one is used here for
// a game that is starting, so it looks like the rest of the system.
//
// The pill fits about 20 characters, so messages must be short; it also cannot
// stay up to be read, so a problem is shown as a notification instead.
namespace Osd {

// Whether Omarchy's shell is installed.
bool available();

// The JSON that `omarchy-shell osd show` takes; public so tests can check it.
QByteArray payload(const QString &message, int durationMs);

// Shows a message and keeps it up until close() is called, when durationMs is
// 0. Showing again replaces the text in place.
void show(const QString &message, int durationMs = 0);

void close();

}
