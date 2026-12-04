#pragma once

#include <QJsonDocument>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>

// Downloads cover art for games that have none locally, the last step after
// the user's own cover and the art Steam and Battle.net already keep on disk.
//
// A launcher's own cover address is used when it gave one; otherwise only
// Steam's public image server is used, so no account or key is needed.
// A game that is not from Steam is looked up in Steam's store by its exact
// name, which finds games that are sold there too. Covers are saved in a cache
// folder, and a game with no cover anywhere is not asked about again for a
// week. Nothing happens when the network is down, and the grid keeps showing
// the letter tile.
class CoverFetcher : public QObject {
    Q_OBJECT

public:
    explicit CoverFetcher(const QString &directory, QObject *parent = nullptr);

    void setEnabled(bool enabled) { m_enabled = enabled; }

    // A cover downloaded earlier, or an empty string.
    QString cached(const QString &gameId) const;

    // Queues a download unless disabled, already cached or recently missed.
    // steamAppId may be empty; the name is then searched for in Steam's store.
    // With a url, that address is downloaded instead and Steam is not asked.
    void request(const QString &gameId, const QString &name, const QString &steamAppId, const QString &url = {});

    // The pieces below are public so the tests can check them without a network.

    // A file name stem for a game id.
    static QString fileKey(const QString &gameId);
    // The Steam app id of the search result whose name is exactly the game's, or empty.
    static QString appIdFromSearch(const QJsonDocument &search, const QString &name);
    // Whether downloaded bytes are a real picture big enough to be a cover.
    static bool isUsableImage(const QByteArray &bytes);
    static QStringList imageUrls(const QString &steamAppId);

signals:
    void ready(const QString &gameId, const QString &path);

private:
    struct Job {
        QString id, name, appId;
        QStringList urls;
    };

    void next();
    void search();
    void download();
    void finish(bool miss);
    QString path(const QString &gameId, const char *extension) const;
    bool recentlyMissed(const QString &gameId) const;

    QNetworkAccessManager m_network;
    QString m_directory;
    bool m_enabled = true;
    QList<Job> m_queue;
    Job m_job;
    bool m_busy = false;
};
