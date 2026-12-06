#include <QDir>
#include <QUuid>
#include <QJsonDocument>
#include <QImage>
#include <QBuffer>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "battlenetart.h"
#include "configeditor.h"
#include "coverfetcher.h"
#include "gamemodel.h"
#include "battlenet.h"
#include "gamesconfig.h"
#include "gamepadmap.h"
#include "gamepadservice.h"
#include "shortcut.h"
#include "heroic.h"
#include "launchwatch.h"
#include "notifier.h"
#include "osd.h"
#include "playhistory.h"
#include "battlenetinstall.h"
#include <QScopeGuard>
#include "processes.h"
#include "shops.h"
#include "steamscanner.h"
#include "theme.h"
#include "themedicon.h"
#include "translator.h"

class OmalaunchTests : public QObject {
    Q_OBJECT

private slots:
    void scannerListsOnlyInstalledGames()
    {
        QTemporaryDir root;
        makeSteam(root.path());
        const auto games = SteamScanner::scan(root.path() + "/Steam");

        QStringList names;
        for (const auto &game : games)
            names << game.name;
        names.sort();
        // Proton is a tool, and Unfinished is not fully installed.
        QCOMPARE(names, QStringList({"Valheim", "Zorro"}));
    }

    void scannerFindsGamesInExtraLibrariesAndSkipsMissingOnes()
    {
        QTemporaryDir root;
        makeSteam(root.path());
        const auto directories = SteamScanner::libraryDirectories(root.path() + "/Steam");
        // The default folder and the extra library; /nonexistent is skipped.
        QCOMPARE(directories.size(), 2);
    }

    void scannerPrefersTheTallCover()
    {
        QTemporaryDir root;
        makeSteam(root.path());
        const auto games = SteamScanner::scan(root.path() + "/Steam");
        for (const auto &game : games)
            if (game.name == "Valheim")
                QVERIFY(game.cover.endsWith("library_600x900.jpg"));
    }

    void scannerFindsNewerCacheNamesAndSkipsTheIcon()
    {
        QTemporaryDir root;
        const QString cache = root.path() + "/appcache/librarycache/";
        write(cache + "7/aaa.jpg", "icon");
        write(cache + "7/bbb/library_capsule.jpg", "x");
        write(cache + "7/ccc/library_header.jpg", "x");
        QVERIFY(SteamScanner::findCover(root.path(), "7").endsWith("library_capsule.jpg"));
        QFile::remove(cache + "7/bbb/library_capsule.jpg");
        QVERIFY(SteamScanner::findCover(root.path(), "7").endsWith("library_header.jpg"));
        QFile::remove(cache + "7/ccc/library_header.jpg");
        QVERIFY(SteamScanner::findCover(root.path(), "7").isEmpty());
    }

    void initTestCase()
    {
        // No test may reach the network.
        qputenv("OMALAUNCH_OFFLINE", "1");
    }

    void battleNetKeyArtComesFromTheClientsCache()
    {
        QTemporaryDir root;
        const QString cache = root.path() + "/prefix/pfx/drive_c/users/steamuser/AppData/Local/Battle.net/Cache";
        // One manifest names the product's key art; another holds the file's hash.
        write(cache + "/aa/bb/products",
              "{\"products\":[{\"id\":\"WoWF\",\"base\":{\"key_art\":\"wow#WOW_FOREVER_KEY_ART\"}},"
              "{\"id\":\"Other\",\"base\":{\"key_art\":\"x#OTHER_KEY_ART\"}}],\"KEY_ART\":1}");
        write(cache + "/cc/dd/files",
              "{\"files\":{\"default\":{\"wow#WOW_FOREVER_KEY_ART\":"
              "{\"hash\":\"d36c5deb8c5b9965bbdd286eb1459377\",\"name\":\"x.jpg\"}}}}");
        write(cache + "/d3/6c/d36c5deb8c5b9965bbdd286eb1459377", QByteArray("\xFF\xD8\xFF\xE0jpegdata"));
        const QString dest = root.path() + "/covers";

        const QString cover = BattleNetArt::findCover(root.path() + "/prefix", "wowf", dest);
        QVERIFY(cover.endsWith("/covers/wowf.jpg"));
        QVERIFY(QFileInfo::exists(cover));
        // A product the client does not list, or a prefix without a cache, gets nothing.
        const QString other = root.path() + "/other-covers";
        QVERIFY(BattleNetArt::findCover(root.path() + "/prefix", "Nope", other).isEmpty());
        QVERIFY(BattleNetArt::findCover(root.path() + "/elsewhere", "WoWF", other).isEmpty());
        // Once copied, the art is still found after the client's cache is gone.
        QDir(cache).removeRecursively();
        QCOMPARE(BattleNetArt::findCover(root.path() + "/prefix", "WoWF", dest), cover);
    }

    void coverFetcherPicksTheExactNameFromSteamsSearch()
    {
        const auto search = QJsonDocument::fromJson(
            "{\"items\":[{\"id\":111,\"name\":\"Hades II: Demo\"},{\"id\":222,\"name\":\"Hades II\u2122\"}]}");
        QCOMPARE(CoverFetcher::appIdFromSearch(search, "hades ii"), QString("222"));
        QVERIFY(CoverFetcher::appIdFromSearch(search, "Hades").isEmpty());
        QVERIFY(CoverFetcher::appIdFromSearch(QJsonDocument(), "Hades II").isEmpty());
        QVERIFY(CoverFetcher::appIdFromSearch(search, "").isEmpty());
    }

    void coverFetcherChecksWhatItDownloaded()
    {
        QImage picture(300, 450, QImage::Format_RGB32);
        picture.fill(Qt::blue);
        QByteArray jpeg;
        QBuffer buffer(&jpeg);
        buffer.open(QIODevice::WriteOnly);
        picture.save(&buffer, "JPG");
        QVERIFY(CoverFetcher::isUsableImage(jpeg));
        QVERIFY(!CoverFetcher::isUsableImage("<html>not found</html>"));
        QVERIFY(!CoverFetcher::isUsableImage({}));
        QImage icon(32, 32, QImage::Format_RGB32);
        icon.fill(Qt::red);
        QByteArray small;
        QBuffer smallBuffer(&small);
        smallBuffer.open(QIODevice::WriteOnly);
        icon.save(&smallBuffer, "JPG");
        QVERIFY(!CoverFetcher::isUsableImage(small));
    }

    void coverFetcherKeepsDownloadsAndDoesNothingOffline()
    {
        QTemporaryDir root;
        CoverFetcher fetcher(root.path());
        QCOMPARE(CoverFetcher::fileKey("steam:892970"), QString("steam_892970"));
        QVERIFY(fetcher.cached("steam:1").isEmpty());
        write(root.path() + "/steam_1.jpg", "x");
        QCOMPARE(fetcher.cached("steam:1"), root.path() + "/steam_1.jpg");
        // Disabled, it never queues a request (which would need the network).
        fetcher.setEnabled(false);
        QSignalSpy spy(&fetcher, &CoverFetcher::ready);
        fetcher.request("steam:2", "Game", "2");
        QTest::qWait(50);
        QCOMPARE(spy.count(), 0);
        QCOMPARE(CoverFetcher::imageUrls("5").first(), QString("https://cdn.cloudflare.steamstatic.com/steam/apps/5/library_600x900.jpg"));
    }

