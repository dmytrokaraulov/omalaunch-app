#include "shops.h"

#include <QCoreApplication>
#include <QProcess>
#include <QStandardPaths>
#include <QVariantList>

#include "logging.h"

namespace Shops {
namespace {

const char *Terminal = "omarchy-launch-floating-terminal-with-presentation";

QString installerName(const QString &shop) {
    return shop == "steam" || shop == "heroic" || shop == "battlenet" ? "omarchy-install-gaming-" + shop : QString();
}

QString text(const char *source) {
    return QCoreApplication::translate("Shops", source);
}

QString count(int games) {
    return games == 1 ? text("1 game") : text("%1 games").arg(games);
}

QVariantMap shop(const QString &id, const QString &name, const QString &status, bool ready,
                 const QString &action = {}) {
    const QString label = action == "install" ? text("Install")
                          : action == "open"  ? text("Open")
                          : action == "settings" ? text("Set up")
                                                 : QString();
    return {{"id", id}, {"name", name}, {"status", status}, {"ready", ready}, {"action", action}, {"actionText", label}};
}

// Steam and Heroic, which bring their own games.
QVariantMap launcher(const QString &id, const QString &name, bool installed, int games, bool installer) {
    if (games > 0 && installed)
        return shop(id, name, count(games), true);
    if (installed)
        return shop(id, name, text("Installed, no games yet"), false, "open");
    if (installer)
        return shop(id, name, text("Not installed"), false, "install");
    return shop(id, name, text("Not installed, and Omarchy's installer was not found"), false);
}

}

QVariantList describe(const State &state) {
    QVariantList shops;
    shops << launcher("steam", "Steam", state.steamInstalled, state.steamGames, state.installer);
    if (!state.heroicEnabled)
        shops << shop("heroic", text("Heroic (Epic and GOG)"), text("Turned off in settings"), false, "settings");
    else
        shops << launcher("heroic", text("Heroic (Epic and GOG)"), state.heroicInstalled, state.heroicGames, state.installer);

    const QString name = "Battle.net";
    if (!state.battlenetClient && state.battlenetNamed)
        shops << shop("battlenet", name, text("Not found where games.toml says"), false, state.installer ? "install" : "");
    else if (!state.battlenetClient)
        shops << shop("battlenet", name, text("Not installed"), false, state.installer ? "install" : "");
    else if (!state.battlenetRunner && state.battlenetUmu)
        shops << shop("battlenet", name, text("umu-launcher is missing"), false, state.installer ? "install" : "");
    else if (!state.battlenetRunner)
        shops << shop("battlenet", name, text("Needs Proton Experimental and the Steam runtime, installed in Steam"), false);
    else if (state.battlenetGames == 0)
        shops << shop("battlenet", name, text("No games yet. Check Battle.net is set to your region"), false, "open");
    else
        shops << shop("battlenet", name, count(state.battlenetGames), true);
    return shops;
}

bool installerAvailable(const QString &shop) {
    const QString installer = installerName(shop);
    return !installer.isEmpty() && !QStandardPaths::findExecutable(installer).isEmpty()
           && !QStandardPaths::findExecutable(Terminal).isEmpty();
}

bool install(const QString &shop) {
    if (!installerAvailable(shop))
        return false;
    const bool started = QProcess::startDetached(Terminal, {installerName(shop)});
    qCInfo(lcApp).noquote() << "install" << shop << "in a terminal:" << installerName(shop) << (started ? "ok" : "FAILED");
    return started;
}

}
