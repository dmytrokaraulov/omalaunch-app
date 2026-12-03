#pragma once

#include <QString>

// Keeps the launcher icon in the colors of the Omarchy theme.
//
// The launcher draws an icon file exactly as it is, and Omarchy has no
// recoloring for app icons, so the file itself has to change with the theme.
// The documented way to react to a theme change is a theme-set hook: this
// installs one that runs `omalaunch --refresh-icon`, which rewrites the icon
// in ~/.local/share/icons, a folder the launcher reads before the system one.
// The package's own icon, colored when it was built, is the fallback.
namespace ThemedIcon {

// The icon SVG with its color filled in from a theme's colors.toml: the
// foreground, which is the color the menu draws its own icons in. A light gray
// when the file is missing or the color is not a plain #RRGGBB.
QString render(const QString &svgTemplate, const QString &colorsPath);

// Writes the themed icon into the user's icon folder. Returns true when the
// file changed; an up-to-date icon is left alone.
bool installIcon(const QString &svgTemplate, const QString &home, const QString &colorsPath);

// The hook script, so a test can check what gets installed.
QString hookScript();

// Installs the theme-set hook with `omarchy hook install`. Returns true when
// it installed or replaced it, false when it was already current or Omarchy
// is not there.
bool installHook(const QString &home);

// What the app does on start and what the hook runs: refresh the icon for the
// current theme and make sure the hook is installed. Does nothing
// without Omarchy.
void refresh(bool withHook = true, const QString &home = {});

}
