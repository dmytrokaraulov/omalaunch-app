#include "steamscanner.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>

namespace {

QString readText(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

// Steam's .acf and .vdf files are lines of "key" "value" inside braces. The
// keys we need are unique enough that matching the line is simpler and safer
// than writing a full parser.
QStringList values(const QString &text, const QString &key) {
    const QRegularExpression expression("^\\s*\"" + QRegularExpression::escape(key) + "\"\\s+\"([^\"]*)\"",
                                        QRegularExpression::MultilineOption);
    QStringList found;
    auto it = expression.globalMatch(text);
    while (it.hasNext())
        found << it.next().captured(1);
    return found;
}

QString firstValue(const QString &text, const QString &key) {
    const auto all = values(text, key);
    return all.isEmpty() ? QString() : all.first();
}

// localconfig.vdf nests the games two levels deep and repeats app ids in
// other sections, so it needs a real parser: "key" "value" pairs and
// "key" { ... } blocks. Keys are lowercased, because Steam's casing varies.
struct VdfNode {
    QString value;
    QMap<QString, VdfNode> children;
};

struct Token {
    enum Kind { String, Open, Close } kind;
    QString text;
};

QList<Token> tokenize(const QString &text) {
    QList<Token> tokens;
    int i = 0;
    const int n = text.size();
    while (i < n) {
        const QChar c = text[i];
        if (c.isSpace()) {
            ++i;
        } else if (c == '/' && i + 1 < n && text[i + 1] == '/') {
            while (i < n && text[i] != '\n')
                ++i;
        } else if (c == '{') {
            tokens.append(Token{Token::Open, {}});
            ++i;
        } else if (c == '}') {
            tokens.append(Token{Token::Close, {}});
            ++i;
        } else if (c == '"') {
            QString string;
            for (++i; i < n && text[i] != '"'; ++i) {
                if (text[i] == '\\' && i + 1 < n)
                    ++i;
                string += text[i];
            }
            ++i;
            tokens.append(Token{Token::String, string});
        } else {
            ++i;
        }
    }
    return tokens;
}

VdfNode parseBlock(const QList<Token> &tokens, int &position) {
    VdfNode node;
    while (position < tokens.size()) {
        const Token &token = tokens[position++];
        if (token.kind == Token::Close)
            return node;
        if (token.kind != Token::String)
            continue;
        const QString key = token.text.toLower();
        if (position < tokens.size() && tokens[position].kind == Token::String)
            node.children[key].value = tokens[position++].text;
        else if (position < tokens.size() && tokens[position].kind == Token::Open) {
            ++position;
            node.children[key] = parseBlock(tokens, position);
        }
    }
    return node;
}

}

QHash<QString, qint64> SteamScanner::lastPlayed(const QString &steamRoot) {
    QHash<QString, qint64> times;
    const auto accounts = QDir(steamRoot + "/userdata").entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const auto &account : accounts) {
        const auto tokens = tokenize(readText(steamRoot + "/userdata/" + account + "/config/localconfig.vdf"));
        int position = 0;
        const VdfNode root = parseBlock(tokens, position);

        const VdfNode *node = &root;
        for (const char *key : {"userlocalconfigstore", "software", "valve", "steam", "apps"}) {
            const auto found = node->children.constFind(key);
            if (found == node->children.constEnd()) {
                node = nullptr;
                break;
            }
            node = &found.value();
        }
        if (!node)
            continue;
        // More than one Steam account can have played a game; the latest wins.
        for (auto app = node->children.constBegin(); app != node->children.constEnd(); ++app) {
            const qint64 time = app.value().children.value("lastplayed").value.toLongLong();
            if (time > times.value(app.key(), 0))
                times.insert(app.key(), time);
        }
    }
    return times;
}

