#include "backend.h"

#include <malloc.h>

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFont>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QIcon>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

#include "battlenetart.h"
#include "battlenetinstall.h"
#include "configeditor.h"
#include "shortcut.h"
#include "logging.h"
#include "osd.h"
#include "processes.h"

#include "steamscanner.h"

Backend::Backend(const QString &home, QObject *parent)
    : QObject(parent),
      m_home(home.isEmpty() ? QDir::homePath() : home),
      m_steamRoot(m_home + "/.local/share/Steam"),
      m_configPath(m_home + "/.config/omalaunch/games.toml"),
      m_history(m_home + "/.local/state/omalaunch/last-played.json"),
      m_covers(m_home + "/.cache/omalaunch/covers") {
    // Art that arrives from the network is added to the grid as it comes in.
    connect(&m_covers, &CoverFetcher::ready, this, [this](const QString &id, const QString &cover) {
        for (auto &game : m_games)
            if (game.id == id)
                game.cover = cover;
        m_model.setCover(id, cover);
    });
    connect(&m_model, &QAbstractItemModel::modelReset, this, &Backend::countChanged);
    connect(&m_battlenet, &BattleNetSession::status, this, &Backend::setStatus);
    connect(&m_battlenet, &BattleNetSession::finished, this, &Backend::sessionEnded);
    connect(&m_battlenet, &BattleNetSession::keepEnded, this, &Backend::keepEnded);
    // The line about a kept Battle.net goes when it does; another message stays.
    connect(&m_battlenet, &BattleNetSession::keepMessageGone, this, [this](const QString &message) {
        if (!message.isEmpty() && m_status == message)
            setStatus(QString());
    });
    // The window is gone while a Battle.net game starts, so Omarchy's "launching"
    // pill says what is going on; it changes in place and closes once the game is
    // up. Without Omarchy's shell an ordinary notification does the same job.
    connect(&m_battlenet, &BattleNetSession::progress, this, [this](const QString &text) {
        if (Osd::available())
            Osd::show(text);
        else
            m_notifier.show(m_launching, text);
    });
    connect(&m_battlenet, &BattleNetSession::playing, this, [this] { closeProgress(); });
    connect(&m_battlenet, &BattleNetSession::updating, this, [this] { closeProgress(); });
    connect(&m_battlenet, &BattleNetSession::finished, this, [this](bool ok) {
        closeProgress();
        // A problem has to stay readable, which the pill cannot do, and the
        // person may be looking at the game when the window comes back.
        if (!ok && !m_launching.isEmpty())
            m_notifier.show(m_launching, m_status, Notifier::Critical, 0);
        m_launching.clear();
    });
    connect(&m_watch, &LaunchWatch::started, this, [this] {
        closeProgress();
        setStatus(tr("%1 is running").arg(m_watch.name()));
        emit handedOver();
    });
    connect(&m_watch, &LaunchWatch::timedOut, this, [this] {
        closeProgress();
        // Heroic may be waiting for an answer, such as a sign-in or an update;
        // starting it again brings its window up.
        startHeroic({});
        // Not seen is not proof it failed, so the message does not claim it.
        setStatus(tr("Could not tell that %1 started. Check Heroic's window.").arg(m_watch.name()));
        m_notifier.show(m_watch.name(), m_status, Notifier::Critical, 0);
        emit sessionEnded(false);
    });
    reload();
    // Clean up after an earlier run that was killed while a game was running.
    m_battlenet.recover();
    if (m_battlenet.busy())
        QTimer::singleShot(0, this, [this] { emit launched(true); });
}

void Backend::setStatus(const QString &text) {
    if (text == m_status)
        return;
    qCInfo(lcApp) << "status:" << text;
    m_status = text;
    emit statusChanged();
}

void Backend::setFilter(const QString &text) {
    if (text == m_filter)
        return;
    qCDebug(lcApp) << "search:" << text << "->" << "(filtering)";
    m_filter = text;
    m_model.setFilter(text);
    emit filterChanged();
}

void Backend::Show() {
    ShowFrom({});
}

