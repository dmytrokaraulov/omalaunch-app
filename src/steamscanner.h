#pragma once

#include <QHash>
#include <QList>
#include <QStringList>

#include "game.h"

// Finds installed Steam games by reading Steam's own files; nothing is changed.
namespace SteamScanner {

// Where Steam keeps its data and how it is started.
struct Install {
    QString root;           // the folder that holds steamapps/
    QString program;        // "steam", or flatpak
    QStringList arguments;  // put before Steam's own
    bool found() const { return !program.isEmpty(); }
};

// Follows the links Steam keeps in ~/.steam, so a data folder that was moved is
// found; then the usual folders, then Flatpak's. searchPaths replaces PATH.
Install locate(const QString &home, const QStringList &searchPaths = {});

// The first of the libraries that holds this file, such as
// "common/Proton - Experimental/proton": the folder holding it, or empty.
QString findInLibraries(const QString &steamRoot, const QString &file);

// Every steamapps folder Steam knows about: the default one plus the extra
// libraries listed in libraryfolders.vdf. Folders that do not exist (a drive
// that moved, for example) are skipped.
QStringList libraryDirectories(const QString &steamRoot);

// Installed games only. Proton, the Steam Linux Runtime and other tools Steam
// lists as "apps" are left out.
QList<Game> scan(const QString &steamRoot);

bool isTool(const QString &name);

// The arguments for `steam` to start a game. When a Steam client is already
// running the game is only handed to it (-ifrunning): Steam never starts a
// second client for it, even when it thinks none is running, which happens when
// a client is hung. With none running, Steam is started and starts the game.
QStringList launchArguments(const QString &appId, int runningClients);

// When each game was last played, by app id, as Steam's own library shows it.
// This comes from each Steam account's localconfig.vdf.
QHash<QString, qint64> lastPlayed(const QString &steamRoot);

// Steam's cached cover art, preferring the tall 600x900 image.
QString findCover(const QString &steamRoot, const QString &appId);

}