    void processScanFindsARunningProgramWithoutForking()
    {
        QProcess child;
        child.start("sleep", {"31337.1234"});
        QVERIFY(child.waitForStarted());
        QVERIFY(BattleNetSession::processRunning("sleep 31337.1234"));
        QVERIFY(BattleNetSession::processRunning("31337.1234"));
        QVERIFY(!BattleNetSession::processRunning("absent-" + QUuid::createUuid().toString()));
        child.kill();
        child.waitForFinished();
        QVERIFY(!BattleNetSession::processRunning("sleep 31337.1234"));
    }

    void battleNetLogTellsWhenAGameIsUpdating()
    {
        // Lines as Battle.net wrote them while WoW updated.
        const QByteArray idle = "D [InstallManager] {Main} Update completed: wowf\n";
        QVERIFY(!BattleNetSession::parseUpdate(idle, "WoWF").running);
        QVERIFY(!BattleNetSession::parseUpdate("", "WoWF").running);

        const QByteArray started =
            "D 2026-11-11 18:48:30.202041 [InstallManager] {Main} Update started: wowf\n"
            "D [ProductState] {Main} InstallState (wowf): currentOperationStatus=Running bytesToDownload=141680197 "
            "downloadRate=165 downloadRemaining=141680197 progress=0.425 playableProgress=1 estimatedTimeSeconds=17196\n";
        const auto running = BattleNetSession::parseUpdate(started, "WoWF");
        QVERIFY(running.running);
        QCOMPARE(running.percent, 43);

        // Another game's update does not count; neither does one that finished.
        QVERIFY(!BattleNetSession::parseUpdate(started, "Pro").running);
        QVERIFY(!BattleNetSession::parseUpdate(started + "D [InstallManager] {Main} Update completed: wowf\n", "WoWF").running);
        // An update that starts again after finishing is running.
        QVERIFY(BattleNetSession::parseUpdate("Update started: wowf\nUpdate completed: wowf\nUpdate started: wowf\n", "WoWF").running);
        QCOMPARE(BattleNetSession::parseUpdate("Update started: wowf\n", "WoWF").percent, -1);
    }

    void notificationArgumentsReplaceTheEarlierOne()
    {
        const auto first = Notifier::arguments("World of Warcraft", "Starting Battle.net…", Notifier::Normal, 30000, 0);
        QVERIFY(first.contains("--print-id"));
        QVERIFY(first.contains("--urgency=normal"));
        QVERIFY(first.contains("--expire-time=30000"));
        QVERIFY(first.contains("--app-name=Games"));
        QVERIFY(!first.join(' ').contains("--replace-id"));
        QCOMPARE(first.mid(first.size() - 2), QStringList({"World of Warcraft", "Starting Battle.net…"}));

        const auto next = Notifier::arguments("World of Warcraft", "Launching the game…", Notifier::Normal, 30000, 77);
        QVERIFY(next.contains("--replace-id=77"));

        const auto failure = Notifier::arguments("WoW", "Battle.net needs you to log in", Notifier::Critical, 0, 77);
        QVERIFY(failure.contains("--urgency=critical"));
        QVERIFY(failure.contains("--expire-time=0"));
    }

    void osdPayloadIsTheJsonTheShellTakes()
    {
        const auto json = QJsonDocument::fromJson(Osd::payload("Launching the game…", 0)).object();
        QCOMPARE(json.value("message").toString(), QString("Launching the game…"));
        QCOMPARE(json.value("duration").toInt(-1), 0);
        QVERIFY(!json.value("icon").toString().isEmpty());
        QCOMPARE(QJsonDocument::fromJson(Osd::payload("Starting…", 4000)).object().value("duration").toInt(), 4000);
        // The pill shows about 20 characters; every message used must fit.
        for (const QString &message : {QString("Starting Battle.net…"), QString("Launching the game…"),
                                       QString("Waiting for login…"), QString("Starting…")})
            QVERIFY2(message.size() <= 21, qPrintable(message));
    }

    void backendListsGamesAsJsonInGridOrder()
    {
        QTemporaryDir home;
        makeSteam(home.path() + "/.local/share");
        write(home.path() + "/.local/share/Steam/steamapps/appmanifest_9.acf", manifest("9", "Aaa Game", 4));
        Backend backend(home.path());
        const auto games = QJsonDocument::fromJson(backend.listJson()).array();
        QVERIFY(games.size() >= 2);
        const auto first = games.at(0).toObject();
        QVERIFY(!first.value("id").toString().isEmpty());
        QVERIFY(first.contains("name") && first.contains("cover") && first.contains("store"));
        // The same order the grid shows.
        for (int row = 0; row < games.size(); ++row)
            QCOMPARE(games.at(row).toObject().value("id").toString(), backend.games()->data(backend.games()->index(row, 0), GameModel::GameIdRole).toString());
        QVERIFY(!backend.launchById("steam:no-such-game"));
    }

    void steamIsNeverStartedTwice()
    {
        // None running: Steam is started and starts the game.
        QCOMPARE(SteamScanner::launchArguments("892970", 0), QStringList({"steam://rungameid/892970"}));
        // One or more running: the game is only handed over, Steam is not started.
        QCOMPARE(SteamScanner::launchArguments("892970", 1), QStringList({"-ifrunning", "steam://rungameid/892970"}));
        QCOMPARE(SteamScanner::launchArguments("892970", 2), QStringList({"-ifrunning", "steam://rungameid/892970"}));
    }

    void programCountLooksAtTheProgramNotItsArguments()
    {
        const QString unique = "unique-" + QUuid::createUuid().toString(QUuid::Id128);
        QProcess child;
        // The shell's extra argument is only a name; the shell itself waits.
        child.start("/bin/sh", {"-c", "sleep 30; true", unique});
        QVERIFY(child.waitForStarted());
        // The child may not have replaced itself with sleep yet.
        QTRY_VERIFY(Processes::commandLineContains(unique));
        // The text is only an argument of the shell, so no program matches it...
        QCOMPARE(Processes::countByProgram(unique), 0);
        // ...while the shell itself is found.
        QVERIFY(Processes::countByProgram("/bin/sh") >= 1);
        child.kill();
        child.waitForFinished();
    }

    void configCanTurnOnlineCoversOff()
    {
        QVERIFY(parseGamesConfig("", "/h").onlineCovers);
        QVERIFY(!parseGamesConfig("[covers]\nonline = false # no downloads\n", "/h").onlineCovers);
        QVERIFY(parseGamesConfig("[covers]\nonline = true\n", "/h").onlineCovers);
    }

    void couchSettingsAreSavedAndAsked()
    {
        QTemporaryDir home;
        QVERIFY(home.isValid());
        Backend backend(home.path());
        QVERIFY(!backend.couchAtStart());
        QVERIFY(backend.couchForController());
        backend.setCouchRequested(true);
        QVERIFY(backend.couchAtStart());
        backend.setCouchRequested(false);
        QVERIFY(backend.setSetting("couch.default", true));
        QVERIFY(backend.setSetting("couch.controller", false));
        QVERIFY(backend.couchAtStart());
        QVERIFY(!backend.couchForController());
        QVERIFY(backend.settings().value("couchDefault").toBool());
    }

