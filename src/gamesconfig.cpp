#include "gamesconfig.h"

#include <QFile>

namespace {

// "~" in a path means the home folder, so the file moves between machines.
QString expand(const QString &value, const QString &home) {
    return (value == "~" || value.startsWith("~/")) ? home + value.mid(1) : value;
}

}

GamesConfig parseGamesConfig(const QString &text, const QString &home) {
    enum Section { None, BattleNet, GameTable, Covers, HeroicTable, CouchTable, GamepadTable, ShortcutTable } section = None;
    GamesConfig config;

    for (const auto &raw : text.split('\n')) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        if (line == "[battlenet]") {
            section = BattleNet;
            continue;
        }
        if (line == "[covers]") {
            section = Covers;
            continue;
        }
        if (line == "[heroic]") {
            section = HeroicTable;
            continue;
        }
        if (line == "[couch]") {
            section = CouchTable;
            continue;
        }
        if (line == "[shortcut]") {
            section = ShortcutTable;
            continue;
        }
        if (line == "[gamepad]") {
            section = GamepadTable;
            continue;
        }
        if (line == "[[game]]") {
            section = GameTable;
            Game game;
            game.store = "battlenet";
            config.games.append(game);
            continue;
        }
        if (line.startsWith('[')) {
            section = None;
            continue;
        }

        const int equals = line.indexOf('=');
        if (equals < 0)
            continue;
        const QString key = line.left(equals).trimmed();
        QString value = line.mid(equals + 1).trimmed();
        // A quoted value ends at its closing quote, so a trailing "# comment"
        // after it is ignored; an unquoted one ends at the first " #".
        if (value.startsWith('"')) {
            const int close = value.indexOf('"', 1);
            value = close < 0 ? value.mid(1) : value.mid(1, close - 1);
        } else if (const int hash = value.indexOf(" #"); hash >= 0) {
            value = value.left(hash).trimmed();
        }
        value = expand(value, home);

        if (section == BattleNet) {
            if (key == "exe") config.battlenet.exe = value;
            else if (key == "prefix") config.battlenet.prefix = value;
            else if (key == "proton") config.battlenet.proton = value;
            else if (key == "runtime") config.battlenet.runtime = value;
            else if (key == "keep_running") {
                // Minutes ("10", "10m"); "true" means the default of 10, "false" none.
                QString minutes = value.trimmed().toLower();
                if (minutes.endsWith('m'))
                    minutes.chop(1);
                config.battlenet.keepMinutes = minutes == "true" ? 10 : qBound(0, minutes.toInt(), 240);
            }
        } else if (section == Covers) {
            if (key == "online") config.onlineCovers = (value != "false");
        } else if (section == HeroicTable) {
            if (key == "enabled") config.heroic = (value != "false");
        } else if (section == CouchTable) {
            if (key == "default") config.couchDefault = (value == "true");
            else if (key == "controller") config.couchController = (value != "false");
        } else if (section == ShortcutTable) {
            if (key == "offered") config.shortcutOffered = (value == "true");
        } else if (section == GamepadTable) {
            if (key == "hotkey") config.gamepadHotkey = (value != "false");
            else if (key == "over_games") config.gamepadOverGames = (value == "true");
            else if (key == "use_guide") config.gamepadGuide = (value == "true");
        } else if (section == GameTable) {
            Game &game = config.games.last();
            if (key == "id") game.id = value;
            else if (key == "name") game.name = value;
            else if (key == "store") game.store = value;
            else if (key == "product") game.product = value;
            else if (key == "process") game.process = value;
            else if (key == "cover") game.cover = value;
        }
    }

    // A game needs a name to be shown; an id defaults to its name.
    for (int i = config.games.size() - 1; i >= 0; --i) {
        if (config.games[i].name.isEmpty())
            config.games.removeAt(i);
        else if (config.games[i].id.isEmpty())
            config.games[i].id = config.games[i].store + ":" + config.games[i].name;
    }
    return config;
}

GamesConfig loadGamesConfig(const QString &path, const QString &home) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return parseGamesConfig(QString::fromUtf8(file.readAll()), home);
}