void Backend::ShowFrom(const QString &source) {
    qCInfo(lcApp) << "another start asked this window to show" << source;
    if (source == "controller")
        setUsingController(true);
    emit showRequested(source);
}


void Backend::frameShown() {
    qCInfo(lcPerf) << "window drew its first frame," << Log::uptimeMs() << "ms after the app started";
}

void Backend::trimMemory() {
    const double before = Log::residentMegabytes();
    malloc_trim(0);
    qCInfo(lcPerf).noquote() << "memory trimmed: rss" << QString::number(before, 'f', 1) << "->"
                             << QString::number(Log::residentMegabytes(), 'f', 1) << "MB";
}

Backend::~Backend() {
    if (!m_launching.isEmpty() || m_watch.busy())
        closeProgress();
}

void Backend::closeProgress() {
    if (Osd::available())
        Osd::close();
    else
        m_notifier.dismiss();
}

namespace {

// What the buttons draw, by Nerd Fonts code point: Omarchy's Setup icon (the one
// its menu uses), the Steam and Battle.net brand glyphs, and Heroic's shield.
constexpr char32_t SettingsGlyph = 0xE615;
constexpr char32_t SteamGlyph = 0xF1B6;
constexpr char32_t BattleNetGlyph = 0xEF94;
// A shield with a sword, like Heroic's logo.
constexpr char32_t HeroicGlyph = 0xF18BE;

// A Nerd Font that has all the glyphs above. Omarchy depends on JetBrainsMono
// Nerd Font, so that is tried first; the system monospace font is not used
// because `omarchy font set` can make it any font at all. Empty when none has them.
QString findGlyphFont() {
    if (!qobject_cast<QGuiApplication *>(QCoreApplication::instance()))
        return {};
    QStringList candidates{"JetBrainsMono Nerd Font"};
    for (const QString &family : QFontDatabase::families())
        if (family.contains("Nerd Font") && !candidates.contains(family))
            candidates << family;
    for (const QString &family : std::as_const(candidates)) {
        if (!QFontDatabase::hasFamily(family))
            continue;
        const QFontMetricsF metrics{QFont(family)};
        if (metrics.inFontUcs4(SettingsGlyph) && metrics.inFontUcs4(SteamGlyph) && metrics.inFontUcs4(BattleNetGlyph))
            return family;
    }
    return {};
}

}

QVariantMap Backend::shopMark(const QString &id) const {
    const bool gui = qobject_cast<QGuiApplication *>(QCoreApplication::instance()) != nullptr;
    const char32_t codePoint = id == "steam" ? SteamGlyph : id == "battlenet" ? BattleNetGlyph : HeroicGlyph;
    const QString name = id == "battlenet" ? "battle-net" : id;
    // Heroic's shield is newer than the others, so a Nerd Font may lack it.
    const bool drawn = !m_glyphFont.isEmpty() && QFontMetricsF(QFont(m_glyphFont)).inFontUcs4(codePoint);
    return {{"glyph", drawn ? QString::fromUcs4(&codePoint, 1) : QString()},
            {"icon", gui && QIcon::hasThemeIcon(name) ? name : QString()}};
}

// The shops that are installed here: Steam when its program is, Battle.net when
// the client set in games.toml exists. A shop's mark is a glyph, else the icon
// theme's picture, else its first letter.
void Backend::updateStores() {
    const bool gui = qobject_cast<QGuiApplication *>(QCoreApplication::instance()) != nullptr;
    if (m_glyphFont.isEmpty() && gui) {
        m_glyphFont = findGlyphFont();
        qCInfo(lcApp) << "glyph font:" << (m_glyphFont.isEmpty() ? "none; using theme icons and letters" : m_glyphFont);
    }
    QVariantList stores;
    auto add = [this, &stores](const QString &id, const QString &name) {
        QVariantMap store = shopMark(id);
        store.insert("id", id);
        store.insert("name", name);
        stores.append(store);
    };
    if (m_steam.found())
        add("steam", "Steam");
    if (!m_battlenetSettings.exe.isEmpty() && QFileInfo::exists(m_battlenetSettings.exe))
        add("battlenet", "Battle.net");
    if (m_heroicEnabled && m_heroic.found())
        add("heroic", "Heroic");
    if (stores == m_stores)
        return;
    m_stores = stores;
    emit storesChanged();
}