    void controllerButtonsStandForTheKeysTheWindowKnows()
    {
        using namespace PadMap;
        Mapper pad;
        QCOMPARE(pad.button(Button::A, true).value(0).key, int(Qt::Key_Return));
        QVERIFY(pad.button(Button::A, false).isEmpty());
        QCOMPARE(pad.button(Button::B, true).value(0).key, int(Qt::Key_Escape));
        QCOMPARE(pad.button(Button::Y, true).value(0).key, int(Qt::Key_F1));
        const auto search = pad.button(Button::X, true).value(0);
        QCOMPARE(search.key, int(Qt::Key_F));
        QVERIFY(search.modifiers & Qt::ControlModifier);
        QCOMPARE(pad.button(Button::RightShoulder, true).value(0).key, int(Qt::Key_Tab));
        const auto back = pad.button(Button::LeftShoulder, true).value(0);
        QCOMPARE(back.key, int(Qt::Key_Backtab));
        QVERIFY(back.modifiers & Qt::ShiftModifier);
        const auto settings = pad.button(Button::Start, true).value(0);
        QCOMPARE(settings.key, int(Qt::Key_Comma));
        QVERIFY(settings.modifiers & Qt::ControlModifier);
        // Back held with Start is couch mode, and Start alone is the settings again after.
        pad.button(Button::Back, true);
        QCOMPARE(pad.button(Button::Start, true).value(0).key, int(Qt::Key_F11));
        pad.button(Button::Back, false);
        QCOMPARE(pad.button(Button::Start, true).value(0).key, int(Qt::Key_Comma));
    }

    void controllerDirectionsRepeatWhileHeldAndFallBack()
    {
        using namespace PadMap;
        Mapper pad;
        QCOMPARE(pad.held().key, 0);
        const auto down = pad.button(Button::Down, true);
        QVERIFY(down.value(0).repeats);
        QCOMPARE(pad.held().key, int(Qt::Key_Down));
        // A second direction takes over, and the first comes back when it is let go.
        pad.button(Button::Right, true);
        QCOMPARE(pad.held().key, int(Qt::Key_Right));
        pad.button(Button::Right, false);
        QCOMPARE(pad.held().key, int(Qt::Key_Down));
        pad.button(Button::Down, false);
        QCOMPARE(pad.held().key, 0);
    }

    void controllerStickNeedsAFirmPushAndLetsGoPastALittle()
    {
        using namespace PadMap;
        Mapper pad;
        QVERIFY(pad.axis(true, 9000).isEmpty());       // a light touch is nothing
        QCOMPARE(pad.axis(true, 20000).value(0).key, int(Qt::Key_Down));
        QVERIFY(pad.axis(true, 12000).isEmpty());      // still held, no second press
        QCOMPARE(pad.held().key, int(Qt::Key_Down));
        QVERIFY(pad.axis(true, 3000).isEmpty());       // let go
        QCOMPARE(pad.held().key, 0);
        QCOMPARE(pad.axis(false, -30000).value(0).key, int(Qt::Key_Left));
    }

    void aGameInFrontIsToldFromOtherWindows()
    {
        using GamepadService::gameHasFocus;
        QVERIFY(gameHasFocus({{"class", "steam_app_1245620"}}));
        QVERIFY(gameHasFocus({{"class", "gamescope"}}));
        QVERIFY(gameHasFocus({{"class", "wow.exe"}, {"fullscreen", 2}}));
        QVERIFY(gameHasFocus({{"class", "something"}, {"fullscreen", true}}));
        QVERIFY(!gameHasFocus({{"class", "kitty"}, {"fullscreen", 0}}));
        QVERIFY(!gameHasFocus({{"class", "omalaunch"}, {"fullscreen", 2}}));   // its own couch mode
        QVERIFY(!gameHasFocus({}));                                            // nothing has the focus
    }

    void controllerHotkeyAndCouchModeFollowTheSettings()
    {
        QVERIFY(parseGamesConfig("", "/h").gamepadHotkey);
        QVERIFY(!parseGamesConfig("", "/h").gamepadOverGames);
        QVERIFY(!parseGamesConfig("", "/h").gamepadGuide);   // Steam takes Guide, so Back held is the default
        QVERIFY(parseGamesConfig("[gamepad]\nuse_guide = true\n", "/h").gamepadGuide);
        const auto set = parseGamesConfig("[gamepad]\nhotkey = false\nover_games = true\n", "/h");
        QVERIFY(!set.gamepadHotkey);
        QVERIFY(set.gamepadOverGames);

        QTemporaryDir home;
        QVERIFY(home.isValid());
        Backend backend(home.path());
        QVERIFY(!backend.couchAtStart());
        backend.setOpenedFromController(true);          // `--controller`, and the setting is on by default
        QVERIFY(backend.couchAtStart());
        QVERIFY(backend.usingController());
        QVERIFY(backend.setSetting("couch.controller", false));
        QVERIFY(!backend.couchAtStart());
        QVERIFY(backend.setSetting("gamepad.hotkey", false));
        QVERIFY(!backend.settings().value("gamepadHotkey").toBool());

        // The hotkey only shows the window.
        QSignalSpy showing(&backend, &Backend::showRequested);
        backend.ShowFrom("controller");
        QCOMPARE(showing.count(), 1);
    }

    void configSaysWhenToOpenInCouchMode()
    {
        QVERIFY(!parseGamesConfig("", "/h").couchDefault);
        QVERIFY(parseGamesConfig("", "/h").couchController);
        const auto set = parseGamesConfig("[couch]\ndefault = true\ncontroller = false\n", "/h");
        QVERIFY(set.couchDefault);
        QVERIFY(!set.couchController);
    }

    void configRemembersThatTheShortcutWasOffered()
    {
        QVERIFY(!parseGamesConfig("", "/h").shortcutOffered);
        QVERIFY(parseGamesConfig("[shortcut]\noffered = true\n", "/h").shortcutOffered);
    }

    void shortcutIsAddedAsOneBlockAndTakenAwayExactly()
    {
        const QString mine = "o.bind(\"SUPER + B\", \"Browser\", { omarchy = \"browser\" })\n-- a comment\n";
        const auto combo = Shortcut::candidates().first();
        QCOMPARE(Shortcut::stateOf(mine), Shortcut::State::Absent);

        const QString added = Shortcut::withBlock(mine, combo);
        QVERIFY(added.startsWith(mine));
        QVERIFY(added.contains("o.bind(\"SUPER + ALT + P\", \"Games\", { launch = \"omalaunch\" })"));
        QCOMPARE(Shortcut::stateOf(added), Shortcut::State::Added);
        QCOMPARE(Shortcut::labelIn(added), QString("Super + Alt + P"));
        // Adding again does not pile up a second block.
        QCOMPARE(Shortcut::withBlock(added, combo), added);
        // Taking it away gives back the file as it was, even without a final newline.
        QCOMPARE(Shortcut::withoutBlock(added), mine);
        QCOMPARE(Shortcut::withoutBlock(Shortcut::withBlock("o.bind(1)", combo)), QString("o.bind(1)\n"));
        QCOMPARE(Shortcut::withoutBlock(mine), mine);
    }

