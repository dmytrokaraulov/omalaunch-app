#pragma once

#include <QString>
#include <QVariantMap>

// What the setup panel says about each shop, and what its button does.
// Omalaunch targets Omarchy, so installing is left to Omarchy's own installers,
// which also pick the graphics drivers.
namespace Shops {

struct State {
    bool steamInstalled = false;
    bool heroicInstalled = false;
    bool heroicEnabled = true;
    bool battlenetClient = false;  // a client and its prefix were found
    bool battlenetNamed = false;   // games.toml says where it is
    bool battlenetRunner = false;  // what starts it is there
    bool battlenetUmu = false;     // it is started with umu-launcher
    int steamGames = 0, heroicGames = 0, battlenetGames = 0;
    bool installer = false;        // Omarchy's installers can be run
};

// One map per shop, in the order shown: {id, name, status, ready, action,
// actionText}. action is "install", "open", "settings" or empty.
QVariantList describe(const State &state);

// Whether Omarchy's installers and the terminal they show in are there.
bool installerAvailable(const QString &shop);

// Opens a terminal that runs Omarchy's installer for a shop, so
// the person sees what it does and types their password there.
bool install(const QString &shop);

}
