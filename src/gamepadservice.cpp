#include "gamepadservice.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QElapsedTimer>
#include <QProcess>
#include <QTextStream>
#include <QTimer>

#include <SDL3/SDL.h>

#include "gamepad.h"
#include "gamesconfig.h"
#include "hyprland.h"
#include "logging.h"

namespace GamepadService {

bool gameHasFocus(const QJsonObject &window) {
    const QString windowClass = window.value("class").toString();
    if (windowClass.isEmpty() || windowClass == "omalaunch")
        return false;
    const auto fullscreen = window.value("fullscreen");
    return windowClass.startsWith("steam_app_") || windowClass.contains("gamescope", Qt::CaseInsensitive)
        || fullscreen.toBool() || fullscreen.toInt() > 0;
}

namespace {

// The program's own path. After an upgrade replaces the file, the system calls the
// running one "... (deleted)"; the new file is at the path without that.
QString selfPath() {
    QString path = QCoreApplication::applicationFilePath();
    if (path.endsWith(" (deleted)"))
        path.chop(10);
    return path;
}

// Omalaunch is started in a scope of its own, not as a child of this listener:
// otherwise it, and every game it starts, would belong to the listener's unit and
// be ended with it when the controller goes.
void startOmalaunch() {
    const QString program = selfPath();
    const QString runner = QStandardPaths::findExecutable("systemd-run");
    if (!runner.isEmpty() && QProcess::startDetached(runner, {"--user", "--scope", "--quiet", "--collect", program, "--controller"}))
        return;
    QProcess::startDetached(program, {"--controller"});
}

void hotkeyPressed() {
    const QString home = QDir::homePath();
    const GamesConfig config = loadGamesConfig(home + "/.config/omalaunch/games.toml", home);
    if (!config.gamepadHotkey) {
        qCInfo(lcApp) << "hotkey pressed; it is off in the settings";
        return;
    }
    if (!config.gamepadOverGames && gameHasFocus(Hyprland::activeWindow())) {
        qCInfo(lcApp) << "hotkey pressed; a game has the focus, so it is left to the game";
        return;
    }
    auto bus = QDBusConnection::sessionBus();
    if (bus.isConnected() && bus.interface()->isServiceRegistered("org.omalaunch.Games")) {
        qCInfo(lcApp) << "hotkey pressed; asking the open Omalaunch to show";
        bus.call(QDBusMessage::createMethodCall("org.omalaunch.Games", "/Games", "org.omalaunch.Games", "ShowFrom")
                     << QStringLiteral("controller"),
                 QDBus::NoBlock);
    } else {
        qCInfo(lcApp) << "hotkey pressed; starting Omalaunch";
        startOmalaunch();
    }
}

}

int run(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    app.setApplicationName("omalaunch");
    Log::install(QDir::homePath() + "/.local/state/omalaunch/omalaunch.log");
    qCInfo(lcApp) << "controller hotkey service started";
    if (!Hyprland::available())
        qCWarning(lcApp) << "Hyprland is not reachable from here, so a game in front cannot be told from other windows";

    Gamepad pad;
    pad.setSendKeys(false);
    if (!pad.start())
        return 1;

    QElapsedTimer last;
    QElapsedTimer sinceHotkey;
    sinceHotkey.start();
    last.start();
    auto settings = [] {
        const QString home = QDir::homePath();
        return loadGamesConfig(home + "/.config/omalaunch/games.toml", home);
    };
    auto fire = [&] {
        if (sinceHotkey.elapsed() < 700)
            return;
        sinceHotkey.restart();
        hotkeyPressed();
    };
    // Holding Back for half a second: steady with Steam running, which takes the
    // Guide button for itself. Any other button pressed meanwhile cancels it, so
    // Back with Start (couch mode) never opens anything. It only opens Omalaunch;
    // B closes it.
    QTimer holdBack;
    holdBack.setSingleShot(true);
    holdBack.setInterval(500);
    QObject::connect(&holdBack, &QTimer::timeout, &app, fire);
    QObject::connect(&pad, &Gamepad::buttonChanged, &app, [&](int button, bool down) {
        if (button == SDL_GAMEPAD_BUTTON_GUIDE && down) {
            if (settings().gamepadGuide)
                fire();
        } else if (button == SDL_GAMEPAD_BUTTON_BACK) {
            if (down && !settings().gamepadGuide)
                holdBack.start();
            else
                holdBack.stop();
        } else if (down) {
            holdBack.stop();
        }
    });
    // The service ends a few seconds after the last controller goes; the udev
    // rule starts it again when one connects.
    // An upgrade replaces the program under a listener that is still running; it
    // ends with an error then, and its unit starts it again from the new file.
    const QDateTime started = QFileInfo(selfPath()).lastModified();
    QTimer idle;
    idle.setInterval(1000);
    QObject::connect(&idle, &QTimer::timeout, &app, [&] {
        const QDateTime now = QFileInfo(selfPath()).lastModified();
        if (now.isValid() && now != started) {
            qCInfo(lcApp) << "the program was upgraded; the hotkey service restarts";
            QCoreApplication::exit(75);
            return;
        }
        if (pad.count() > 0) {
            last.restart();
        } else if (last.elapsed() > 10000) {
            qCInfo(lcApp) << "no controller left; the hotkey service ends";
            QCoreApplication::quit();
        }
    });
    idle.start();
    return app.exec();
}

int diagnose(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    QTextStream out(stdout);
    Gamepad pad;
    pad.setSendKeys(false);
    if (!pad.start()) {
        out << "SDL could not start.\n";
        return 1;
    }
    QObject::connect(&pad, &Gamepad::connectedChanged, &app, [&](const QString &what, bool connected) {
        out << (connected ? "connected: " : "disconnected: ") << what << Qt::endl;
    });
    QObject::connect(&pad, &Gamepad::buttonChanged, &app, [&](int button, bool down) {
        out << "button " << SDL_GetGamepadStringForButton(SDL_GamepadButton(button)) << (down ? " down" : " up") << Qt::endl;
    });
    // Devices SDL has but cannot map are the usual reason a controller does nothing.
    QTimer::singleShot(600, &app, [&] {
        int count = 0;
        SDL_JoystickID *ids = SDL_GetJoysticks(&count);
        for (int i = 0; i < count; ++i) {
            if (!SDL_IsGamepad(ids[i]))
                out << "not a game controller for SDL (no button map): " << SDL_GetJoystickNameForID(ids[i]) << Qt::endl;
        }
        SDL_free(ids);
        out << "Press buttons on the controller; this ends after 15 seconds." << Qt::endl;
    });
    QTimer::singleShot(15000, &app, &QCoreApplication::quit);
    return app.exec();
}

}