void Backend::openStore(const QString &id) {
    qCInfo(lcApp) << "open store:" << id;
    if (id == "steam") {
        // A running Steam gets its main window shown; a second client would break
        // the Proton helper service, so one is never started next to it.
        const QStringList arguments = Processes::countByProgram("/ubuntu12_32/steam") > 0
            ? QStringList{"-ifrunning", "steam://open/main"} : QStringList{};
        if (QProcess::startDetached(m_steam.program, m_steam.arguments + arguments))
            emit launched(false);
        else
            setStatus(tr("Could not start Steam"));
    } else if (id == "battlenet") {
        if (m_battlenet.openClient())
            emit launched(false);
    } else if (id == "heroic" && m_heroic.found()) {
        if (startHeroic({}))
            emit launched(false);
        else
            setStatus(tr("Could not start Heroic"));
    } else {
        setStatus(tr("Unknown store: %1").arg(id));
    }
}

QVariantMap Backend::settings() const {
    return {
        // Empty when there is none.
        {"battlenetPrefix", QFileInfo::exists(m_battlenetSettings.exe) ? m_battlenetSettings.prefix : QString()},
        {"keepMinutes", m_battlenetSettings.keepMinutes},
        {"onlineCovers", m_onlineCovers},
        {"heroicEnabled", m_heroicEnabled},
        {"heroicFound", m_heroic.found()},
        {"couchDefault", m_couchDefault},
        {"couchController", m_couchController},
        {"gamepadHotkey", m_gamepadHotkey},
        {"gamepadOverGames", m_gamepadOverGames},
        {"gamepadGuide", m_gamepadGuide},
        {"shortcutState", shortcutState()},
        {"shortcutLabel", shortcutLabel()},
        {"configPath", m_configPath},
    };
}

bool Backend::setSetting(const QString &key, const QVariant &value) {
    QString section, name, raw;
    if (key == "battlenet.keep_running") {
        section = "battlenet";
        name = "keep_running";
        raw = QString::number(qBound(0, value.toInt(), 240));
    } else if (key == "heroic.enabled") {
        section = "heroic";
        name = "enabled";
        raw = value.toBool() ? "true" : "false";
    } else if (key == "couch.default") {
        section = "couch";
        name = "default";
        raw = value.toBool() ? "true" : "false";
    } else if (key == "gamepad.hotkey") {
        section = "gamepad";
        name = "hotkey";
        raw = value.toBool() ? "true" : "false";
    } else if (key == "gamepad.use_guide") {
        section = "gamepad";
        name = "use_guide";
        raw = value.toBool() ? "true" : "false";
    } else if (key == "gamepad.over_games") {
        section = "gamepad";
        name = "over_games";
        raw = value.toBool() ? "true" : "false";
    } else if (key == "shortcut.offered") {
        section = "shortcut";
        name = "offered";
        raw = value.toBool() ? "true" : "false";
    } else if (key == "couch.controller") {
        section = "couch";
        name = "controller";
        raw = value.toBool() ? "true" : "false";
    } else if (key == "covers.online") {
        section = "covers";
        name = "online";
        raw = value.toBool() ? "true" : "false";
    } else {
        qCWarning(lcApp) << "setting refused, unknown key:" << key;
        return false;
    }

    QString text;
    if (QFile file(m_configPath); file.open(QIODevice::ReadOnly | QIODevice::Text))
        text = QString::fromUtf8(file.readAll());
    const QString changed = ConfigEditor::setValue(text, section, name, raw);
    if (changed == text)
        return true;

    // The person's own file: keep a copy of it as it was, once.
    if (QFileInfo::exists(m_configPath) && !QFileInfo::exists(m_configPath + ".bak"))
        QFile::copy(m_configPath, m_configPath + ".bak");
    QDir().mkpath(QFileInfo(m_configPath).absolutePath());
    QSaveFile out(m_configPath);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qCWarning(lcApp) << "setting not saved, cannot write" << m_configPath << out.errorString();
        return false;
    }
    out.write(changed.toUtf8());
    if (!out.commit()) {
        qCWarning(lcApp) << "setting not saved:" << out.errorString();
        return false;
    }
    qCInfo(lcApp) << "setting saved:" << section << name << "=" << raw;
    reload();
    emit settingsChanged();
    return true;
}

