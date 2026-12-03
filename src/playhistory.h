#pragma once

#include <QHash>
#include <QString>
#include <QtTypes>

// When Omalaunch last launched each game, kept in a small JSON file. Steam
// tracks its own games, but it knows nothing about Battle.net, and a game
// launched from here should come first right away.
class PlayHistory {
public:
    // An empty path keeps the history in memory only.
    explicit PlayHistory(const QString &path = {});

    qint64 time(const QString &gameId) const { return m_times.value(gameId, 0); }

    // Remembers that the game was launched now, and saves right away.
    void record(const QString &gameId, qint64 seconds = 0);

private:
    void load();
    void save() const;

    QString m_path;
    QHash<QString, qint64> m_times;
};
