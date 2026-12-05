#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "game.h"

// Epic games installed through the Heroic Games Launcher. Heroic's own files
// are only read; Heroic starts the game, with its own Proton and settings.
// GOG, Amazon and sideloaded games in Heroic are not listed.
namespace Heroic {

// A Heroic found on this machine: where its settings are and how to run it.
struct Install {
    QString configDir;
    QString program;       // empty when no Heroic was found
    QStringList arguments; // what goes before Heroic's own arguments (Flatpak)
    bool found() const { return !program.isEmpty(); }
};

// The packaged Heroic first, then the Flatpak one. Either counts only when
// both its program and its settings folder exist, so leftovers of a removed
// Heroic list nothing. searchPaths is only different in tests; empty means PATH.
Install locate(const QString &home, const QStringList &searchPaths = {});

// The installed Epic games. A file or entry that cannot be read is logged and
// skipped.
// Heroic's program: the one on PATH, else the one an app menu entry starts, such
// as an AppImage kept in any folder. Empty when there is neither.
QString findProgram(const QString &home, const QStringList &searchPaths = {});

QList<Game> scan(const QString &configDir);

// Heroic's arguments to start a game without showing its window. A Heroic that
// is already running takes them over.
QStringList launchArguments(const QString &appName, const QString &runner);

}
