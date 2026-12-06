#pragma once

#include <QAbstractItemModel>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

#include "battlenet.h"
#include "coverfetcher.h"
#include "gamemodel.h"
#include "notifier.h"
#include "gamesconfig.h"
#include "heroic.h"
#include "launchwatch.h"
#include "playhistory.h"
#include "shops.h"
#include "steamscanner.h"

// What the window shows and does: the list of installed games, the search
// text, a status line, and launching a game.
class Backend : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.omalaunch.Games")
    Q_PROPERTY(QAbstractItemModel *games READ games CONSTANT)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    // Whether the last thing the person used was a controller, not the keyboard:
    // the hints on screen name its buttons then.
    // "xbox" or "playstation": which symbols the controller hints draw.
    Q_PROPERTY(QString padStyle READ padStyle NOTIFY padStyleChanged)
    Q_PROPERTY(bool usingController READ usingController WRITE setUsingController NOTIFY usingControllerChanged)
    // The shops installed on this machine, for the icons at the bottom: a list of
    // {id, name, glyph, icon}: a Nerd Font glyph when this machine has one, else a
    // theme icon name, else both are empty and the first letter is drawn.
    Q_PROPERTY(QVariantList stores READ stores NOTIFY storesChanged)
    // The Nerd Font the button glyphs are drawn with, or empty when this machine
    // has none with all of them (the buttons then use theme icons and letters).
    Q_PROPERTY(QString glyphFont READ glyphFont CONSTANT)
    // Every shop and its state, for the setup panel; see Shops::describe().
    Q_PROPERTY(QVariantList shops READ shops NOTIFY shopsChanged)

public:
    // home is only different in tests.
    explicit Backend(const QString &home = {}, QObject *parent = nullptr);
    // A launch pill that is still up when the app exits would stay forever.
    ~Backend() override;

    QAbstractItemModel *games() { return &m_model; }
    QString status() const { return m_status; }
    QString filter() const { return m_filter; }
    void setFilter(const QString &text);
    int count() const { return m_model.rowCount(); }
    QVariantList stores() const { return m_stores; }
    QString glyphFont() const { return m_glyphFont; }
    QVariantList shops() const { return m_shops; }
    // Games in all shops, whatever the search shows.
    Q_INVOKABLE int installedCount() const { return m_games.size(); }
    // Runs Omarchy's installer for "steam" or "heroic" in a terminal.
    Q_INVOKABLE void installShop(const QString &id);

    Q_INVOKABLE void reload();
    Q_INVOKABLE void launch(int row);
    // Opens a shop's own app, such as Steam, without a game. The app has
    // nothing more to do after that, so it quits like it does for a game.
    Q_INVOKABLE void openStore(const QString &id);
    // What the settings window shows: exe, prefix, keepMinutes, onlineCovers,
    // exeFound, prefixFound, heroicEnabled, heroicFound, configPath.
    Q_INVOKABLE QVariantMap settings() const;
    // Writes one setting into games.toml, changing only that line (the file is
    // copied to games.toml.bak first, once), and rescans. Keys: battlenet.exe,
    // battlenet.prefix, battlenet.keep_running, covers.online,
    // heroic.enabled. False when the
    // key or value is not acceptable or the file cannot be written.
    Q_INVOKABLE bool setSetting(const QString &key, const QVariant &value);
    // For other front ends, such as the Omarchy shell plugin, that use this app
    // as the engine: the games as JSON in the order the grid shows them, and a
    // launch by game id. launchById is false when there is no such game.
    QByteArray listJson() const;
    bool launchById(const QString &id);
    // True while Battle.net is kept running after a game; the app stays alive,
    // without a window, until that time is up.
    Q_INVOKABLE bool keeping() const { return m_battlenet.keeping(); }
    // True while the app still has something to do without a window: watching
    // or keeping Battle.net, or waiting for a Heroic game to start.
    Q_INVOKABLE bool supervising() const { return m_battlenet.busy() || keeping() || m_watch.busy(); }
    // Lets the window put what the person does into the log.
    Q_INVOKABLE void note(const QString &text);
    // The window drew its first picture; logs how long the app had been running.
    Q_INVOKABLE void frameShown();
    // Gives freed memory back to the system, after the window was destroyed.
    Q_INVOKABLE void trimMemory();
    // `omalaunch --couch` was given: the first window opens in couch mode.
    QString padStyle() const { return m_padStyle; }
    void setPadStyle(const QString &style) {
        if (style == m_padStyle) return;
        m_padStyle = style;
        emit padStyleChanged();
    }
    bool usingController() const { return m_usingController; }
    void setUsingController(bool on) {
        if (on == m_usingController) return;
        m_usingController = on;
        emit usingControllerChanged();
    }
    void setCouchRequested(bool on) { m_couchRequested = on; }
    // The window was opened with the controller (`--controller`).
    void setOpenedFromController(bool on) {
        m_fromController = on;
        if (on) setUsingController(true);
    }

    // Whether the first window opens in couch mode: asked for, or the setting.
    Q_INVOKABLE bool couchAtStart() const { return m_couchRequested || m_couchDefault || (m_fromController && m_couchController); }
    // Whether a window opened with a controller opens in couch mode.
    Q_INVOKABLE bool couchForController() const { return m_couchController; }

    // The keyboard shortcut for opening Omalaunch: "added" (by this app),
    // "present" (the person's own), "absent", or "unavailable" (no Hyprland).
    Q_INVOKABLE QString shortcutState() const;
    Q_INVOKABLE QString shortcutLabel() const;
    // True once, when nothing opens Omalaunch yet and the person was not asked.
    Q_INVOKABLE bool shortcutOffer() const;
    // Adds or removes the shortcut; empty when done, else what went wrong.
    Q_INVOKABLE QString setShortcut(bool on);

