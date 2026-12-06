#include "battlenet.h"

#include <utility>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>

#include "battlenetinstall.h"
#include "hyprland.h"
#include "logging.h"
#include "processes.h"

namespace {
constexpr int LoginTimeoutSeconds = 120;
constexpr int GameTimeoutSeconds = 90;
constexpr int UpdateTimeoutSeconds = 3 * 3600;  // a big patch on a slow line
}

BattleNetSession::BattleNetSession(QObject *parent) : QObject(parent) {
    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &BattleNetSession::tick);
    // Fast enough that the Battle.net window is gone before it is noticed.
    m_hideTimer.setInterval(250);
    connect(&m_hideTimer, &QTimer::timeout, this, &BattleNetSession::hideClientWindow);
    m_keepTimer.setSingleShot(true);
    connect(&m_keepTimer, &QTimer::timeout, this, &BattleNetSession::endKeep);
    m_clock.start();
}

void BattleNetSession::setState(State state) {
    static const char *names[] = {"Idle", "WaitingForLogin", "WaitingForGame", "Updating", "Playing", "Keeping"};
    qCInfo(lcBattleNet) << "state" << names[m_state] << "->" << names[state] << "after" << m_clock.elapsed() / 1000 << "s";
    const bool wasBusy = busy();
    m_state = state;
    m_waited = 0;
    m_clock.restart();
    // The start of a launch is checked four times a second, so a login or a game
    // is noticed within a quarter of a second; a long game is checked once a second.
    m_timer.setInterval(state == WaitingForLogin || state == WaitingForGame ? 250 : 1000);
    if (busy() != wasBusy)
        emit busyChanged();
}

// Says what is missing instead of quietly doing less.
QString BattleNetSession::missingPiece() const {
    if (m_settings.exe.isEmpty())
        return tr("No installed Battle.net was found");
    QStringList needed{m_settings.exe};
    if (!m_settings.umu)
        needed << m_settings.runtime << m_settings.proton + "/proton";
    for (const QString &path : std::as_const(needed))
        if (path.isEmpty() || !QFileInfo::exists(path))
            return tr("Missing: %1").arg(path);
    if (m_settings.umu && QStandardPaths::findExecutable("umu-run").isEmpty())
        return tr("Missing: umu-launcher");
    if (m_settings.prefix.isEmpty() || !QFileInfo::exists(m_settings.prefix + "/pfx"))
        return tr("Missing Battle.net prefix: %1").arg(m_settings.prefix);
    return {};
}

bool BattleNetSession::clientRunning() const {
    for (const QString &prefix : BattleNet::runningPrefixes())
        if (BattleNet::samePrefix(prefix, m_settings.prefix))
            return true;
    return false;
}

bool BattleNetSession::otherClientRunning() const {
    for (const QString &prefix : BattleNet::runningPrefixes())
        if (!BattleNet::samePrefix(prefix, m_settings.prefix))
            return true;
    return false;
}

bool BattleNetSession::gameRunning() const {
    return m_process.isEmpty() ? Processes::windowsGameRunning(m_folder) : processRunning(m_process);
}

// The Proton of this setup. With umu it can change when Omarchy's launcher
// brings a newer GE-Proton, so the prefix is asked each time.
QString BattleNetSession::proton() const {
    if (m_settings.umu) {
        const QString current = BattleNet::protonOf(m_settings.prefix);
        if (!current.isEmpty())
            return current;
    }
    return m_settings.proton;
}

// The pattern is a plain piece of text, such as "Wow.exe". This runs every
// second on the window's thread, so it reads /proc instead of starting pgrep.
bool BattleNetSession::processRunning(const QString &pattern) {
    return Processes::commandLineContains(pattern);
}

BattleNetSession::~BattleNetSession() {
    disarmHideRule();
    // Quitting while a Battle.net is being kept for later stops it: nothing would
    // be left to stop it when the time is up.
    if (m_state == Keeping) {
        stopPrefix();
        clearSession();
    }
}