    void shortcutKnowsABindingThePersonMadeThemselves()
    {
        QCOMPARE(Shortcut::stateOf("o.bind(\"SUPER + ALT + P\", \"Games\", { launch = \"omalaunch\" })\n"), Shortcut::State::Present);
        // A comment about it is not a binding.
        QCOMPARE(Shortcut::stateOf("-- bind omalaunch later\n"), Shortcut::State::Absent);
    }

    void shortcutTakesTheFirstKeyNothingUses()
    {
        Shortcut::Combo combo;
        QVERIFY(Shortcut::firstFree({}, &combo));
        QCOMPARE(combo.key, QString("P"));
        QVERIFY(Shortcut::firstFree({"72:P"}, &combo));
        QCOMPARE(combo.key, QString("G"));
        QCOMPARE(combo.mask, 72);
        QSet<QString> all;
        for (const auto &candidate : Shortcut::candidates())
            all.insert(QString::number(candidate.mask) + ":" + candidate.key);
        QVERIFY(!Shortcut::firstFree(all, &combo));
        QCOMPARE(Shortcut::readable("SUPER + CTRL + G"), QString("Super + Ctrl + G"));
    }

    void configCanKeepBattleNetRunningAfterAGame()
    {
        QCOMPARE(parseGamesConfig("", "/h").battlenet.keepMinutes, 0);
        QCOMPARE(parseGamesConfig("[battlenet]\nkeep_running = 10\n", "/h").battlenet.keepMinutes, 10);
        QCOMPARE(parseGamesConfig("[battlenet]\nkeep_running = \"15m\" # a quarter hour\n", "/h").battlenet.keepMinutes, 15);
        QCOMPARE(parseGamesConfig("[battlenet]\nkeep_running = true\n", "/h").battlenet.keepMinutes, 10);
        QCOMPARE(parseGamesConfig("[battlenet]\nkeep_running = false\n", "/h").battlenet.keepMinutes, 0);
        QCOMPARE(parseGamesConfig("[battlenet]\nkeep_running = 99999\n", "/h").battlenet.keepMinutes, 240);
        QCOMPARE(parseGamesConfig("[battlenet]\nkeep_running = -5\n", "/h").battlenet.keepMinutes, 0);
    }

    void configEditorChangesOneLineAndKeepsTheRest()
    {
        const QString file =
            "# my notes\n"
            "[battlenet]\n"
            "exe = \"/a/Battle.net.exe\" # the client\n"
            "# keep_running = 10\n"
            "prefix = \"/p\"\n"
            "\n"
            "# a comment before the game\n"
            "[[game]]\n"
            "name = \"WoW\"\n"
            "product = \"WoWF\"\n"
            "[covers]\n"
            "online = true\n";
        // An existing key is replaced in place.
        QString out = ConfigEditor::setValue(file, "battlenet", "prefix", ConfigEditor::quote("/new"));
        QVERIFY(out.contains("prefix = \"/new\"\n"));
        QVERIFY(!out.contains("prefix = \"/p\""));
        QVERIFY(out.contains("# my notes") && out.contains("# the client") && out.contains("# a comment before the game"));
        QCOMPARE(out.count('\n'), file.count('\n'));
        // A key that is only commented out is added after the section's last key, before the games.
        out = ConfigEditor::setValue(file, "battlenet", "keep_running", "15");
        QVERIFY(out.indexOf("prefix = \"/p\"") < out.indexOf("keep_running = 15"));
        QVERIFY(out.indexOf("keep_running = 15") < out.indexOf("[[game]]"));
        QVERIFY(out.contains("# keep_running = 10"));
        QCOMPARE(parseGamesConfig(out, "/h").battlenet.keepMinutes, 15);
        QCOMPARE(parseGamesConfig(out, "/h").games.size(), 1);
        // A section that is missing is added at the end.
        out = ConfigEditor::setValue("[battlenet]\nexe = \"/x\"\n", "covers", "online", "false");
        QVERIFY(out.endsWith("\n[covers]\nonline = false\n"));
        QVERIFY(!parseGamesConfig(out, "/h").onlineCovers);
        // An empty file gets the section; a file without a final newline keeps its last line.
        QCOMPARE(ConfigEditor::setValue("", "covers", "online", "true"), QString("[covers]\nonline = true\n"));
        QVERIFY(ConfigEditor::setValue("[covers]\nonline = true", "covers", "online", "false").contains("online = false"));
        // Changing a value twice gives the same file as changing it once.
        const QString once = ConfigEditor::setValue(file, "covers", "online", "false");
        QCOMPARE(ConfigEditor::setValue(once, "covers", "online", "false"), once);
        QVERIFY(ConfigEditor::quotable("/a b/c") && !ConfigEditor::quotable("a\"b") && !ConfigEditor::quotable("a\nb"));
    }

    void settingsAreWrittenToGamesTomlAndReadBack()
    {
        QTemporaryDir home;
        const QString config = home.path() + "/.config/omalaunch/games.toml";
        write(config, "# mine\n[battlenet]\nexe = \"/old.exe\"\n[[game]]\nname = \"WoW\"\nproduct = \"WoWF\"\nprocess = \"Wow.exe\"\n");
        Backend backend(home.path());
        QVERIFY(backend.settings().value("onlineCovers").toBool());

        QSignalSpy changed(&backend, &Backend::settingsChanged);
        QVERIFY(backend.setSetting("battlenet.keep_running", 30));
        QVERIFY(backend.setSetting("covers.online", false));
        QCOMPARE(changed.count(), 2);
        QCOMPARE(backend.settings().value("keepMinutes").toInt(), 30);
        QVERIFY(!backend.settings().value("onlineCovers").toBool());

        QFile file(config);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(file.readAll());
        QVERIFY(text.contains("# mine") && text.contains("name = \"WoW\""));
        // The first save leaves a copy of the file as it was.
        QFile backup(config + ".bak");
        QVERIFY(backup.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(backup.readAll()).contains("exe = \"/old.exe\""));

        // Values that cannot be written are refused and change nothing.
        // Where Battle.net is, is not a setting of the app.
        QVERIFY(!backend.setSetting("battlenet.exe", "/new/Battle.net.exe"));
        QVERIFY(!backend.setSetting("nope.key", 1));
        QVERIFY(backend.setSetting("battlenet.keep_running", 99999));
        QCOMPARE(backend.settings().value("keepMinutes").toInt(), 240);
    }

    void storesAreTheInstalledShops()
    {
        // A Battle.net running on this machine is found through the process
        // list, whatever home the test gives the backend.
        QProcess check;
        check.setStandardOutputFile(QProcess::nullDevice());
        check.start("pgrep", {"-f", "Battle\\.net\\.exe"});
        check.waitForFinished(2000);
        if (check.exitCode() == 0)
            QSKIP("Battle.net is running on this machine");

        QTemporaryDir home;
        const QString exe = home.path() + "/Battle.net.exe";
        write(exe, "x");
        Backend withoutBattleNet(home.path());
        for (const auto &store : withoutBattleNet.stores())
            QVERIFY(store.toMap().value("id").toString() != "battlenet");
        write(home.path() + "/.config/omalaunch/games.toml", ("[battlenet]\nexe = \"" + exe + "\"\n").toUtf8());
        Backend withBattleNet(home.path());
        QStringList ids;
        for (const auto &store : withBattleNet.stores())
            ids << store.toMap().value("id").toString();
        QVERIFY(ids.contains("battlenet"));
        // A glyph is only offered with a Nerd Font that has it; without one the
        // buttons use theme icons and letters, so no store ever has a blank button.
        for (const auto &store : withBattleNet.stores()) {
            const auto glyph = store.toMap().value("glyph").toString();
            QVERIFY(glyph.isEmpty() || !withBattleNet.glyphFont().isEmpty());
            QVERIFY(withBattleNet.glyphFont().isEmpty() || withBattleNet.glyphFont().contains("Nerd Font"));
        }
    }

