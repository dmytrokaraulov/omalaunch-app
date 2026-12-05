#pragma once

#include <QString>
#include <QtTypes>

// One installed game, whatever store it came from. Only the fields a store
// needs are filled in; the rest stay empty.
struct Game {
    QString id;         // stable key: "steam:<appid>" or the id from games.toml
    QString name;
    QString store;      // "steam", "battlenet" or "heroic"
    QString cover;      // absolute path to an image, or empty
    QString steamAppId; // steam only
    QString product;    // battlenet only: the code Battle.net launches, e.g. "WoWF"
    QString process;    // battlenet and heroic: the game's exe name, watched in /proc
    qint64 lastPlayed = 0; // seconds since the epoch; 0 when never played
    QString appName{};  // heroic: the name Heroic launches; battlenet: the client's id of the game
    QString installDir{}; // the game's folder; for battlenet as Wine sees it, "W:/..."
    QString coverUrl{}; // where the cover can be downloaded when it is not on disk
    QString runner{};   // heroic only: the store inside Heroic, "legendary" (Epic) or "gog"
};