SteamScanner::Install SteamScanner::locate(const QString &home, const QStringList &searchPaths) {
    QStringList roots{home + "/.steam/root", home + "/.steam/steam"};
    const QString data = qEnvironmentVariable("XDG_DATA_HOME");
    if (home == QDir::homePath() && data.startsWith('/'))
        roots << data + "/Steam";
    roots << home + "/.local/share/Steam" << home + "/.steam/debian-installation";
    auto existing = [](const QStringList &candidates) {
        for (const QString &root : candidates)
            if (QFileInfo(root + "/steamapps").isDir())
                return QFileInfo(root).canonicalFilePath();
        return QString();
    };
    const QString native = existing(roots);
    const QString program = QStandardPaths::findExecutable("steam", searchPaths);
    if (!program.isEmpty() && !native.isEmpty())
        return {native, program, {}};
    const QString flatpakRoot = existing({home + "/.var/app/com.valvesoftware.Steam/.local/share/Steam"});
    const QString flatpak = QStandardPaths::findExecutable("flatpak", searchPaths);
    if (!flatpakRoot.isEmpty() && !flatpak.isEmpty())
        return {flatpakRoot, flatpak, {"run", "com.valvesoftware.Steam"}};
    // Installed and never started, or games to show without the program.
    return {native.isEmpty() ? home + "/.local/share/Steam" : native, program, {}};
}

QString SteamScanner::findInLibraries(const QString &steamRoot, const QString &file) {
    for (const QString &library : libraryDirectories(steamRoot))
        if (QFileInfo::exists(library + "/" + file))
            return QFileInfo(library + "/" + file).absolutePath();
    return {};
}

QStringList SteamScanner::libraryDirectories(const QString &steamRoot) {
    QStringList candidates{steamRoot + "/steamapps"};
    for (const auto &path : values(readText(steamRoot + "/steamapps/libraryfolders.vdf"), "path"))
        candidates << path + "/steamapps";

    QStringList directories;
    QSet<QString> seen;
    for (const auto &candidate : candidates) {
        const QString canonical = QFileInfo(candidate).canonicalFilePath();
        if (canonical.isEmpty() || seen.contains(canonical))
            continue;
        seen.insert(canonical);
        directories << canonical;
    }
    return directories;
}

bool SteamScanner::isTool(const QString &name) {
    for (const char *prefix : {"Proton", "Steam Linux Runtime", "Steamworks Common Redistributables"})
        if (name.startsWith(QLatin1String(prefix), Qt::CaseInsensitive))
            return true;
    return false;
}

QStringList SteamScanner::launchArguments(const QString &appId, int runningClients) {
    const QString url = "steam://rungameid/" + appId;
    return runningClients > 0 ? QStringList{"-ifrunning", url} : QStringList{url};
}

QString SteamScanner::findCover(const QString &steamRoot, const QString &appId) {
    const QString base = steamRoot + "/appcache/librarycache/" + appId;
    // Tall art first. Steam names it library_600x900.jpg or, in newer caches,
    // library_capsule.jpg, and keeps each in a folder named by a hash.
    // A header is the fallback; the 32x32 icon next to them is never used.
    for (const char *name : {"library_600x900.jpg", "library_capsule.jpg", "library_header.jpg", "header.jpg"}) {
        QDirIterator found(base, {name}, QDir::Files, QDirIterator::Subdirectories);
        if (found.hasNext())
            return found.next();
    }
    return {};
}

QList<Game> SteamScanner::scan(const QString &steamRoot) {
    QList<Game> games;
    QSet<QString> seen;
    const auto playedAt = lastPlayed(steamRoot);
    for (const auto &directory : libraryDirectories(steamRoot)) {
        for (const auto &file : QDir(directory).entryList({"appmanifest_*.acf"}, QDir::Files)) {
            const QString text = readText(directory + "/" + file);
            const QString appId = firstValue(text, "appid");
            const QString name = firstValue(text, "name");
            // StateFlags bit 4 means fully installed; an update pending on top
            // of that (6) is still playable.
            const int flags = firstValue(text, "StateFlags").toInt();
            if (appId.isEmpty() || name.isEmpty() || !(flags & 4) || isTool(name) || seen.contains(appId))
                continue;
            seen.insert(appId);
            // localconfig.vdf is what Steam's library sorts by; the manifest's
            // own timestamp is the fallback when that file is missing.
            const qint64 played = qMax(playedAt.value(appId, 0), firstValue(text, "LastPlayed").toLongLong());
            games.append({"steam:" + appId, name, "steam", findCover(steamRoot, appId), appId, {}, {}, played});
        }
    }
    return games;
}
