#include "heroic.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>

#include "logging.h"

namespace Heroic {
namespace {

// The size Heroic itself asks Epic's image server for in its library, so the
// pictures it has already saved can be used.
const char *CoverSize = "?h=400&resize=1&w=300";

QJsonObject readObject(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        qCWarning(lcScan).noquote() << "heroic: cannot read" << path << "|" << error.errorString();
    return document.object();
}

// Heroic keeps downloaded pictures under the SHA-256 of their address.
QString savedImage(const QString &configDir, const QString &url) {
    const QString name = QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha256).toHex();
    const QString path = configDir + "/images-cache/" + name;
    return QFileInfo(path).size() > 0 ? path : QString();
}

// The tall cover of each game, by app name, from Heroic's saved library.
QHash<QString, QString> coverAddresses(const QString &configDir) {
    QHash<QString, QString> addresses;
    const auto library = readObject(configDir + "/store_cache/legendary_library.json").value("library").toArray();
    for (const auto &value : library) {
        const QJsonObject game = value.toObject();
        const QString address = game.value("art_square").toString();
        if (address.startsWith("https://"))
            addresses.insert(game.value("app_name").toString(), address);
    }
    return addresses;
}

}

QString findProgram(const QString &home, const QStringList &searchPaths) {
    const QString onPath = QStandardPaths::findExecutable("heroic", searchPaths);
    if (!onPath.isEmpty())
        return onPath;
    QStringList folders{home + "/.local/share/applications"};
    if (searchPaths.isEmpty())
        folders << "/usr/local/share/applications" << "/usr/share/applications";
    for (const QString &folder : std::as_const(folders)) {
        const QDir entries(folder);
        for (const QString &name : entries.entryList({"*.desktop"}, QDir::Files)) {
            QFile file(entries.filePath(name));
            if (!file.open(QIODevice::ReadOnly))
                continue;
            for (const QByteArray &line : file.read(64 * 1024).split('\n')) {
                if (!line.startsWith("Exec="))
                    continue;
                for (const QString &part : QProcess::splitCommand(QString::fromUtf8(line.mid(5)))) {
                    const QFileInfo program(part);
                    if (program.isAbsolute() && program.isFile() && program.isExecutable()
                        && program.fileName().startsWith("heroic", Qt::CaseInsensitive))
                        return program.filePath();
                }
            }
        }
    }
    return {};
}

Install locate(const QString &home, const QStringList &searchPaths) {
    QString native = home + "/.config/heroic";
    const QString config = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (home == QDir::homePath() && config.startsWith('/'))
        native = config + "/heroic";
    if (QFileInfo(native).isDir()) {
        const QString program = findProgram(home, searchPaths);
        if (!program.isEmpty())
            return {native, program, {}};
    }
    const QString flatpak = home + "/.var/app/com.heroicgameslauncher.hgl/config/heroic";
    if (QFileInfo(flatpak).isDir()) {
        const QString program = QStandardPaths::findExecutable("flatpak", searchPaths);
        if (!program.isEmpty())
            return {flatpak, program, {"run", "com.heroicgameslauncher.hgl"}};
    }
    return {};
}

namespace {

// The program GOG's own file in the game's folder says to start.
QString gogProgram(const QString &folder, const QString &appName) {
    const auto tasks = readObject(folder + "/goggame-" + appName + ".info").value("playTasks").toArray();
    for (const auto &value : tasks) {
        const QJsonObject task = value.toObject();
        if (!task.value("isPrimary").toBool())
            continue;
        QString path = task.value("path").toString();
        path.replace('\\', '/');
        return path.section('/', -1);
    }
    return {};
}

// GOG games installed through Heroic. Their titles and covers are in Heroic's
// saved library; what is installed, and where, in its own list.
QList<Game> scanGog(const QString &configDir) {
    const QString list = configDir + "/gog_store/installed.json";
    if (!QFileInfo::exists(list))
        return {};
    QHash<QString, QJsonObject> library;
    for (const auto &value : readObject(configDir + "/store_cache/gog_library.json").value("games").toArray())
        library.insert(value.toObject().value("app_name").toString(), value.toObject());

    QList<Game> games;
    for (const auto &value : readObject(list).value("installed").toArray()) {
        const QJsonObject data = value.toObject();
        if (data.value("is_dlc").toBool())
            continue;
        Game game;
        game.appName = data.value("appName").toString();
        game.id = "heroic:" + game.appName;
        game.store = "heroic";
        game.runner = "gog";
        game.installDir = data.value("install_path").toString();
        if (game.appName.isEmpty() || !QFileInfo(game.installDir).isDir()) {
            qCInfo(lcScan).noquote() << "heroic: skipped GOG game" << game.appName << "| its folder is not there";
            continue;
        }
        const QJsonObject saved = library.value(game.appName);
        game.name = saved.value("title").toString();
        if (game.name.isEmpty())
            game.name = QFileInfo(game.installDir).fileName();
        // Without one (a Linux version) any program from the folder counts.
        game.process = gogProgram(game.installDir, game.appName);
        if (const QString address = saved.value("art_square").toString(); address.startsWith("https://")) {
            game.coverUrl = address;
            game.cover = savedImage(configDir, address);
        }
        games.append(game);
    }
    return games;
}

}

QList<Game> scan(const QString &configDir) {
    const QJsonObject installed = readObject(configDir + "/legendaryConfig/legendary/installed.json");
    const auto addresses = coverAddresses(configDir);
    QList<Game> games;
    for (auto entry = installed.begin(); entry != installed.end(); ++entry) {
        const QJsonObject data = entry.value().toObject();
        if (data.value("is_dlc").toBool())
            continue;
        QString executable = data.value("executable").toString();
        executable.replace('\\', '/');
        Game game;
        game.id = "heroic:" + entry.key();
        game.store = "heroic";
        game.name = data.value("title").toString();
        game.appName = entry.key();
        game.runner = "legendary";
        game.process = executable.section('/', -1);
        if (game.name.isEmpty() || game.process.isEmpty()) {
            qCWarning(lcScan).noquote() << "heroic: skipped" << entry.key() << "| no title or program name";
            continue;
        }
        game.installDir = data.value("install_path").toString();
        if (!QFileInfo(game.installDir).isDir()) {
            qCInfo(lcScan).noquote() << "heroic: skipped" << game.name << "| its folder is not there";
            continue;
        }
        if (const QString address = addresses.value(entry.key()); !address.isEmpty()) {
            game.coverUrl = address + CoverSize;
            game.cover = savedImage(configDir, game.coverUrl);
            if (game.cover.isEmpty())
                game.cover = savedImage(configDir, address);
        }
        games.append(game);
    }
    return games + scanGog(configDir);
}

QStringList launchArguments(const QString &appName, const QString &runner) {
    return {"--no-gui", "heroic://launch?appName=" + QString::fromLatin1(QUrl::toPercentEncoding(appName))
                            + "&runner=" + runner + "&gui=false"};
}

}
