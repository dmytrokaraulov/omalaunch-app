#pragma once

#include <QList>
#include <QString>

#include "game.h"

// How to run Battle.net: the client, its Proton prefix, and the Proton and
// Steam Linux Runtime that start it. Empty fields get defaults from Steam's
// folder in Backend.
struct BattleNetSettings {
    QString exe;
    QString prefix;
    QString proton;
    QString runtime;
    // Minutes Battle.net is kept running after a game closes, so the next game
    // starts at once; 0 (the default) stops it with the game.
    int keepMinutes = 0;
};

// The user's games.toml: the Battle.net setup plus games Omalaunch cannot
// find on its own. Only the small subset of TOML this file uses is read:
// [battlenet] and [[game]] tables of key = "value" lines, and # comments.
struct GamesConfig {
    BattleNetSettings battlenet;
    QList<Game> games;
    // [covers] online = false keeps the app from downloading cover art.
    bool onlineCovers = true;
    // [heroic] enabled = false leaves Heroic's Epic games out.
    bool heroic = true;
    // [couch] default = true always opens in couch mode; controller = false
    // opens in the normal window even when the controller asked for it.
    bool couchDefault = false;
    bool couchController = true;
    // [gamepad] hotkey = false turns the controller's Guide button off as the
    // way to open Omalaunch; over_games = true lets it work with a game in front.
    bool gamepadHotkey = true;
    bool gamepadOverGames = false;
    // use_guide = true makes a tap of the Guide button the hotkey, instead of
    // holding Back for half a second. Steam also takes the Guide button.
    bool gamepadGuide = false;
    // [shortcut] offered = true once the person has been asked about a keyboard
    // shortcut for opening Omalaunch; it is asked only once.
    bool shortcutOffered = false;
};

GamesConfig parseGamesConfig(const QString &text, const QString &home);
GamesConfig loadGamesConfig(const QString &path, const QString &home);