    void modelChangesACoverInPlace()
    {
        GameModel model;
        Game a;
        a.id = "x:1"; a.name = "A"; a.store = "steam";
        model.setGames({a});
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
        model.setCover("x:1", "/tmp/c.jpg");
        QCOMPARE(changed.count(), 1);
        QCOMPARE(reset.count(), 0);
        QCOMPARE(model.at(0)->cover, QString("/tmp/c.jpg"));
    }

    void scannerReadsLastPlayedFromSteamsLocalConfig()
    {
        QTemporaryDir root;
        makeSteam(root.path());
        const auto games = SteamScanner::scan(root.path() + "/Steam");
        QHash<QString, qint64> played;
        for (const auto &game : games)
            played.insert(game.name, game.lastPlayed);
        // Zorro (app 3) and Valheim (app 1) come from localconfig.vdf; the
        // same id 1 under another section is ignored.
        QCOMPARE(played.value("Zorro"), qint64(900));
        QCOMPARE(played.value("Valheim"), qint64(500));
    }

    void modelOrdersByLastPlayedThenName()
    {
        GameModel model;
        Game never{"n", "Alpha", "steam", {}, {}, {}, {}, 0};
        Game old{"o", "Zeta", "steam", {}, {}, {}, {}, 100};
        Game recent{"r", "Mid", "steam", {}, {}, {}, {}, 200};
        Game never2{"m", "Beta", "steam", {}, {}, {}, {}, 0};
        model.setGames({never, old, never2, recent});
        QStringList names;
        for (int i = 0; i < model.rowCount(); ++i)
            names << model.at(i)->name;
        QCOMPARE(names, QStringList({"Mid", "Zeta", "Alpha", "Beta"}));
    }

    void historySurvivesARestartAndPutsALaunchedGameFirst()
    {
        QTemporaryDir dir;
        const QString path = dir.path() + "/state/last-played.json";
        {
            PlayHistory history(path);
            QCOMPARE(history.time("battlenet:wow"), qint64(0));
            history.record("battlenet:wow", 1234);
        }
        PlayHistory reloaded(path);
        QCOMPARE(reloaded.time("battlenet:wow"), qint64(1234));
        QVERIFY(QFileInfo::exists(path));
    }

    void backendRanksALaunchedGameFirst()
    {
        QTemporaryDir home;
        makeSteam(home.path());
        QDir().mkpath(home.path() + "/.local/share");
        QVERIFY(QFile::rename(home.path() + "/Steam", home.path() + "/.local/share/Steam"));
        // A history entry newer than anything in Steam puts Valheim on top.
        PlayHistory history(home.path() + "/.local/state/omalaunch/last-played.json");
        history.record("steam:1", 5000);

        Backend backend(home.path());
        QCOMPARE(backend.games()->index(0, 0).data(GameModel::NameRole).toString(), QString("Valheim"));
    }

    void staleSessionFileIsRemovedWhenBattleNetIsNotRunning()
    {
        // This reads the real process list, so it cannot run while Battle.net
        // is open on the machine, and must never touch a session in progress.
        QProcess check;
        check.setStandardOutputFile(QProcess::nullDevice());
        check.start("pgrep", {"-f", "Battle\\.net\\.exe"});
        check.waitForFinished(2000);
        if (check.exitCode() == 0)
            QSKIP("Battle.net is running on this machine");

        QTemporaryDir dir;
        BattleNetSession session;
        BattleNetSession::Settings settings;
        settings.stateDir = dir.path();
        session.configure(settings);
        write(dir.path() + "/session.json", "{\"name\":\"WoW\",\"process\":\"Wow.exe\"}");

        session.recover();
        // Nothing to clean up, so the leftover note goes and nothing starts.
        QVERIFY(!QFileInfo::exists(dir.path() + "/session.json"));
        QVERIFY(!session.busy());
    }

    void heroicListsInstalledEpicGamesWithSavedCovers()
    {
        QTemporaryDir dir;
        const QString config = dir.path() + "/heroic", folder = dir.path() + "/Game";
        QDir().mkpath(config + "/legendaryConfig/legendary");
        QDir().mkpath(config + "/store_cache");
        QDir().mkpath(config + "/images-cache");
        QDir().mkpath(folder);
        auto entry = [&](const QString &title, const QString &path, bool dlc) {
            return QJsonObject{{"title", title}, {"executable", "Bin\\Win64/Game.exe"},
                               {"install_path", path}, {"is_dlc", dlc}};
        };
        write(config + "/legendaryConfig/legendary/installed.json",
              QJsonDocument(QJsonObject{{"abc", entry("Space Game", folder, false)},
                                        {"dlc", entry("Extra", folder, true)},
                                        {"gone", entry("Moved", dir.path() + "/nowhere", false)},
                                        {"bad", QJsonObject{{"install_path", folder}}}})
                  .toJson());
        const QString address = "https://example.invalid/tall.jpg";
        write(config + "/store_cache/legendary_library.json",
              QJsonDocument(QJsonObject{{"library", QJsonArray{QJsonObject{{"app_name", "abc"}, {"art_square", address}}}}})
                  .toJson());
        const QString saved = config + "/images-cache/"
            + QCryptographicHash::hash((address + "?h=400&resize=1&w=300").toUtf8(), QCryptographicHash::Sha256).toHex();
        write(saved, "picture");

        const auto games = Heroic::scan(config);
        QCOMPARE(games.size(), 1);
        QCOMPARE(games.first().id, QString("heroic:abc"));
        QCOMPARE(games.first().name, QString("Space Game"));
        QCOMPARE(games.first().appName, QString("abc"));
        QCOMPARE(games.first().process, QString("Game.exe"));
        QCOMPARE(games.first().installDir, folder);
        QCOMPARE(games.first().cover, saved);

        // A damaged file lists nothing instead of failing.
        write(config + "/legendaryConfig/legendary/installed.json", "{oops");
        QVERIFY(Heroic::scan(config).isEmpty());
    }

    void heroicNeedsBothItsProgramAndItsSettings()
    {
        QTemporaryDir home;
        const QString bin = home.path() + "/bin";
        QDir().mkpath(bin);
        QVERIFY(!Heroic::locate(home.path(), {bin}).found());
        QDir().mkpath(home.path() + "/.var/app/com.heroicgameslauncher.hgl/config/heroic");
        write(bin + "/flatpak", "");
        QFile::setPermissions(bin + "/flatpak", QFile::ReadOwner | QFile::ExeOwner);
        QCOMPARE(Heroic::locate(home.path(), {bin}).arguments, QStringList({"run", "com.heroicgameslauncher.hgl"}));
        // The packaged Heroic wins when it is there too.
        QDir().mkpath(home.path() + "/.config/heroic");
        write(bin + "/heroic", "");
        QFile::setPermissions(bin + "/heroic", QFile::ReadOwner | QFile::ExeOwner);
        QCOMPARE(Heroic::locate(home.path(), {bin}).program, bin + "/heroic");
        QVERIFY(Heroic::locate(home.path(), {bin}).arguments.isEmpty());
    }

