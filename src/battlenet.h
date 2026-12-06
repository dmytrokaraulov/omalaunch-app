#pragma once

#include <QDateTime>
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

// Launches a Battle.net game so it logs in by itself, then cleans up.
//
// Battle.net only gives a game a valid login when Battle.net starts the game
// itself, so we never start the game's exe. The sequence, found by testing
// WoW by hand:
//   1. start Battle.net in its own Proton prefix, inside the Steam Linux
//      Runtime (running Proton directly gives a black window),
//   2. wait for "Logged into Battle.net successfully" in its log (a launch
//      request sent earlier is silently dropped),
//   3. send it "--exec=launch <product>" and wait for the game's process,
//      If Battle.net has to update the game first, it does that and then
//      forgets the launch request: the window is brought into view so the
//      update can be watched, and the request is sent again when it is done.
//   4. when the game quits, stop that prefix's wineserver, but only if this
//      session started Battle.net.
class BattleNetSession : public QObject {
    Q_OBJECT

public:
    struct Settings {
        QString exe;      // Battle.net.exe
        QString prefix;   // compatdata/<id>, the folder that holds pfx/
        QString proton;   // folder that holds the "proton" script
        QString runtime;  // _v2-entry-point of the Steam Linux Runtime
        QString steamRoot;
        QString stateDir; // where session.json lives; empty keeps it off disk
        int keepMinutes = 0; // keep Battle.net running this long after the game closes; 0 stops it
        bool umu = false;    // start it with umu-launcher; proton may then be empty (the latest GE-Proton)
    };

    explicit BattleNetSession(QObject *parent = nullptr);
    ~BattleNetSession() override;

    void configure(const Settings &settings) { m_settings = settings; }
    // Busy while a game is being started or watched; a Battle.net kept running
    // after a game closed is waiting, not busy, and the next launch reuses it.
    bool busy() const { return m_state != Idle && m_state != Keeping; }
    bool keeping() const { return m_state == Keeping; }

    // Cleans up after an earlier run of the app that did not finish: if it
    // left Battle.net running, either picks the supervision back up (the game
    // is still running) or stops Battle.net.
    void recover();

    // What Battle.net's log says about updating a game: whether an update is
    // running, and how far along it is in percent (-1 when it does not say).
    struct UpdateState { bool running = false; int percent = -1; };
    static UpdateState parseUpdate(const QByteArray &log, const QString &product);

    // Whether a program whose command line contains the text is running.
    static bool processRunning(const QString &pattern);

    // Opens Battle.net itself, with no game: starts it with its window in view,
    // or brings the running one forward. The person owns it from then on, so it
    // is never stopped by this app, even one that was being kept ready.
    // Returns false, after saying why through status(), when it cannot.
    bool openClient();

    // Returns false, after saying why through status(), when it cannot start.
    // The game is watched by its process name or, without one, as any game
    // program inside its folder (as Wine sees it). updateId is the client's own
    // id of the game, used in its log; it defaults to the product code.
    bool launch(const QString &name, const QString &product, const QString &process,
                const QString &folder = {}, const QString &updateId = {});

signals:
    void status(const QString &text);
    // What a launch is doing now, for a notification; unlike status() it is only
    // sent while launching, never for the end of a session.
    void progress(const QString &text);
    // Battle.net is updating the game and its own window is in view, showing
    // the progress, so a launch notification has nothing to add.
    void updating();
    // The game's process is up: nothing more to wait for.
    void playing();
    void busyChanged();
    // The time a Battle.net was kept running is up and it was stopped.
    void keepEnded();
    // The kept Battle.net is gone, closed by hand or after its time; says the text
    // that was shown for it, so that line can be taken down.
    void keepMessageGone(const QString &message);
    // The session is over: ok when the game ran and closed, not ok when
    // something went wrong and the user needs to see the status.
    void finished(bool ok);

private:
    QString m_keptMessage;
    enum State { Idle, WaitingForLogin, WaitingForGame, Updating, Playing, Keeping };

    void tick();
    void keepRunning();
    void endKeep();
    void finish(const QString &message, bool ok);
    void setState(State state);
    QString missingPiece() const;
    bool startClient(const QStringList &arguments);
    bool loggedIn();
    // Whether the Battle.net of this prefix is running, or one of another prefix.
    bool clientRunning() const;
    bool otherClientRunning() const;
    bool gameRunning() const;
    QString proton() const;
    UpdateState updateState() const;
    void stopPrefix();
    void hideClientWindow();
    // While this session starts Battle.net, a temporary Hyprland rule sends its
    // windows straight to a hidden workspace, before they are ever shown.
    // False when Hyprland cannot do that, and windows are hidden by polling.
    bool armHideRule();
    void disarmHideRule();
    void showClientWindow(bool focus = false);
    QString sessionPath() const;
    void writeSession(qint64 keepUntil = 0) const;
    void clearSession() const;

    Settings m_settings;
    State m_state = Idle;
    QTimer m_timer;
    QTimer m_hideTimer;
    QTimer m_keepTimer;
    QElapsedTimer m_clock;   // time in the current state
    QString m_name, m_product, m_process, m_folder, m_updateId;
    bool m_startedClient = false;  // this app owns the running Battle.net and stops it
    bool m_freshClient = false;    // this launch started it, so only a newer log counts
    bool m_ruleArmed = false;
    QString m_logPath;       // the newest log of the Battle.net this session talks to
    int m_lastPercent = -2;
    QDateTime m_startedAt;
    int m_waited = 0;
};
