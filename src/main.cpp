// omalaunch — one grid of the games installed from Steam and Battle.net.

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QGuiApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QKeyEvent>
#include <QKeySequence>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QQuickStyle>
#include <QUrl>

#include <QSocketNotifier>
#include <QTimer>

#include <csignal>
#include <sys/socket.h>
#include <unistd.h>

#include "backend.h"
#include "gamepad.h"
#include "gamepadservice.h"
#include "hyprland.h"
#include "logging.h"
#include "theme.h"
#include "themedicon.h"
#include "translator.h"

namespace {

int signalPipe[2];

// A signal handler may only do very little; it writes the signal number to a
// pipe, and the event loop reads it and quits normally.
void onSignal(int number) {
    const char byte = static_cast<char>(number);
    [[maybe_unused]] const auto written = ::write(signalPipe[0], &byte, 1);
}

// Logout, `pkill` and Ctrl+C end the app the normal way, so it can log why it
// stopped, stop Battle.net's leftovers and take down a launch pill.
void quitOnSignals(QCoreApplication &app) {
    if (::socketpair(AF_UNIX, SOCK_STREAM, 0, signalPipe) != 0)
        return;
    for (int number : {SIGTERM, SIGINT, SIGHUP})
        std::signal(number, onSignal);
    auto *notifier = new QSocketNotifier(signalPipe[1], QSocketNotifier::Read, &app);
    QObject::connect(notifier, &QSocketNotifier::activated, &app, [] {
        char byte = 0;
        [[maybe_unused]] const auto bytes = ::read(signalPipe[1], &byte, 1);
        qCInfo(lcApp) << "received signal" << int(byte) << "- quitting";
        QCoreApplication::quit();
    });
}

}