QString Backend::shortcutState() const {
    switch (Shortcut::state(m_home)) {
    case Shortcut::State::Added: return "added";
    case Shortcut::State::Present: return "present";
    case Shortcut::State::Absent: return "absent";
    case Shortcut::State::Unavailable: break;
    }
    return "unavailable";
}

QString Backend::shortcutLabel() const {
    return Shortcut::label(m_home);
}

bool Backend::shortcutOffer() const {
    return !m_shortcutOffered && Shortcut::state(m_home) == Shortcut::State::Absent;
}

QString Backend::setShortcut(bool on) {
    const Shortcut::Result result = on ? Shortcut::add(m_home) : Shortcut::remove(m_home);
    emit settingsChanged();
    return result.ok ? QString() : result.message;
}

void Backend::note(const QString &text) {
    qCInfo(lcApp).noquote() << "ui:" << text;
}

void Backend::reload() {
    Log::Timer total("reload everything", 300);
    m_steam = SteamScanner::locate(m_home);
    m_steamRoot = m_steam.root;
    QList<Game> games;
    {
        Log::Timer timer("scan steam");
        games = SteamScanner::scan(m_steamRoot);
        qCInfo(lcScan) << "steam:" << games.size() << "installed games in" << timer.elapsed() << "ms, root" << m_steamRoot;
    }

    // Games Omalaunch cannot find by itself come from the user's games.toml.
    const GamesConfig config = loadGamesConfig(m_configPath, m_home);
    qCInfo(lcScan) << "config" << m_configPath << (QFileInfo::exists(m_configPath) ? "read:" : "missing:")
                   << config.games.size() << "extra games, battle.net exe"
                   << (config.battlenet.exe.isEmpty() ? "not set" : config.battlenet.exe)
                   << "| online covers" << config.onlineCovers;
    findBattleNet(config.battlenet);
    m_onlineCovers = config.onlineCovers;
    m_couchDefault = config.couchDefault;
    m_couchController = config.couchController;
    m_gamepadHotkey = config.gamepadHotkey;
    m_gamepadOverGames = config.gamepadOverGames;
    m_gamepadGuide = config.gamepadGuide;
    m_shortcutOffered = config.shortcutOffered;
    auto configured = config.games;
    if (QFileInfo::exists(m_battlenetSettings.exe)) {
        Log::Timer timer("scan battle.net");
        // A game listed in games.toml keeps its own entry.
        for (const Game &found : BattleNet::games(m_battlenetSettings.prefix)) {
            const bool listed = std::any_of(config.games.begin(), config.games.end(), [&found](const Game &game) {
                return game.product.compare(found.product, Qt::CaseInsensitive) == 0 || game.id == found.id;
            });
            if (!listed)
                configured.append(found);
        }
        qCInfo(lcScan) << "battle.net:" << configured.size() - config.games.size() << "games found by itself";
    }
    // Battle.net games without a cover of their own get Blizzard's key art
    // from the client's cache.
    for (auto &game : configured)
        if (game.store == "battlenet" && game.cover.isEmpty()) {
            Log::Timer timer("battle.net art for " + game.name);
            game.cover = BattleNetArt::findCover(m_battlenetSettings.prefix, game.product,
                                                  m_home + "/.cache/omalaunch/covers");
            qCInfo(lcCovers) << game.name << "battle.net art:" << (game.cover.isEmpty() ? "none in client cache" : game.cover);
        }
    games += configured;

    m_heroicEnabled = config.heroic;
    m_heroic = Heroic::locate(m_home);
    // A Heroic that has never been started has no settings yet; it can still
    // be opened.
    if (!m_heroic.found())
        m_heroic.program = Heroic::findProgram(m_home);
    if (!m_heroicEnabled) {
        qCInfo(lcScan) << "heroic: turned off in games.toml";
    } else if (!m_heroic.found()) {
        qCInfo(lcScan) << "heroic: not found";
    } else if (m_heroic.configDir.isEmpty()) {
        qCInfo(lcScan) << "heroic: installed, not set up yet";
    } else {
        Log::Timer timer("scan heroic");
        const auto heroic = Heroic::scan(m_heroic.configDir);
        qCInfo(lcScan).noquote() << "heroic:" << heroic.size() << "installed games, program" << m_heroic.program
                                 << "| settings" << m_heroic.configDir;
        games += heroic;
    }

    // Defaults come from Steam's folders, where Proton and its runtime live.
    BattleNetSession::Settings settings{m_battlenetSettings.exe, m_battlenetSettings.prefix,
                                        m_battlenetSettings.proton, m_battlenetSettings.runtime, m_steamRoot,
                                        m_home + "/.local/state/omalaunch"};
    settings.umu = m_battlenetUmu;
    if (settings.proton.isEmpty() && !settings.umu)
        settings.proton = steamTool("Proton - Experimental/proton");
    if (settings.runtime.isEmpty())
        settings.runtime = steamTool("SteamLinuxRuntime_4/_v2-entry-point") + "/_v2-entry-point";
    settings.keepMinutes = m_battlenetSettings.keepMinutes;
    m_battlenet.configure(settings);

    updateStores();

    // Last resort for a game with no art on this machine: download it. The
    // cover, when it arrives, replaces the letter tile.
    m_covers.setEnabled(config.onlineCovers && !qEnvironmentVariableIsSet("OMALAUNCH_OFFLINE"));
    for (auto &game : games) {
        if (!game.cover.isEmpty())
            continue;
        game.cover = m_covers.cached(game.id);
        if (game.cover.isEmpty())
            m_covers.request(game.id, game.name, game.steamAppId, game.coverUrl);
    }

    int missing = 0;
    for (const auto &game : std::as_const(games))
        missing += game.cover.isEmpty();
    qCInfo(lcApp) << "games:" << games.size() << "| without a cover yet:" << missing;

    m_games = games;
    publish();
    updateShops();
}