    void heroicIsAskedToLaunchWithoutItsWindow()
    {
        QCOMPARE(Heroic::launchArguments("a b&c", "legendary"),
                 QStringList({"--no-gui", "heroic://launch?appName=a%20b%26c&runner=legendary&gui=false"}));
        QVERIFY(!parseGamesConfig("[heroic]\nenabled = false\n", "/home/me").heroic);
        QVERIFY(parseGamesConfig("", "/home/me").heroic);
    }

    void launchWatchTellsAStartFromATimeout()
    {
        const QString name = "Omalaunch-" + QUuid::createUuid().toString(QUuid::Id128) + ".exe";
        LaunchWatch watch;
        QSignalSpy started(&watch, &LaunchWatch::started), timedOut(&watch, &LaunchWatch::timedOut);

        // A launcher that only mentions the game's path is not the game.
        QProcess launcher;
        launcher.start("sh", {"-c", "sleep 5; true", "C:\\Games\\" + name});
        QVERIFY(launcher.waitForStarted());
        watch.start("Game", name, "/games/folder", 600);
        QTRY_COMPARE(timedOut.count(), 1);
        QCOMPARE(started.count(), 0);

        // A Windows game under Proton shows its Windows path as the program.
        QProcess game;
        game.start("bash", {"-c", "exec -a \"$0\" sleep 5", "Z:\\games\\" + name.toUpper()});
        QVERIFY(game.waitForStarted());
        watch.start("Game", name, "/games/folder", 5000);
        QTRY_COMPARE(started.count(), 1);
        QVERIFY(!watch.busy());
        game.kill();
        game.waitForFinished();

        // So does a differently named program from the game's own folder.
        const QString folder = "/games/" + QUuid::createUuid().toString(QUuid::Id128);
        QProcess other;
        other.start("bash", {"-c", "exec -a \"$0\" sleep 5", "Z:" + QString(folder).replace('/', '\\') + "\\Bin\\Other.exe"});
        QVERIFY(other.waitForStarted());
        watch.start("Game", name, folder, 5000);
        QTRY_COMPARE(started.count(), 2);
        other.kill();
        other.waitForFinished();
        launcher.kill();
        game.kill();
        launcher.waitForFinished();
        game.waitForFinished();
    }

    void battleNetIsFoundWhereverItWasPut()
    {
        auto bytes = [](int number, const QByteArray &value) {
            QByteArray out;
            out.append(char(number << 3 | 2));
            qsizetype size = value.size();
            do { out.append(char((size & 0x7f) | (size > 0x7f ? 0x80 : 0))); size >>= 7; } while (size);
            return out + value;
        };
        auto record = [&](const QByteArray &uid, const QByteArray &folder) {
            return bytes(1, bytes(1, uid) + bytes(3, bytes(1, folder)));
        };
        QTemporaryDir home;
        // A umu prefix in an unusual folder, with the client and a game moved to another drive.
        const QString drive = home.path() + "/disk";
        const QString prefix = home.path() + "/Games/My Blizzard";
        write(drive + "/Apps/Battle.net/Battle.net.exe", "x");
        write(drive + "/Warcraft/_retail_/Wow.exe", "x");
        write(prefix + "/drive_c/ProgramData/Battle.net/Agent/product.db",
              record("battle.net", "W:/Apps/Battle.net") + record("wow", "W:/Warcraft")
              + record("s2", "W:/Gone") + record("mystery", "W:/Warcraft"));
        write(prefix + "/config_info", "11\n/nowhere/GE-Proton/files/share/fonts/\n");
        QVERIFY(QDir().mkpath(prefix + "/dosdevices"));
        QVERIFY(QFile::link(".", prefix + "/pfx"));
        QVERIFY(QFile::link(drive, prefix + "/dosdevices/w:"));

        const auto install = BattleNet::locate(home.path(), {}, home.path() + "/state", {});
        QVERIFY(install.found());
        QCOMPARE(install.prefix, prefix);
        QVERIFY(install.umu);
        QVERIFY(install.exe.endsWith("/disk/Apps/Battle.net/Battle.net.exe"));
        // Only known games whose folder is there.
        const auto games = BattleNet::games(prefix);
        QCOMPARE(games.size(), 1);
        QCOMPARE(games.first().product, QString("WoW"));
        QCOMPARE(games.first().installDir, QString("W:/Warcraft"));
        QCOMPARE(BattleNet::prefixOf(prefix + "/drive_c/ProgramData"), prefix);

        // Outside the usual places it is found while running, and remembered.
        const QString elsewhere = home.path() + "/elsewhere";
        QVERIFY(QDir().rename(prefix, elsewhere));
        QVERIFY(!BattleNet::locate(home.path(), {}, home.path() + "/state2", {}).found());
        QVERIFY(BattleNet::locate(home.path(), {}, home.path() + "/state2", {elsewhere}).found());
        QVERIFY(BattleNet::locate(home.path(), {}, home.path() + "/state2", {}).found());
        QVERIFY(BattleNet::parseProducts("\x0a\xff\xff garbage").isEmpty());
    }

