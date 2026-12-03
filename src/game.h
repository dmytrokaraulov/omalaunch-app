#pragma once

#include <QString>
#include <QtTypes>

// One installed game, whatever store it came from. Only the fields a store
// needs are filled in; the rest stay empty.
struct Game {
    QString id;         // stable key: "steam:<appid>" or the id from games.toml
    QString name;
    QString store;      // "steam" or "battlenet"
    QString cover;      // absolute path to an image, or empty
    QString steamAppId; // steam only
    QString product;    // battlenet only: the code Battle.net launches, e.g. "WoWF"
    QString process;    // battlenet only: the game's exe name, watched to know when it quits
    qint64 lastPlayed = 0; // seconds since the epoch; 0 when never played
};
