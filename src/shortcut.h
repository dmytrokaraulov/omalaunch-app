#pragma once

#include <QList>
#include <QSet>
#include <QString>

// A keyboard shortcut that opens Omalaunch, offered to the person and added to
// their Hyprland bindings only when they say yes. It is one marked block at the
// end of ~/.config/hypr/bindings.lua, so taking it away again is exact; a copy of
// the file as it was is kept, and a change Hyprland does not accept is undone.
namespace Shortcut {

struct Combo {
    QString lua;    // as bindings.lua names it, "SUPER + ALT + P"
    int mask;       // Hyprland's modifier mask for it
    QString key;    // the key, upper case
};

// The shortcuts to try, in order: the first one no binding uses is taken.
QList<Combo> candidates();

enum class State {
    Unavailable,    // no Hyprland, or no bindings file to add to
    Absent,         // nothing opens Omalaunch yet
    Added,          // the block this app wrote is there
    Present,        // the person's own binding already opens Omalaunch
};

// The text of bindings.lua; these two work on text and touch nothing else.
State stateOf(const QString &text);
// "Super + Alt + P" from the block this app wrote; empty when there is none.
QString labelIn(const QString &text);
QString withBlock(const QString &text, const Combo &combo);
QString withoutBlock(const QString &text);
// The first candidate whose "mask:KEY" is not in used; false when all are taken.
bool firstFree(const QSet<QString> &used, Combo *combo);

// "SUPER + ALT + P" as it reads on screen.
QString readable(const QString &lua);

struct Result {
    bool ok = false;
    QString message;    // what went wrong, or what was done
    QString label;      // the shortcut, readable
};

QString path(const QString &home);
State state(const QString &home);
// What the shortcut is, or would be: the one added, else the first candidate.
QString label(const QString &home);
Result add(const QString &home);
Result remove(const QString &home);

}