    void steamAndHeroicAreFoundWhereverTheyAre()
    {
        QTemporaryDir home;
        const QString bin = home.path() + "/bin";
        auto program = [](const QString &path) {
            write(path, "#!/bin/sh\n");
            QVERIFY(QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        };
        program(bin + "/steam");
        // Steam's data moved to another folder, which ~/.steam/root points at.
        const QString moved = home.path() + "/disk/Steam";
        const QString second = home.path() + "/disk2/Library";
        write(moved + "/steamapps/libraryfolders.vdf", ("\"libraryfolders\"\n{\n\t\"1\"\n\t{\n\t\t\"path\"\t\t\"" + second + "\"\n\t}\n}\n").toUtf8());
        write(second + "/steamapps/common/Proton - Experimental/proton", "x");
        QVERIFY(QDir().mkpath(home.path() + "/.steam"));
        QVERIFY(QFile::link(moved, home.path() + "/.steam/root"));
        const auto steam = SteamScanner::locate(home.path(), {bin});
        QVERIFY(steam.found());
        QCOMPARE(steam.root, QFileInfo(moved).canonicalFilePath());
        QVERIFY(SteamScanner::findInLibraries(steam.root, "common/Proton - Experimental/proton").contains("disk2"));
        QVERIFY(!SteamScanner::locate(home.path(), {home.path() + "/nothing"}).found());

        // Heroic as an AppImage that only an app menu entry knows about.
        QVERIFY(Heroic::findProgram(home.path(), {bin}).isEmpty());
        const QString appImage = home.path() + "/My Apps/Heroic-2.0.AppImage";
        program(appImage);
        write(home.path() + "/.local/share/applications/heroic.desktop",
              ("[Desktop Entry]\nExec=env A=1 \"" + appImage + "\" %U\n").toUtf8());
        QCOMPARE(Heroic::findProgram(home.path(), {bin}), appImage);
    }

    void omarchyBattleNetComesBeforeASteamOne()
    {
        auto bytes = [](int number, const QByteArray &value) {
            QByteArray out;
            out.append(char(number << 3 | 2));
            out.append(char(value.size()));
            return out + value;
        };
        QTemporaryDir home;
        auto make = [&](const QString &prefix) {
            write(prefix + "/pfx/drive_c/BN/Battle.net.exe", "x");
            write(prefix + "/pfx/drive_c/ProgramData/Battle.net/Agent/product.db",
                  bytes(1, bytes(1, "battle.net") + bytes(3, bytes(1, "C:/BN"))));
            write(prefix + "/config_info", "11\n");
        };
        const QString inSteam = home.path() + "/.local/share/Steam/steamapps/compatdata/7";
        const QString omarchy = home.path() + "/Games/battlenet";
        make(inSteam);
        write(home.path() + "/.config/omalaunch/games.toml", ("[battlenet]\nprefix = \"" + inSteam + "\"\n").toUtf8());
        const QString umu = home.path() + "/bin/umu-run";
        write(umu, "#!/bin/sh\n");
        QVERIFY(QFile::setPermissions(umu, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        const QByteArray path = qgetenv("PATH");
        qputenv("PATH", (home.path() + "/bin:").toUtf8() + path);
        const auto restore = qScopeGuard([path] { qputenv("PATH", path); });

        Backend only(home.path());
        QCOMPARE(only.settings().value("battlenetPrefix").toString(), inSteam);
        make(omarchy);
        Backend both(home.path());
        QCOMPARE(both.settings().value("battlenetPrefix").toString(), omarchy);
        // A path in games.toml that no longer exists does not get in the way.
        write(home.path() + "/.config/omalaunch/games.toml", "[battlenet]\nexe = \"/gone/Battle.net.exe\"\n");
        Backend stale(home.path());
        QCOMPARE(stale.settings().value("battlenetPrefix").toString(), omarchy);
        // And without anything in games.toml.
        QCOMPARE(BattleNet::locate(home.path(), {home.path() + "/.local/share/Steam/steamapps"}, {}, {}).prefix, omarchy);
    }

    void heroicGogGamesAreListed()
    {
        QTemporaryDir home;
        const QString config = home.path() + "/heroic";
        const QString folder = home.path() + "/Games/A Demo";
        write(folder + "/goggame-42.info",
              "{\"playTasks\":[{\"isPrimary\":false,\"path\":\"setup.exe\"},{\"isPrimary\":true,\"path\":\"bin\\\\Demo.exe\"}]}");
        write(config + "/gog_store/installed.json",
              ("{\"installed\":[{\"appName\":\"42\",\"install_path\":\"" + folder + "\"},"
               "{\"appName\":\"43\",\"install_path\":\"" + folder + "\",\"is_dlc\":true},"
               "{\"appName\":\"44\",\"install_path\":\"/not/there\"}]}").toUtf8());
        write(config + "/store_cache/gog_library.json",
              "{\"games\":[{\"app_name\":\"42\",\"title\":\"A Demo: Deluxe\",\"art_square\":\"https://images.example/a.jpg?namespace=x\"}]}");
        const auto games = Heroic::scan(config);
        QCOMPARE(games.size(), 1);
        QCOMPARE(games.first().name, QString("A Demo: Deluxe"));
        QCOMPARE(games.first().process, QString("Demo.exe"));
        QCOMPARE(games.first().coverUrl, QString("https://images.example/a.jpg?namespace=x"));
        QVERIFY(Heroic::launchArguments("42", games.first().runner).last().contains("appName=42&runner=gog"));
        // A game without a program name is only seen by its folder.
        QVERIFY(!Processes::programRunning({}, folder));
    }

    void aGameIsSeenByItsWindowsFolder()
    {
        const QString folder = "Q:/omalaunch-test/Some Game";
        QVERIFY(!Processes::windowsGameRunning(folder));
        QProcess helper, game;
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert("WINEPREFIX", "/tmp/omalaunch-test/pfx/");
        game.setProcessEnvironment(environment);
        helper.start("bash", {"-c", "exec -a 'Q:\\omalaunch-test\\Some Game\\Some Game Launcher.exe' sleep 20"});
        QVERIFY(helper.waitForStarted());
        QTest::qWait(200);
        QVERIFY(!Processes::windowsGameRunning(folder));
        game.start("bash", {"-c", "exec -a 'Q:\\omalaunch-test\\Some Game\\bin\\OmaTest.exe' sleep 20"});
        QVERIFY(game.waitForStarted());
        QTRY_VERIFY(Processes::windowsGameRunning(folder));
        QCOMPARE(Processes::winePrefixes("OmaTest.exe"), QStringList{"/tmp/omalaunch-test/pfx/"});
        helper.kill(); game.kill();
        helper.waitForFinished(); game.waitForFinished();
    }

    void setupOffersOnlyWhatCanBeDone()
    {
        auto find = [](const QVariantList &shops, const QString &id) {
            for (const auto &shop : shops)
                if (shop.toMap().value("id") == id)
                    return shop.toMap();
            return QVariantMap();
        };
        Shops::State nothing;
        nothing.installer = true;
        auto shops = Shops::describe(nothing);
        QCOMPARE(shops.size(), 3);
        QCOMPARE(find(shops, "steam").value("action").toString(), QString("install"));
        QCOMPARE(find(shops, "heroic").value("action").toString(), QString("install"));
        // Omalaunch cannot install Battle.net yet, only point at its settings.
        QCOMPARE(find(shops, "battlenet").value("action").toString(), QString("install"));
        nothing.installer = false;
        QVERIFY(find(Shops::describe(nothing), "steam").value("action").toString().isEmpty());
        QVERIFY(find(Shops::describe(nothing), "battlenet").value("action").toString().isEmpty());

        Shops::State some;
        some.steamInstalled = some.heroicInstalled = true;
        some.steamGames = 3;
        some.battlenetNamed = some.battlenetClient = true;
        shops = Shops::describe(some);
        QVERIFY(find(shops, "steam").value("ready").toBool());
        QCOMPARE(find(shops, "heroic").value("action").toString(), QString("open"));
        QVERIFY(find(shops, "battlenet").value("status").toString().contains("Proton"));
        some.heroicEnabled = false;
        QCOMPARE(find(Shops::describe(some), "heroic").value("action").toString(), QString("settings"));
        QVERIFY(!Shops::installerAvailable("gog"));
    }

    void configReadsBattleNetAndGames()
    {
        const auto config = parseGamesConfig(
            "# my games\n"
            "[battlenet]\n"
            "exe = \"~/Games/Battle.net.exe\"\n"
            "prefix = \"/p\"\n"
            "[[game]]\n"
            "name = \"World of Warcraft\"\n"
            "product = \"WoWF\"\n"
            "process = \"Wow.exe\"\n"
            "[[game]]\n"
            "product = \"orphan\"\n",
            "/home/me");
        QCOMPARE(config.battlenet.exe, QString("/home/me/Games/Battle.net.exe"));
        QCOMPARE(config.battlenet.prefix, QString("/p"));
        // The second table has no name, so it is dropped.
        QCOMPARE(config.games.size(), 1);
        QCOMPARE(config.games.first().store, QString("battlenet"));
        QCOMPARE(config.games.first().product, QString("WoWF"));
        QCOMPARE(config.games.first().id, QString("battlenet:World of Warcraft"));
    }

    void configIgnoresTrailingComments()
    {
        const auto config = parseGamesConfig(
            "[[game]]\n"
            "name = \"World of Warcraft\"   # shown in the grid\n"
            "product = \"WoWF\"      # what Battle.net is asked to launch\n"
            "process = Wow.exe  # unquoted\n",
            "/home/me");
        QCOMPARE(config.games.first().name, QString("World of Warcraft"));
        QCOMPARE(config.games.first().product, QString("WoWF"));
        QCOMPARE(config.games.first().process, QString("Wow.exe"));
    }

    void modelSortsAndFilters()
    {
        GameModel model;
        model.setGames({{"b", "beta", "steam", {}, {}, {}, {}}, {"a", "Alpha", "steam", {}, {}, {}, {}}});
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.at(0)->name, QString("Alpha"));
        model.setFilter("BET");
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.at(0)->name, QString("beta"));
        QVERIFY(model.at(5) == nullptr);
    }

    void backendShowsSteamAndConfiguredGames()
    {
        QTemporaryDir home;
        makeSteam(home.path());
        QDir().mkpath(home.path() + "/.config/omalaunch");
        write(home.path() + "/.config/omalaunch/games.toml",
              "[[game]]\nname = \"World of Warcraft\"\nproduct = \"WoWF\"\nprocess = \"Wow.exe\"\n");
        // makeSteam puts Steam under <root>/Steam; Backend expects it under the home's .local/share.
        QDir().mkpath(home.path() + "/.local/share");
        QVERIFY(QFile::rename(home.path() + "/Steam", home.path() + "/.local/share/Steam"));

        Backend backend(home.path());
        QCOMPARE(backend.count(), 3);
        backend.setFilter("warcraft");
        QCOMPARE(backend.count(), 1);
    }

    void battleNetSaysWhatIsMissing()
    {
        BattleNetSession session;
        session.configure({});
        QString message;
        connect(&session, &BattleNetSession::status, this, [&](const QString &text) { message = text; });
        QVERIFY(!session.launch("WoW", "WoWF", "Wow.exe"));
        QVERIFY(!message.isEmpty());
        QVERIFY(!session.busy());
    }

    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
    }

