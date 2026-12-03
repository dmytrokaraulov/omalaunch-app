#pragma once

#include <QAbstractListModel>
#include <QList>

#include "game.h"

// The grid's data: every installed game, sorted by name, narrowed by the
// search text.
class GameModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum Roles { NameRole = Qt::UserRole + 1, StoreRole, CoverRole, GameIdRole };

    explicit GameModel(QObject *parent = nullptr) : QAbstractListModel(parent) {}

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setGames(const QList<Game> &games);
    void setFilter(const QString &text);
    // Changes one game's cover without rebuilding the list, so a cover that
    // arrives late does not disturb the selection.
    void setCover(const QString &gameId, const QString &cover);

    // The game shown at a row of the filtered list, or nullptr.
    const Game *at(int row) const;

private:
    void rebuild();

    QList<Game> m_all;
    QList<Game> m_visible;
    QString m_filter;
};