QString Backend::steamTool(const QString &file) const {
    const QString found = SteamScanner::findInLibraries(m_steamRoot, "common/" + file);
    // Where it would be, so a message about a missing file names a real place.
    return found.isEmpty() ? QFileInfo(m_steamRoot + "/steamapps/common/" + file).path() : found;
}

void Backend::findBattleNet(const BattleNetSettings &configured) {
    m_battlenetConfigured = configured;
    m_battlenetSettings = configured;
    BattleNetSettings &used = m_battlenetSettings;
    const bool named = !configured.exe.isEmpty() || !configured.prefix.isEmpty();
    if (named) {
        // One of the two paths is enough: the other is worked out, and a
        // folder will do where a file is expected.
        if (QFileInfo(used.exe).isDir())
            used.exe += "/Battle.net.exe";
        if (used.prefix.isEmpty() || !QFileInfo::exists(used.prefix + "/pfx")) {
            const QString prefix = BattleNet::prefixOf(used.prefix.isEmpty() ? used.exe : used.prefix);
            if (!prefix.isEmpty())
                used.prefix = prefix;
        }
        if (used.exe.isEmpty())
            used.exe = BattleNet::inspect(used.prefix).exe;
        m_battlenetUmu = !used.prefix.isEmpty() && !BattleNet::inSteam(used.prefix) && used.proton.isEmpty()
                         && used.runtime.isEmpty() && !QStandardPaths::findExecutable("umu-run").isEmpty();
        if (m_battlenetUmu)
            used.proton = BattleNet::protonOf(used.prefix);
    }
    // Without a setup in games.toml, or with one that is gone, look for it.
    if (!named || !QFileInfo::exists(used.exe)) {
        if (named) {
            qCInfo(lcScan) << "battle.net: not found where games.toml says; looking for an installed one";
            used = BattleNetSettings{};
            used.keepMinutes = configured.keepMinutes;
        }
        // A Flatpak Steam's runtime cannot be run from outside it.
        const QStringList libraries = m_steam.arguments.isEmpty() ? SteamScanner::libraryDirectories(m_steamRoot)
                                                                  : QStringList{};
        const BattleNet::Install found = BattleNet::locate(m_home, libraries,
                                                           m_home + "/.local/state/omalaunch/battlenet-prefix",
                                                           BattleNet::runningPrefixes());
        used.exe = found.exe;
        used.prefix = found.prefix;
        m_battlenetUmu = found.umu;
        if (used.proton.isEmpty())
            used.proton = found.proton;
    }
    // Omarchy's own Battle.net comes before one inside Steam, even one the
    // settings name. A folder outside Steam named there still wins.
    if (BattleNet::inSteam(used.prefix) && !QStandardPaths::findExecutable("umu-run").isEmpty()) {
        const BattleNet::Install omarchy = BattleNet::inspect(m_home + "/Games/battlenet");
        if (omarchy.found()) {
            qCInfo(lcScan).noquote() << "battle.net: using Omarchy's instead of the one in Steam" << used.prefix;
            used = BattleNetSettings{omarchy.exe, omarchy.prefix, omarchy.proton, {}, configured.keepMinutes};
            m_battlenetUmu = true;
        }
    }
    qCInfo(lcScan).noquote() << "battle.net:" << (used.exe.isEmpty() ? "none found" : used.exe)
                             << "| prefix" << used.prefix << (m_battlenetUmu ? "| umu" : "| steam runtime");
}

