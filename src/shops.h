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
    bool battlenetClient = false;  // the client and its prefix are where games.toml says
    bool battlenetNamed = false;   // games.toml names a client at all
    bool battlenetRunner = false;  // the Proton and runtime that start it are there
    int steamGames = 0, heroicGames = 0, battlenetGames = 0;
    bool installer = false;        // Omarchy's installers can be run
};

// One map per shop, in the order shown: {id, name, status, ready, action,
// actionText}. action is "install", "open", "settings" or empty.
QVariantList describe(const State &state);

// Whether Omarchy's installers and the terminal they show in are there.
bool installerAvailable(const QString &shop);

// Opens a terminal that runs Omarchy's installer for "steam" or "heroic", so
// the person sees what it does and types their password there.
bool install(const QString &shop);

}
