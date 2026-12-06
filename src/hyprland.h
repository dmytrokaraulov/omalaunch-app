#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>

// Talks to Hyprland through hyprctl. Everything here quietly does nothing
// when Hyprland is not running, so the app still works on other desktops.
namespace Hyprland {

bool available();

// The open windows, as hyprctl reports them (empty without Hyprland).
QJsonArray clients();

// The window that has the focus, as hyprctl reports it (empty when none or no Hyprland).
QJsonObject activeWindow();

// The id of the workspace being looked at, or 0 when unknown.
int activeWorkspaceId();

// The keybindings Hyprland has loaded (empty without Hyprland).
QJsonArray binds();

// What Hyprland says is wrong with its config, empty when nothing is.
QString configErrors();

// Asks Hyprland to read its config again.
void reload();

// Runs Lua inside Hyprland (0.55 and newer); true when it answered "ok".
bool eval(const QString &lua);

// Runs a dispatcher. Hyprland 0.55 and newer take Lua and print "ok" on
// success; older versions take the plain text form, tried when Lua fails.
bool dispatch(const QString &lua, const QString &legacy);

}