void Backend::updateShops() {
    Shops::State state;
    state.steamInstalled = m_steam.found();
    state.heroicInstalled = m_heroic.found();
    state.heroicEnabled = m_heroicEnabled;
    state.battlenetNamed = !m_battlenetConfigured.exe.isEmpty() || !m_battlenetConfigured.prefix.isEmpty();
    state.battlenetClient = QFileInfo::exists(m_battlenetSettings.exe)
                            && QFileInfo::exists(m_battlenetSettings.prefix + "/pfx");
    state.battlenetUmu = m_battlenetUmu;
    if (m_battlenetUmu) {
        state.battlenetRunner = !QStandardPaths::findExecutable("umu-run").isEmpty();
    } else {
        const QString proton = m_battlenetSettings.proton.isEmpty() ? steamTool("Proton - Experimental/proton")
                                                                    : m_battlenetSettings.proton;
        const QString runtime = m_battlenetSettings.runtime.isEmpty()
                                    ? steamTool("SteamLinuxRuntime_4/_v2-entry-point") + "/_v2-entry-point"
                                    : m_battlenetSettings.runtime;
        state.battlenetRunner = QFileInfo::exists(proton + "/proton") && QFileInfo::exists(runtime);
    }
    for (const auto &game : std::as_const(m_games)) {
        state.steamGames += game.store == "steam";
        state.heroicGames += game.store == "heroic";
        state.battlenetGames += game.store == "battlenet";
    }
    state.installer = Shops::installerAvailable("steam") && Shops::installerAvailable("heroic")
                      && Shops::installerAvailable("battlenet");
    QVariantList shops;
    for (const auto &value : Shops::describe(state)) {
        QVariantMap shop = value.toMap();
        shop.insert(shopMark(shop.value("id").toString()));
        shops.append(shop);
    }
    if (shops == m_shops)
        return;
    m_shops = shops;
    for (const auto &value : shops) {
        const QVariantMap shop = value.toMap();
        qCInfo(lcApp).noquote() << "shop" << shop.value("id").toString() << "|" << shop.value("status").toString();
    }
    emit shopsChanged();
}

void Backend::installShop(const QString &id) {
    if (Shops::install(id))
        setStatus(tr("Installing in the terminal. Come back here when it is done."));
    else
        setStatus(tr("Could not start the installer"));
}

void Backend::publish() {
    // A game launched from here counts as played right away, and Battle.net
    // games, which Steam knows nothing about, are ordered the same way.
    Log::Timer timer("publish model");
    auto games = m_games;
    for (auto &game : games)
        game.lastPlayed = qMax(game.lastPlayed, m_history.time(game.id));
    m_model.setGames(games);
}