bool BattleNetSession::armHideRule() {
    // Battle.net's windows are class steam_proton (steam_app_battlenet with umu), titled "Battle.net Login"
    // and then "Battle.net". The rule is made once and switched on and off, so
    // it never piles up. It must be off again when the session ends, or a
    // Battle.net the user opens by hand would vanish too.
    m_ruleArmed = Hyprland::eval(
        R"(if omalaunch_bnet_rule then omalaunch_bnet_rule:set_enabled(true) else )"
        R"(omalaunch_bnet_rule = hl.window_rule({ match = { class = "^(steam_proton|steam_app_battlenet)$", title = "^Battle\\.net( Login)?$" }, )"
        R"(workspace = "special:omalaunch silent" }) end)");
    qCInfo(lcBattleNet) << "hide rule" << (m_ruleArmed ? "armed: Battle.net opens out of sight" : "unavailable; hiding by polling");
    return m_ruleArmed;
}

void BattleNetSession::disarmHideRule() {
    if (!m_ruleArmed)
        return;
    m_ruleArmed = false;
    const bool off = Hyprland::eval("if omalaunch_bnet_rule then omalaunch_bnet_rule:set_enabled(false) end");
    qCInfo(lcBattleNet) << "hide rule disarmed" << (off ? "ok" : "FAILED");
}

// Battle.net opens a big window we never need, because the game is started
// over its command line. Hyprland has no minimize, so the window goes to a
// hidden special workspace; it is still running there, and
// `hyprctl dispatch togglespecialworkspace omalaunch` brings it back. Only a
// client this session started is hidden, never one the user opened.
void BattleNetSession::hideClientWindow() {
    for (const auto &value : Hyprland::clients()) {
        const QJsonObject client = value.toObject();
        if (!client.value("title").toString().startsWith("Battle.net")
            || client.value("workspace").toObject().value("name").toString().startsWith("special:"))
            continue;
        const QString address = client.value("address").toString();
        const bool moved = Hyprland::dispatch(QString("hl.dsp.window.move({ workspace = \"special:omalaunch\", follow = false, "
                                   "window = \"address:%1\" })").arg(address),
                           "movetoworkspacesilent special:omalaunch,address:" + address);
        qCInfo(lcBattleNet) << "hid the Battle.net window" << address << (moved ? "ok" : "FAILED");
    }
}

bool BattleNetSession::startClient(const QStringList &arguments) {
    QProcess process;
    auto environment = QProcessEnvironment::systemEnvironment();
    if (m_settings.umu) {
        // The way Omarchy's own launcher runs it.
        process.setProgram("umu-run");
        process.setArguments(QStringList{m_settings.exe} + arguments);
        const QString current = proton();
        environment.insert("WINEPREFIX", m_settings.prefix);
        environment.insert("PROTONPATH", current.isEmpty() ? QStringLiteral("GE-Proton") : current);
        environment.insert("GAMEID", "umu-battlenet");
        environment.insert("PROTON_VERB", "run");
    } else {
        process.setProgram(m_settings.runtime);
        process.setArguments(QStringList{"--verb=run", "--", m_settings.proton + "/proton", "run", m_settings.exe}
                             + arguments);
        environment.insert("STEAM_COMPAT_CLIENT_INSTALL_PATH", m_settings.steamRoot);
        environment.insert("STEAM_COMPAT_DATA_PATH", m_settings.prefix);
    }
    process.setProcessEnvironment(environment);
    // Battle.net is noisy and outlives this call, so its output goes nowhere.
    process.setStandardOutputFile(QProcess::nullDevice());
    process.setStandardErrorFile(QProcess::nullDevice());
    const bool started = process.startDetached();
    qCInfo(lcBattleNet).noquote() << "start client" << (arguments.isEmpty() ? "(no arguments)" : arguments.join(' '))
                                  << (started ? "ok" : "FAILED") << "| prefix" << m_settings.prefix;
    return started;
}

