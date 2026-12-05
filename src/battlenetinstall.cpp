#include "battlenetinstall.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>

#include <algorithm>

#include "logging.h"
#include "processes.h"

namespace BattleNet {
namespace {

// A minimal protobuf reader: the length-delimited fields of one message.
bool readVarint(const QByteArray &data, qsizetype &at, quint64 &value) {
    value = 0;
    for (int shift = 0; shift < 64 && at < data.size(); shift += 7) {
        const quint8 byte = quint8(data.at(at++));
        value |= quint64(byte & 0x7f) << shift;
        if (byte < 0x80)
            return true;
    }
    return false;
}

QList<std::pair<int, QByteArray>> messages(const QByteArray &data) {
    QList<std::pair<int, QByteArray>> found;
    qsizetype at = 0;
    quint64 key = 0, value = 0;
    while (at < data.size() && readVarint(data, at, key)) {
        const int type = int(key & 7);
        if (type == 0) {
            if (!readVarint(data, at, value))
                break;
        } else if (type == 2) {
            if (!readVarint(data, at, value) || value > quint64(data.size() - at))
                break;
            found.append({int(key >> 3), data.mid(at, qsizetype(value))});
            at += qsizetype(value);
        } else if (type == 1 || type == 5) {
            at += type == 1 ? 8 : 4;
        } else {
            break;
        }
    }
    return found;
}

QByteArray field(const QByteArray &message, int number) {
    for (const auto &[n, value] : messages(message))
        if (n == number)
            return value;
    return {};
}

struct Title { const char *uid, *code, *name; };

// The client's own id of a game, the code "--exec=launch" takes, and the name
// shown. The ids and codes appear in the client's own log; only WoWF has been
// launched and tested here.
constexpr Title Titles[] = {
    {"wow", "WoW", "World of Warcraft"},
    {"wow_classic", "WoWC", "World of Warcraft Classic"},
    {"wowf", "WoWF", "World of Warcraft"},
    {"hs_beta", "WTCG", "Hearthstone"},
    {"prometheus", "Pro", "Overwatch"},
    {"diablo3", "D3", "Diablo III"},
    {"fenris", "Fen", "Diablo IV"},
    {"osi", "OSI", "Diablo II: Resurrected"},
    {"anbs", "ANBS", "Diablo Immortal"},
    {"s1", "S1", "StarCraft"},
    {"s2", "S2", "StarCraft II"},
    {"heroes", "Hero", "Heroes of the Storm"},
    {"w3", "W3", "Warcraft III"},
    {"rtro", "RTRO", "Blizzard Arcade Collection"},
};

}

QList<Product> parseProducts(const QByteArray &database) {
    QList<Product> found;
    for (const auto &[number, record] : messages(database)) {
        if (number != 1)
            continue;
        Product product{QString::fromUtf8(field(record, 1)), QString::fromUtf8(field(field(record, 3), 1))};
        product.folder.replace('\\', '/');
        if (!product.uid.isEmpty() && !product.folder.isEmpty())
            found.append(product);
    }
    return found;
}

QList<Product> products(const QString &prefix) {
    QFile file(prefix + "/pfx/drive_c/ProgramData/Battle.net/Agent/product.db");
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return parseProducts(file.read(4 * 1024 * 1024));
}

QString linuxPath(const QString &prefix, const QString &windowsPath) {
    QString path = windowsPath;
    path.replace('\\', '/');
    if (path.size() < 2 || path.at(1) != ':')
        return {};
    const QString letter = path.left(1).toLower();
    QString root = QFileInfo(prefix + "/pfx/dosdevices/" + letter + ":").canonicalFilePath();
    if (root.isEmpty() && letter == "c")
        root = prefix + "/pfx/drive_c";
    if (root.isEmpty())
        return {};
    return QDir::cleanPath(root + "/" + path.mid(2));
}

bool inSteam(const QString &prefix) {
    return prefix.contains("/steamapps/compatdata/");
}

// Proton notes in config_info which of its folders set the prefix up.
QString protonOf(const QString &prefix) {
    QFile file(prefix + "/config_info");
    if (!file.open(QIODevice::ReadOnly))
        return {};
    for (const QByteArray &line : file.read(16 * 1024).split('\n')) {
        const qsizetype at = line.indexOf("/files/");
        if (at <= 0 || !line.startsWith('/'))
            continue;
        const QString proton = QString::fromUtf8(line.left(at));
        return QFileInfo::exists(proton + "/proton") ? proton : QString();
    }
    return {};
}

Install inspect(const QString &prefix) {
    if (prefix.isEmpty() || !QFileInfo::exists(prefix + "/pfx") || !QFileInfo::exists(prefix + "/config_info"))
        return {};
    for (const Product &product : products(prefix)) {
        if (product.uid != "battle.net")
            continue;
        const QString exe = linuxPath(prefix, product.folder + "/Battle.net.exe");
        if (!exe.isEmpty() && QFileInfo::exists(exe))
            return {QDir::cleanPath(prefix), exe, protonOf(prefix), !inSteam(prefix)};
    }
    return {};
}

QString prefixOf(const QString &path) {
    if (path.isEmpty())
        return {};
    QDir folder(QFileInfo(path).isDir() ? path : QFileInfo(path).absolutePath());
    do {
        // drive_c sits in pfx/ (Steam) or in the prefix itself, which pfx links to (umu).
        if (folder.exists("pfx/drive_c"))
            return folder.absolutePath();
    } while (folder.cdUp() && !folder.isRoot());
    return {};
}

Install locate(const QString &home, const QStringList &steamLibraries, const QString &stateFile,
               const QStringList &running) {
    QStringList candidates{home + "/Games/battlenet"};
    QFile state(stateFile);
    if (state.open(QIODevice::ReadOnly))
        candidates << QString::fromUtf8(state.readAll()).trimmed();
    state.close();
    const QDir games(home + "/Games");
    for (const QString &name : games.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        candidates << games.filePath(name);
    candidates << running;
    for (const QString &library : steamLibraries) {
        const QDir compat(library + "/compatdata");
        for (const QString &id : compat.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
            candidates << compat.filePath(id);
    }
    std::stable_partition(candidates.begin(), candidates.end(), [](const QString &prefix) { return !inSteam(prefix); });
    for (const QString &prefix : std::as_const(candidates)) {
        const Install install = inspect(prefix);
        if (!install.found())
            continue;
        if (!stateFile.isEmpty()) {
            QDir().mkpath(QFileInfo(stateFile).absolutePath());
            if (state.open(QIODevice::WriteOnly | QIODevice::Truncate))
                state.write(install.prefix.toUtf8() + '\n');
        }
        return install;
    }
    return {};
}

QStringList runningPrefixes() {
    QStringList prefixes;
    for (QString prefix : Processes::winePrefixes("Battle.net.exe")) {
        prefix = QDir::cleanPath(prefix);
        if (prefix.endsWith("/pfx"))
            prefix.chop(4);
        if (!prefixes.contains(prefix))
            prefixes << prefix;
    }
    return prefixes;
}

bool samePrefix(const QString &a, const QString &b) {
    auto real = [](const QString &prefix) {
        const QString path = QFileInfo(prefix + "/pfx").canonicalFilePath();
        return path.isEmpty() ? QDir::cleanPath(prefix) : path;
    };
    return real(a) == real(b);
}

QList<Game> games(const QString &prefix) {
    QList<Game> found;
    for (const Product &product : products(prefix)) {
        if (product.uid == "battle.net" || product.uid == "agent" || product.uid == "bna")
            continue;
        const Title *title = nullptr;
        for (const Title &known : Titles)
            if (product.uid == known.uid)
                title = &known;
        if (!title) {
            qCInfo(lcScan).noquote() << "battle.net: a game Omalaunch does not know:" << product.uid;
            continue;
        }
        const QString folder = linuxPath(prefix, product.folder);
        if (folder.isEmpty() || !QFileInfo(folder).isDir()) {
            qCInfo(lcScan).noquote() << "battle.net:" << title->name << "folder is not there:" << product.folder;
            continue;
        }
        Game game;
        game.name = title->name;
        game.id = "battlenet:" + game.name;
        game.store = "battlenet";
        game.product = title->code;
        game.appName = product.uid;
        // As Wine sees it: that is how the game's process shows its path.
        game.installDir = product.folder;
        found.append(game);
    }
    return found;
}

}