QByteArray Backend::listJson() const {
    QJsonArray games;
    for (int row = 0; row < m_model.rowCount(); ++row) {
        const Game &game = *m_model.at(row);
        games.append(QJsonObject{{"id", game.id},
                                 {"name", game.name},
                                 {"store", game.store},
                                 {"cover", game.cover},
                                 {"lastPlayed", game.lastPlayed}});
    }
    return QJsonDocument(games).toJson(QJsonDocument::Compact);
}

bool Backend::launchById(const QString &id) {
    for (int row = 0; row < m_model.rowCount(); ++row)
        if (m_model.at(row)->id == id) {
            launch(row);
            return true;
        }
    qCWarning(lcApp) << "no game with id" << id;
    return false;
}

void Backend::launch(int row) {
    if (!m_model.at(row))
        return;
    // A copy: the model is rebuilt below, which would leave a pointer dangling.
    const Game launching = *m_model.at(row);
    const Game *game = &launching;
    qCInfo(lcApp) << "launch requested:" << game->name << "(" << game->id << ") row" << row << "| store" << game->store;

    if (game->store == "steam") {
        // Steam picks the Proton version and starts the game itself.
        // Never start a second Steam: two clients fight over the Proton helper
        // service and then no game can start (seen in Steam's own log).
        const int clients = Processes::countByProgram("/ubuntu12_32/steam");
        const QStringList arguments = SteamScanner::launchArguments(game->steamAppId, clients);
        if (clients > 1)
            qCWarning(lcApp) << clients << "Steam clients are running; close them all and start one";
        const bool started = m_steam.found() && QProcess::startDetached(m_steam.program, m_steam.arguments + arguments);
        qCInfo(lcApp) << "steam clients running:" << clients << "| steam" << arguments
                      << (started ? "started" : "FAILED to start");
        if (started) {
            setStatus(tr("Starting %1…").arg(game->name));
            if (Osd::available())
                Osd::show(tr("Starting…"), 4000);
            else
                Notifier::flash(game->name, tr("Starting…"));
            m_history.record(game->id);
            publish();
            emit launched(false);
        } else {
            setStatus(tr("Could not start Steam"));
        }
    } else if (game->store == "battlenet") {
        if (m_battlenet.busy()) {
            setStatus(tr("Battle.net is busy, wait for the current game"));
        } else {
            m_launching = game->name;
            if (m_battlenet.launch(game->name, game->product, game->process, game->installDir, game->appName)) {
                qCInfo(lcApp) << "battle.net launch of" << game->product << "accepted";
                m_history.record(game->id);
                publish();
                emit launched(true);
            } else {
                m_launching.clear();
            }
        }
    } else if (game->store == "heroic") {
        launchHeroic(launching);
    } else {
        setStatus(tr("Unknown store: %1").arg(game->store));
    }
}

bool Backend::startHeroic(const QStringList &arguments) {
    QProcess process;
    process.setProgram(m_heroic.program);
    process.setArguments(m_heroic.arguments + arguments);
    // Heroic is noisy and outlives this app.
    process.setStandardOutputFile(QProcess::nullDevice());
    process.setStandardErrorFile(QProcess::nullDevice());
    const bool started = process.startDetached();
    qCInfo(lcApp).noquote() << "start heroic" << process.arguments().join(' ') << (started ? "ok" : "FAILED");
    return started;
}

void Backend::launchHeroic(const Game &game) {
    if (m_watch.busy()) {
        setStatus(tr("Still waiting for %1 to start").arg(m_watch.name()));
        return;
    }
    if (!m_heroic.found() || !startHeroic(Heroic::launchArguments(game.appName, game.runner))) {
        setStatus(tr("Could not start Heroic"));
        return;
    }
    m_history.record(game.id);
    publish();
    setStatus(tr("Starting %1…").arg(game.name));
    if (Osd::available())
        Osd::show(tr("Starting in Heroic…"));
    else
        m_notifier.show(game.name, tr("Starting in Heroic…"), Notifier::Normal, LaunchWatch::DefaultTimeoutMs);
    m_watch.start(game.name, game.process, game.installDir);
    emit launched(true);
}
