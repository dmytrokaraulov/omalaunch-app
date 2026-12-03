#include "battlenetart.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace BattleNetArt {
namespace {

// The folders Wine may have put the client's cache in: the prefix itself, or
// its pfx folder when Proton made it.
QStringList cacheDirectories(const QString &prefix) {
    QStringList found;
    for (const QString &root : {prefix + "/pfx", prefix}) {
        const QDir users(root + "/drive_c/users");
        for (const QString &user : users.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            const QString cache = users.filePath(user) + "/AppData/Local/Battle.net/Cache";
            if (QFileInfo(cache).isDir())
                found << cache;
        }
    }
    return found;
}

// The cache stores a file under the first two byte pairs of its hash.
QString cachedFile(const QString &cache, const QString &hash) {
    if (hash.size() < 5)
        return {};
    const QString path = cache + "/" + hash.left(2) + "/" + hash.mid(2, 2) + "/" + hash;
    return QFileInfo(path).isFile() ? path : QString();
}

// What the manifests say: which key art a product uses, and which file holds each key art.
struct Manifests {
    QString keyArt;
    QString hash;
};

Manifests lookUp(const QString &cache, const QString &product) {
    Manifests found;
    QHash<QString, QString> hashes;

    QDirIterator files(cache, QDir::Files, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        QFile file(files.next());
        // Manifests are JSON files of a few hundred kilobytes; images and
        // everything else are skipped without being parsed.
        if (file.size() > 2000000 || !file.open(QIODevice::ReadOnly))
            continue;
        const QByteArray data = file.readAll();
        if (!data.startsWith("{") || !data.contains("KEY_ART"))
            continue;
        const QJsonObject manifest = QJsonDocument::fromJson(data).object();

        for (const auto &value : manifest.value("products").toArray()) {
            const QJsonObject entry = value.toObject();
            if (entry.value("id").toString().compare(product, Qt::CaseInsensitive) == 0 && found.keyArt.isEmpty())
                found.keyArt = entry.value("base").toObject().value("key_art").toString();
        }
        const QJsonObject all = manifest.value("files").toObject().value("default").toObject();
        for (auto it = all.begin(); it != all.end(); ++it)
            if (it.key().contains("KEY_ART"))
                hashes.insert(it.key(), it.value().toObject().value("hash").toString());
        if (!found.keyArt.isEmpty() && hashes.contains(found.keyArt))
            break;
    }
    found.hash = hashes.value(found.keyArt);
    return found;
}

// The cache keeps images without an extension; the bytes say what they are.
QString extensionOf(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QByteArray head = file.read(12);
    if (head.startsWith("\xFF\xD8"))
        return "jpg";
    if (head.startsWith("\x89PNG"))
        return "png";
    if (head.startsWith("RIFF") && head.mid(8, 4) == "WEBP")
        return "webp";
    return {};
}

}

QString findCover(const QString &prefix, const QString &product, const QString &destinationDir) {
    if (prefix.isEmpty() || product.isEmpty())
        return {};

    // A copy made earlier is used as it is, which also saves reading the cache.
    const QString stem = product.toLower();
    for (const char *extension : {"jpg", "png", "webp"}) {
        const QString existing = destinationDir + "/" + stem + "." + extension;
        if (QFileInfo(existing).size() > 0)
            return existing;
    }

    for (const QString &cache : cacheDirectories(prefix)) {
        const Manifests manifests = lookUp(cache, product);
        const QString source = cachedFile(cache, manifests.hash);
        const QString extension = source.isEmpty() ? QString() : extensionOf(source);
        if (extension.isEmpty())
            continue;

        const QString target = destinationDir + "/" + stem + "." + extension;
        QDir().mkpath(destinationDir);
        if (QFile::copy(source, target))
            return target;
    }
    return {};
}

}
