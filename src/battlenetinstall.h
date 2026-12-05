#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "game.h"

// Finds a Battle.net that is already installed, wherever its folders are, and
// the games it has. Nothing is changed, and nothing about the account is read.
//
// A "prefix" here is the folder that holds pfx/: Omarchy's ~/Games/battlenet,
// or Steam's compatdata/<id>.
namespace BattleNet {

// One entry of the client's own list of what it installed.
struct Product {
    QString uid;     // the client's name for it, such as "wowf"
    QString folder;  // where it is, as Wine sees it: "W:/Games/World of Warcraft"
};

// Reads ProgramData/Battle.net/Agent/product.db (a protobuf file).
QList<Product> parseProducts(const QByteArray &database);
QList<Product> products(const QString &prefix);

// The Linux path of a Wine path, using the prefix's drive letters; empty when
// the drive is not known.
QString linuxPath(const QString &prefix, const QString &windowsPath);

struct Install {
    QString prefix;
    QString exe;         // Battle.net.exe, wherever it was installed to
    QString proton;      // the Proton that last used this prefix, when it is still there
    bool umu = false;    // run with umu-launcher; Steam's compatdata runs with Steam's runtime
    bool found() const { return !exe.isEmpty(); }
};

bool inSteam(const QString &prefix);
QString protonOf(const QString &prefix);

// The Battle.net inside a prefix, if there is one that Proton made.
Install inspect(const QString &prefix);

// The prefix a path belongs to, for someone who gives the Battle.net folder,
// the exe or a folder inside the prefix; empty when there is none.
QString prefixOf(const QString &path);

// Looks, in this order: Omarchy's ~/Games/battlenet, the one remembered in
// stateFile, other folders in ~/Games, the prefix of a running Battle.net, and
// Steam's compatdata. Whatever is outside Steam comes before whatever is in it. What is found is remembered, so a Battle.net in an
// unusual folder only has to be seen running once.
Install locate(const QString &home, const QStringList &steamLibraries, const QString &stateFile,
               const QStringList &runningPrefixes);

// The prefixes of the Battle.net clients running now.
QStringList runningPrefixes();
bool samePrefix(const QString &a, const QString &b);

// The installed games Omalaunch knows how to ask Battle.net for.
QList<Game> games(const QString &prefix);

}