    void themeReadsThePalette()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("theme");
        write(dir.path() + "/theme/colors.toml",
              "mode = \"light\"\naccent = \"#112233\"\nbackground = \"#ffffff\"\n"
              "lighter_background = \"#eeeeee\"\nforeground = \"not-a-color\"\n");

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.background(), QString("#ffffff"));
        QCOMPARE(theme.surface(), QString("#eeeeee"));
        QVERIFY(!theme.dark());
        // A value that is not #RRGGBB falls back to the default.
        QCOMPARE(theme.foreground(), QString("#e4e4e7"));
    }

    void iconTakesTheMenuTextColor()
    {
        QTemporaryDir dir;
        write(dir.path() + "/colors.toml", "accent = \"#7aa2f7\"\nbackground = \"#1a1b26\"\nforeground = \"#a9b1d6\"\n");
        const QString svg = "fill=@COLOR@";
        // The theme's foreground, like the menu's own glyph icons.
        QCOMPARE(ThemedIcon::render(svg, dir.path() + "/colors.toml"), QString("fill=#a9b1d6"));

        // No theme file, or a color that is not #RRGGBB, gives the default.
        QCOMPARE(ThemedIcon::render(svg, dir.path() + "/missing.toml"), QString("fill=#d4d4d8"));
        write(dir.path() + "/bad.toml", "foreground = \"blue\"\n");
        QCOMPARE(ThemedIcon::render(svg, dir.path() + "/bad.toml"), QString("fill=#d4d4d8"));
    }

    void iconIsWrittenOnlyWhenItChanges()
    {
        QTemporaryDir home;
        write(home.path() + "/colors.toml", "foreground = \"#a9b1d6\"\n");
        const QString colors = home.path() + "/colors.toml";
        const QString icon = home.path() + "/.local/share/icons/hicolor/scalable/apps/omalaunch.svg";

        QVERIFY(ThemedIcon::installIcon("<svg fill=\"@COLOR@\"/>", home.path(), colors));
        QVERIFY(QFileInfo::exists(icon));
        QVERIFY(!ThemedIcon::installIcon("<svg fill=\"@COLOR@\"/>", home.path(), colors));

        // A theme switch changes the colors, so the icon is rewritten.
        write(colors, "foreground = \"#ff0000\"\n");
        QVERIFY(ThemedIcon::installIcon("<svg fill=\"@COLOR@\"/>", home.path(), colors));
        QFile file(icon);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(file.readAll().contains("#ff0000"));
    }

    void hookRunsTheRefreshCommand()
    {
        QVERIFY(ThemedIcon::hookScript().startsWith("#!/bin/bash"));
        QVERIFY(ThemedIcon::hookScript().contains("omalaunch --refresh-icon"));
    }

    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

private:
    static void write(const QString &path, const QByteArray &contents)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }

    static QByteArray manifest(const QString &id, const QString &name, int flags)
    {
        return QString("\"AppState\"\n{\n\t\"appid\"\t\t\"%1\"\n\t\"name\"\t\t\"%2\"\n\t\"StateFlags\"\t\t\"%3\"\n}\n")
            .arg(id, name).arg(flags).toUtf8();
    }

    // A fake Steam: a default library, one extra library, and a library that does not exist.
    static void makeSteam(const QString &root)
    {
        const QString steam = root + "/Steam", extra = root + "/Extra";
        write(steam + "/steamapps/libraryfolders.vdf",
              QString("\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"%1\"\n\t}\n"
                      "\t\"1\"\n\t{\n\t\t\"path\"\t\t\"/nonexistent\"\n\t}\n}\n").arg(extra).toUtf8());
        write(steam + "/steamapps/appmanifest_1.acf", manifest("1", "Valheim", 4));
        write(steam + "/steamapps/appmanifest_2.acf", manifest("2", "Proton Experimental", 4));
        write(extra + "/steamapps/appmanifest_3.acf", manifest("3", "Zorro", 6));
        write(extra + "/steamapps/appmanifest_4.acf", manifest("4", "Unfinished", 2));
        write(steam + "/userdata/42/config/localconfig.vdf",
              "\"UserLocalConfigStore\"\n{\n\t\"Software\"\n\t{\n\t\t\"Valve\"\n\t\t{\n\t\t\t\"Steam\"\n\t\t\t{\n"
              "\t\t\t\t\"apps\"\n\t\t\t\t{\n"
              "\t\t\t\t\t\"1\"\n\t\t\t\t\t{\n\t\t\t\t\t\t\"LastPlayed\"\t\t\"500\"\n\t\t\t\t\t}\n"
              "\t\t\t\t\t\"3\"\n\t\t\t\t\t{\n\t\t\t\t\t\t\"LastPlayed\"\t\t\"900\"\n\t\t\t\t\t}\n"
              "\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n"
              "\t\"Other\"\n\t{\n\t\t\"1\"\n\t\t{\n\t\t\t\"LastPlayed\"\t\t\"9999\"\n\t\t}\n\t}\n}\n");
        write(steam + "/appcache/librarycache/1/abc/library_600x900.jpg", "x");
        write(steam + "/appcache/librarycache/1/header.jpg", "x");
    }
};

QTEST_MAIN(OmalaunchTests)
#include "omalaunch_tests.moc"