public slots:
    // Called over D-Bus by a second copy of the app, which then exits, so
    // there is only ever one that supervises Battle.net.
    void Show();
    // The same, saying how it was asked for: "keyboard", "controller" or "couch".
    void ShowFrom(const QString &source);

signals:
    void statusChanged();
    void filterChanged();
    void countChanged();
    void storesChanged();
    void shopsChanged();
    void settingsChanged();
    void usingControllerChanged();
    void padStyleChanged();
    // A game is on its way. When supervised the app has to stay alive to
    // clean up after it (Battle.net), so the window hides; otherwise the app
    // has nothing left to do and quits.
    void launched(bool supervised);
    // A Heroic game is up: Heroic looks after it from here.
    void handedOver();
    // A supervised game is over, or a launch failed. When not ok the window comes back to show why.
    void sessionEnded(bool ok);
    // Battle.net, kept running after a game, was stopped: nothing is left to wait for.
    void keepEnded();
    void showRequested(const QString &source);

private:
    void setStatus(const QString &text);
    // Puts the games in the grid, ordered by when each was last played.
    void publish();
    // Takes the "starting" message away, whichever way it was shown.
    void closeProgress();
    // Works out which shops are installed.
    void updateStores();
    // How a shop is drawn: {glyph, icon}, either of which may be empty.
    QVariantMap shopMark(const QString &id) const;
    void updateShops();
    void findBattleNet(const BattleNetSettings &configured);
    // The folder of a file under steamapps/common, in whichever library has it.
    QString steamTool(const QString &file) const;
    void launchHeroic(const Game &game);
    // Starts Heroic with these arguments, its output going nowhere.
    bool startHeroic(const QStringList &arguments);

    QString m_home;
    QString m_steamRoot;
    QString m_configPath;
    GameModel m_model;
    PlayHistory m_history;
    CoverFetcher m_covers;
    Notifier m_notifier;
    // The game whose launch the notification is about.
    QString m_launching;
    QList<Game> m_games;
    BattleNetSession m_battlenet;
    // What is used: games.toml's setup, else the installed one that was found.
    BattleNetSettings m_battlenetSettings;
    BattleNetSettings m_battlenetConfigured;  // only what games.toml says
    bool m_battlenetUmu = false;
    SteamScanner::Install m_steam;
    QString m_status;
    QString m_filter;
    QVariantList m_stores;
    QVariantList m_shops;
    QString m_glyphFont;
    bool m_onlineCovers = true;
    Heroic::Install m_heroic;
    bool m_heroicEnabled = true;
    bool m_couchRequested = false;
    bool m_usingController = false;
    QString m_padStyle = "xbox";
    bool m_fromController = false;
    bool m_gamepadHotkey = true;
    bool m_gamepadOverGames = false;
    bool m_gamepadGuide = false;
    bool m_shortcutOffered = false;
    bool m_couchDefault = false;
    bool m_couchController = true;
    LaunchWatch m_watch;
};
