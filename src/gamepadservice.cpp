#include "gamepadservice.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDir>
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
        qCInfo(lcApp) << "hotkey pressed; asking the open Omalaunch to show or hide";
        bus.call(QDBusMessage::createMethodCall("org.omalaunch.Games", "/Games", "org.omalaunch.Games", "ToggleFrom")
                     << QStringLiteral("controller"),
                 QDBus::NoBlock);
    } else {
        qCInfo(lcApp) << "hotkey pressed; starting Omalaunch";
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {"--controller"});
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
    // Holding Back for a second: steady with Steam running, which takes the
    // Guide button for itself. A shorter press, like Back with Start, is left alone.
    QTimer holdBack;
    holdBack.setSingleShot(true);
    holdBack.setInterval(1000);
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
        }
    });
    // The service ends a few seconds after the last controller goes; the udev
    // rule starts it again when one connects.
    QTimer idle;
    idle.setInterval(1000);
    QObject::connect(&idle, &QTimer::timeout, &app, [&] {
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