// Battle.net writes this line to its log once it is logged in and ready to
// launch games. Every `Battle.net.exe --exec=...` we send starts a short second
// instance that logs "Leaving because another instance of battle.net is
// running" and exits, so those stub logs are skipped: the first log that is
// not one is the running client's. A log older than this launch belongs to a
// client we did not just start, which is fine as long as it says it is logged in.
bool BattleNetSession::loggedIn() {
    QDir logs(m_settings.prefix + "/pfx/drive_c/users/steamuser/AppData/Local/Battle.net/Logs");
    const auto files = logs.entryInfoList({"battle.net-*.log"}, QDir::Files, QDir::Time);
    Log::Timer timer("read battle.net log", 50);
    for (int i = 0; i < files.size() && i < 8; ++i) {
        if (m_freshClient && files[i].lastModified() < m_startedAt.addSecs(-2))
            return false;
        QFile file(files[i].absoluteFilePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QByteArray text = file.readAll();
        if (text.contains("Leaving because another instance of battle.net is running"))
            continue;
        const bool ok = text.contains("Logged into Battle.net successfully");
        if (ok)
            m_logPath = files[i].absoluteFilePath();
        return ok;
    }
    return false;
}

// Battle.net logs "Update started: <product>" and "Update completed: <product>"
// (the product in lower case) in the log of the run that is logged in. The
// update is running when the last start comes after the last completion. Its
// progress is a fraction in the product's "InstallState" lines.
BattleNetSession::UpdateState BattleNetSession::parseUpdate(const QByteArray &text, const QString &product) {
    UpdateState state;
    const QByteArray id = product.toLower().toUtf8();
    const qsizetype started = text.lastIndexOf("Update started: " + id);
    const qsizetype completed = text.lastIndexOf("Update completed: " + id);
    state.running = started >= 0 && started > completed;
    if (state.running) {
        const qsizetype line = text.lastIndexOf("InstallState (" + id + "): currentOperationStatus=Running");
        if (line >= 0) {
            qsizetype end = text.indexOf('\n', line);
            if (end < 0)
                end = text.size();
            const qsizetype at = text.indexOf(" progress=", line);
            if (at >= 0 && at < end) {
                qsizetype stop = text.indexOf(' ', at + 10);
                if (stop < 0 || stop > end)
                    stop = end;
                state.percent = qRound(text.mid(at + 10, stop - at - 10).trimmed().toDouble() * 100);
            }
        }
    }
    return state;
}

BattleNetSession::UpdateState BattleNetSession::updateState() const {
    QFile file(m_logPath);
    if (m_logPath.isEmpty() || !file.open(QIODevice::ReadOnly))
        return {};
    return parseUpdate(file.readAll(), m_updateId);
}

// Moves the Battle.net window back into view. Used when something failed, so
// the user can log in or fix whatever Battle.net is asking for.
void BattleNetSession::showClientWindow(bool focus) {
    const int workspace = Hyprland::activeWorkspaceId();
    if (workspace <= 0)
        return;
    for (const auto &value : Hyprland::clients()) {
        const QJsonObject client = value.toObject();
        if (!client.value("title").toString().startsWith("Battle.net")
            || client.value("workspace").toObject().value("name").toString() != "special:omalaunch")
            continue;
        const QString address = client.value("address").toString();
        const bool moved = Hyprland::dispatch(QString("hl.dsp.window.move({ workspace = \"%1\", follow = false, "
                                   "window = \"address:%2\" })").arg(workspace).arg(address),
                           QString("movetoworkspacesilent %1,address:%2").arg(workspace).arg(address));
        qCInfo(lcBattleNet) << "brought the Battle.net window back" << (moved ? "ok" : "FAILED");
        if (focus)
            Hyprland::dispatch(QString("hl.dsp.focus({ window = \"address:%1\" })").arg(address),
                               "focuswindow address:" + address);
    }
}

// A small file that says "this app started Battle.net and is watching a game".
// If the app is killed, the next start reads it and cleans up; a normal end
// removes it.
QString BattleNetSession::sessionPath() const {
    return m_settings.stateDir.isEmpty() ? QString() : m_settings.stateDir + "/session.json";
}

void BattleNetSession::writeSession(qint64 keepUntil) const {
    if (sessionPath().isEmpty())
        return;
    QDir().mkpath(m_settings.stateDir);
    QFile file(sessionPath());
    QJsonObject session{{"name", m_name}, {"process", m_process}, {"folder", m_folder}};
    if (keepUntil > 0)
        session.insert("keepUntil", keepUntil);  // seconds since the epoch
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        file.write(QJsonDocument(session).toJson());
}

void BattleNetSession::clearSession() const {
    if (!sessionPath().isEmpty())
        QFile::remove(sessionPath());
}

void BattleNetSession::recover() {
    QFile file(sessionPath());
    if (busy() || sessionPath().isEmpty() || !file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject session = QJsonDocument::fromJson(file.readAll()).object();
    file.close();

    // A run that was killed may have left the hide rule on.
    m_ruleArmed = true;
    disarmHideRule();
    qCInfo(lcBattleNet) << "found a session file from an earlier run:" << session.value("name").toString();
    if (!clientRunning()) {
        qCInfo(lcBattleNet) << "Battle.net is not running; removed the stale session file";
        clearSession();
        return;
    }
    m_name = session.value("name").toString();
    m_process = session.value("process").toString();
    m_folder = session.value("folder").toString();
    m_startedClient = true;
    // An earlier run that was killed while it kept Battle.net for later: keep
    // it for the time that is left, or stop it if that has passed.
    const qint64 keepUntil = qint64(session.value("keepUntil").toDouble());
    if (keepUntil > 0) {
        const qint64 left = keepUntil - QDateTime::currentSecsSinceEpoch();
        if (left > 0) {
            qCInfo(lcBattleNet) << "still keeping Battle.net for" << left << "s";
            setState(Keeping);
            m_keepTimer.start(int(left * 1000));
            m_timer.start();
        } else {
            qCInfo(lcBattleNet) << "the kept Battle.net is past its time; stopping it";
            stopPrefix();
            clearSession();
        }
        return;
    }
    if (gameRunning()) {
        emit status(tr("%1 is running").arg(m_name));
        setState(Playing);
        m_timer.start();
    } else {
        stopPrefix();
        clearSession();
        emit status(tr("Stopped a Battle.net left over from an earlier session"));
    }
}

bool BattleNetSession::openClient() {
    if (busy()) {
        emit status(tr("Battle.net is busy, wait for the current game"));
        return false;
    }
    if (const QString problem = missingPiece(); !problem.isEmpty()) {
        emit status(problem);
        return false;
    }
    if (otherClientRunning()) {
        emit status(tr("A Battle.net from another setup is running. Quit it first."));
        return false;
    }
    if (m_state == Keeping) {
        qCInfo(lcBattleNet) << "the kept Battle.net is opened by hand; it is not stopped by this app any more";
        m_keepTimer.stop();
        m_timer.stop();
        clearSession();
        setState(Idle);
        emit keepMessageGone(std::exchange(m_keptMessage, QString()));
    }
    m_startedClient = false;
    if (!clientRunning()) {
        qCInfo(lcBattleNet) << "opening Battle.net";
        // Omarchy's launcher also matches Battle.net's text size to the screen.
        if (m_settings.umu && BattleNet::samePrefix(m_settings.prefix, QDir::homePath() + "/Games/battlenet")
            && !QStandardPaths::findExecutable("omarchy-launch-battlenet").isEmpty()
            && QProcess::startDetached("omarchy-launch-battlenet", {}))
            return true;
        if (startClient({}))
            return true;
        emit status(tr("Could not start Battle.net"));
        return false;
    }
    // Already running: its window may be on the hidden workspace or elsewhere.
    qCInfo(lcBattleNet) << "Battle.net is running; bringing its window forward";
    const int workspace = Hyprland::activeWorkspaceId();
    for (const auto &value : Hyprland::clients()) {
        const QJsonObject client = value.toObject();
        if (!client.value("title").toString().startsWith("Battle.net"))
            continue;
        const QString address = client.value("address").toString();
        if (workspace > 0 && client.value("workspace").toObject().value("name").toString() == "special:omalaunch")
            Hyprland::dispatch(QString("hl.dsp.window.move({ workspace = \"%1\", follow = false, window = \"address:%2\" })")
                                   .arg(workspace).arg(address),
                               QString("movetoworkspacesilent %1,address:%2").arg(workspace).arg(address));
        Hyprland::dispatch(QString("hl.dsp.focus({ window = \"address:%1\" })").arg(address),
                           "focuswindow address:" + address);
    }
    return true;
}

bool BattleNetSession::launch(const QString &name, const QString &product, const QString &process,
                              const QString &folder, const QString &updateId) {
    if (busy())
        return false;
    if (const QString problem = missingPiece(); !problem.isEmpty()) {
        emit status(problem);
        return false;
    }
    if (otherClientRunning()) {
        emit status(tr("A Battle.net from another setup is running. Quit it first."));
        return false;
    }
    if (product.isEmpty() || (process.isEmpty() && folder.isEmpty())) {
        emit status(tr("%1 needs a product and a process in games.toml").arg(name));
        return false;
    }

    qCInfo(lcBattleNet) << "launch" << name << "product" << product << "process" << process;
    m_name = name;
    m_product = product;
    m_process = process;
    m_folder = folder;
    m_updateId = updateId.isEmpty() ? product : updateId;
    m_startedAt = QDateTime::currentDateTime();
    // A Battle.net this app kept running after the last game is still ours to stop.
    const bool wasKept = m_state == Keeping;
    if (wasKept) {
        m_keepTimer.stop();
        clearSession();
    }
    const bool running = clientRunning();
    m_startedClient = !running || wasKept;
    m_freshClient = !running;
    qCInfo(lcBattleNet) << (!running ? "Battle.net is not running; starting it"
                                     : wasKept ? "Battle.net is still running from the last game; reusing it"
                                               : "Battle.net is already running; reusing it");

    if (!running) {
        // The session file goes first: if the app dies after the rule is on,
        // the next start reads it and switches the rule off again. The rule
        // has to be on before the first Battle.net window opens.
        writeSession();
        if (!armHideRule())
            m_hideTimer.start();
        if (!startClient({})) {
            disarmHideRule();
            m_hideTimer.stop();
            clearSession();
            emit status(tr("Could not start Battle.net"));
            return false;
        }
        emit status(tr("Starting Battle.net…"));
        emit progress(tr("Starting Battle.net…"));
    } else {
        emit status(tr("Waiting for Battle.net…"));
        emit progress(tr("Waiting for login…"));
    }
    setState(WaitingForLogin);
    m_timer.start();
    return true;
}

void BattleNetSession::tick() {
    m_waited = int(m_clock.elapsed() / 1000);
    switch (m_state) {
    case WaitingForLogin:
        if (loggedIn()) {
            if (!startClient({"--exec=launch " + m_product}))
                return finish(tr("Could not send the launch request to Battle.net"), false);
            emit status(tr("Starting %1…").arg(m_name));
            emit progress(tr("Launching the game…"));
            setState(WaitingForGame);
        } else if (m_waited > LoginTimeoutSeconds) {
            finish(tr("Battle.net needs you to log in. Its window is back."), false);
        }
        break;
    case WaitingForGame:
        if (gameRunning()) {
            emit status(tr("%1 is running").arg(m_name));
            setState(Playing);
            emit playing();
            // Battle.net's window has stayed out of sight until now; from here
            // it is left where it is, so it can be looked at on purpose.
            m_hideTimer.stop();
            disarmHideRule();
        } else if (updateState().running) {
            // Battle.net is updating the game first. Show its window, so the
            // update can be watched, and wait for it as long as it takes.
            qCInfo(lcBattleNet) << "Battle.net is updating" << m_name << "; showing its window";
            m_hideTimer.stop();
            disarmHideRule();
            if (m_startedClient)
                showClientWindow(true);
            m_lastPercent = -2;
            emit status(tr("Updating %1…").arg(m_name));
            emit updating();
            setState(Updating);
        } else if (m_waited > GameTimeoutSeconds) {
            finish(tr("Battle.net did not start %1. Its window is back.").arg(m_name), false);
        }
        break;
    case Updating: {
        if (!clientRunning())
            return finish(tr("Battle.net closed while updating %1").arg(m_name), false);
        const UpdateState update = updateState();
        if (update.running) {
            if (update.percent != m_lastPercent && update.percent >= 0) {
                m_lastPercent = update.percent;
                emit status(tr("Updating %1… %2%").arg(m_name).arg(update.percent));
            }
            if (m_waited > UpdateTimeoutSeconds)
                finish(tr("The update of %1 is taking too long. Battle.net is still open.").arg(m_name), false);
        } else if (gameRunning()) {
            emit status(tr("%1 is running").arg(m_name));
            setState(Playing);
            emit playing();
        } else {
            // Battle.net drops the launch request it got during an update and
            // stops at the Play button, so it is asked again.
            qCInfo(lcBattleNet) << "update done; asking Battle.net to launch" << m_product << "again";
            if (!startClient({"--exec=launch " + m_product}))
                return finish(tr("Could not send the launch request to Battle.net"), false);
            emit status(tr("Starting %1…").arg(m_name));
            emit progress(tr("Launching the game…"));
            setState(WaitingForGame);
        }
        break;
    }
    case Playing:
        if (!gameRunning()) {
            if (m_startedClient && m_settings.keepMinutes > 0 && clientRunning())
                return keepRunning();
            if (m_startedClient)
                stopPrefix();
            finish(m_startedClient ? tr("%1 closed, Battle.net stopped").arg(m_name)
                                   : tr("%1 closed").arg(m_name),
                   true);
        }
        break;
    case Keeping:
        // Closed by hand: nothing is being kept any more, and the message goes.
        if (!clientRunning()) {
            qCInfo(lcBattleNet) << "the kept Battle.net was closed; nothing is kept any more";
            m_keepTimer.stop();
            m_timer.stop();
            clearSession();
            setState(Idle);
            emit keepMessageGone(std::exchange(m_keptMessage, QString()));
            emit keepEnded();
        }
        break;
    case Idle:
        m_timer.stop();
        break;
    }
}

// The game is over but Battle.net is left running, logged in, for a while: the
// next launch (after a crash, a relog, or another Blizzard game) is then
// instant. The session file says until when, so a killed app cleans up.
void BattleNetSession::keepRunning() {
    const int minutes = m_settings.keepMinutes;
    qCInfo(lcBattleNet) << "keeping Battle.net running for" << minutes << "min after" << m_name << "closed";
    m_hideTimer.stop();
    writeSession(QDateTime::currentSecsSinceEpoch() + qint64(minutes) * 60);
    m_keepTimer.start(minutes * 60 * 1000);
    setState(Keeping);
    // Watched every second from here, so a Battle.net closed by hand is noticed.
    m_timer.start();
    m_keptMessage = tr("%1 closed, Battle.net kept ready for %2 min").arg(m_name).arg(minutes);
    emit status(m_keptMessage);
    emit finished(true);
}

void BattleNetSession::endKeep() {
    if (m_state != Keeping)
        return;
    qCInfo(lcBattleNet) << "the time Battle.net was kept for is up; stopping it";
    stopPrefix();
    clearSession();
    m_timer.stop();
    setState(Idle);
    emit keepMessageGone(std::exchange(m_keptMessage, QString()));
    emit keepEnded();
}

// Stops only this prefix's Wine server, which ends Battle.net and everything
// it started. Killing the Proton wrapper alone leaves them all running.
void BattleNetSession::stopPrefix() {
    const QString current = proton();
    if (current.isEmpty()) {
        qCWarning(lcBattleNet) << "cannot stop Battle.net: its Proton was not found";
        return;
    }
    QProcess process;
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("WINEPREFIX", m_settings.prefix + "/pfx");
    process.setProcessEnvironment(environment);
    Log::Timer timer("wineserver -k", 1000);
    process.start(current + "/files/bin/wineserver", {"-k"});
    const bool done = process.waitForFinished(10000);
    qCInfo(lcBattleNet) << "wineserver -k" << (done ? "exit code " + QString::number(process.exitCode()) : "TIMED OUT");
}

void BattleNetSession::finish(const QString &message, bool ok) {
    disarmHideRule();
    if (ok)
        qCInfo(lcBattleNet) << "session finished ok:" << message;
    else
        qCWarning(lcBattleNet) << "session finished with a problem:" << message;
    m_timer.stop();
    m_hideTimer.stop();
    clearSession();
    // When it went wrong the window must be reachable, or there is no way to
    // log in or answer what Battle.net is asking. Battle.net stays running for
    // the same reason; the message says what is going on.
    if (!ok && m_startedClient)
        showClientWindow();
    setState(Idle);
    emit status(message);
    emit finished(ok);
}