int main(int argc, char *argv[]) {
    // The theme-set hook runs this after every theme change, with no window.
    if (argc > 1 && QByteArray(argv[1]) == "--refresh-icon") {
        QCoreApplication hookApp(argc, argv);
        Log::install(QDir::homePath() + "/.local/state/omalaunch/omalaunch.log");
        qCInfo(lcTheme) << "theme-set hook: refreshing the launcher icon";
        ThemedIcon::refresh(true);
        return 0;
    }

    // Started by udev while a controller is connected: opens Omalaunch from its Guide button.
    if (argc > 1 && QByteArray(argv[1]) == "--gamepad-service")
        return GamepadService::run(argc, argv);
    // What the controllers look like to this app, for a bug report.
    if (argc > 1 && QByteArray(argv[1]) == "--controllers")
        return GamepadService::diagnose(argc, argv);

    // Headless modes, for front ends that use this app as their engine (the
    // Omarchy shell plugin): no window, and no D-Bus service, so they never
    // get in the way of the real window.
    if (argc > 1 && QByteArray(argv[1]) == "--list-json") {
        QCoreApplication listApp(argc, argv);
        listApp.setApplicationName("omalaunch");
        Log::install(QDir::homePath() + "/.local/state/omalaunch/omalaunch.log");
        qputenv("OMALAUNCH_OFFLINE", "1"); // listing must be quick; covers come from disk only
        Backend backend;
        fputs(backend.listJson().constData(), stdout);
        fputs("\n", stdout);
        return 0;
    }
    if (argc > 2 && QByteArray(argv[1]) == "--launch") {
        QCoreApplication launchApp(argc, argv);
        launchApp.setApplicationName("omalaunch");
        Log::install(QDir::homePath() + "/.local/state/omalaunch/omalaunch.log");
        quitOnSignals(launchApp);
        Backend backend;
        // A Steam game is handed over at once; a Battle.net game keeps this process
        // alive to watch it and clean up, exactly as the window version does.
        QObject::connect(&backend, &Backend::launched, &launchApp, [&launchApp](bool supervised) {
            if (!supervised)
                QTimer::singleShot(300, &launchApp, &QCoreApplication::quit);
        });
        // A Battle.net kept ready after the game needs this process to stop it later.
        QObject::connect(&backend, &Backend::sessionEnded, &launchApp, [&launchApp, &backend] {
            if (!backend.keeping())
                launchApp.quit();
        });
        QObject::connect(&backend, &Backend::keepEnded, &launchApp, &QCoreApplication::quit);
        QTimer::singleShot(0, &launchApp, [&] {
            if (!backend.launchById(QString::fromLocal8Bit(argv[2])))
                QCoreApplication::exit(1);
        });
        return launchApp.exec();
    }

    QElapsedTimer startup;
    startup.start();

    // A launcher is a grid of pictures and text; it does not need the GPU. Software
    // rendering keeps the graphics driver (tens of megabytes) out of memory, and
    // the app lighter for the games that run beside it. QSG_RHI_BACKEND or
    // QT_QUICK_BACKEND in the environment still choose the renderer.
    if (qEnvironmentVariableIsEmpty("QSG_RHI_BACKEND") && qEnvironmentVariableIsEmpty("QT_QUICK_BACKEND"))
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);

    // Qt would load GTK just to read a theme, which this app does not use, as it
    // paints everything from the Omarchy theme. The variable is only unset while
    // the application is created, so Steam and Battle.net, started from here,
    // still see the user's setting.
    const QByteArray platformTheme = qgetenv("QT_QPA_PLATFORMTHEME");
    const bool hadPlatformTheme = qEnvironmentVariableIsSet("QT_QPA_PLATFORMTHEME");
    qputenv("QT_QPA_PLATFORMTHEME", "");
    QGuiApplication app(argc, argv);
    if (hadPlatformTheme)
        qputenv("QT_QPA_PLATFORMTHEME", platformTheme);
    else
        qunsetenv("QT_QPA_PLATFORMTHEME");

    app.setApplicationName("omalaunch");
    app.setApplicationVersion("0.1.0");

    // Everything the app does goes to one log file, to be read back later.
    Log::install(QDir::homePath() + "/.local/state/omalaunch/omalaunch.log");

    // Matches the window to omalaunch.desktop, so the compositor (Wayland
    // app_id) and the launcher pick up the installed icon.
    app.setDesktopFileName("omalaunch");
    app.setWindowIcon(QIcon::fromTheme("omalaunch"));

    quitOnSignals(app);

    // `--couch` opens in couch mode (full screen, large), for a menu entry or key binding.
    bool couchRequested = false;
    bool fromController = false;
    for (int i = 1; i < argc; ++i) {
        if (QByteArray(argv[i]) == "--couch")
            couchRequested = true;
        else if (QByteArray(argv[i]) == "--controller")
            fromController = true;
    }

    // Only one copy may run: it supervises Battle.net, and a second one
    // would fight it over the same games. A second start asks the first to
    // show its window instead, then exits.
    auto bus = QDBusConnection::sessionBus();
    if (bus.isConnected() && !bus.registerService("org.omalaunch.Games")) {
        const auto reply = bus.call(QDBusMessage::createMethodCall("org.omalaunch.Games", "/Games",
                                                                    "org.omalaunch.Games", "ShowFrom")
                                        << (couchRequested ? QStringLiteral("couch") : fromController ? QStringLiteral("controller") : QString()),
                                    QDBus::Block, 2000);
        qCInfo(lcApp) << "already running; asked it to show its window:"
                      << (reply.type() == QDBusMessage::ReplyMessage ? "ok" : "no answer, starting anyway");
        if (reply.type() == QDBusMessage::ReplyMessage)
            return 0;
    }
    Log::logStartup();
    Log::Watchdog watchdog;

    // Keep the launcher icon in the theme's colors, and the hook that does it
    // on every theme change installed.
    {
        Log::Timer timer("icon and hook refresh");
        ThemedIcon::refresh(true);
    }

    QQuickStyle::setStyle("Material");

    // The window hides while a Battle.net game runs, and the app must outlive
    // it to stop Battle.net afterwards; the QML quits explicitly when done.
    app.setQuitOnLastWindowClosed(false);

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Backend backend;
    backend.setCouchRequested(couchRequested);
    backend.setOpenedFromController(fromController);
    if (bus.isConnected())
        bus.registerObject("/Games", &backend, QDBusConnection::ExportAllSlots);

    // Navigation keys go to the log with the item that held the focus, so a
    // report like "the arrows stopped working" can be read back.
    struct KeyLogger : QObject {
        Backend *backend = nullptr;
        Gamepad *gamepad = nullptr;
        bool eventFilter(QObject *watched, QEvent *event) override {
            if (event->type() != QEvent::KeyPress)
                return false;
            auto *key = static_cast<QKeyEvent *>(event);
            // A real key, not one made from a controller button: the hints name keys.
            if (backend && gamepad && !gamepad->sending() && qobject_cast<QQuickWindow *>(watched))
                backend->setUsingController(false);
            switch (key->key()) {
            case Qt::Key_Up: case Qt::Key_Down: case Qt::Key_Left: case Qt::Key_Right:
            case Qt::Key_Tab: case Qt::Key_Backtab: case Qt::Key_Return: case Qt::Key_Escape: {
                QString where = QStringLiteral("no window");
                if (auto *window = qobject_cast<QQuickWindow *>(watched)) {
                    QQuickItem *item = window->activeFocusItem();
                    where = item ? QString::fromLatin1(item->metaObject()->className()) + (item->objectName().isEmpty() ? "" : "#" + item->objectName())
                                 : QStringLiteral("no focus item");
                } else {
                    return false;  // log each key once, at the window
                }
                qCDebug(lcApp).noquote() << "key" << QKeySequence(key->key()).toString()
                                         << (key->isAutoRepeat() ? "(repeat)" : "") << "-> focus:" << where;
                break;
            }
            default: break;
            }
            return false;
        }
    } keyLogger;
    Gamepad gamepad;
    gamepad.start();
    QObject::connect(&gamepad, &Gamepad::used, &backend, [&backend, &gamepad] {
        backend.setPadStyle(gamepad.style());
        backend.setUsingController(true);
    });
    keyLogger.backend = &backend;
    keyLogger.gamepad = &gamepad;
    app.installEventFilter(&keyLogger);

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    {
        Log::Timer timer("load Main.qml", 500);
        engine.load(QUrl("qrc:/Main.qml"));
    }
    if (engine.rootObjects().isEmpty()) {
        qCCritical(lcApp) << "the window could not be loaded";
        return 1;
    }

    QObject::connect(&app, &QCoreApplication::aboutToQuit, &app, [startup] {
        qCInfo(lcApp) << "quitting after" << startup.elapsed() / 1000.0 << "s";
    });

    return app.exec();
}
