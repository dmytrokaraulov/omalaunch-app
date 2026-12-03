#include "gamemodel.h"

#include <algorithm>

int GameModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_visible.size();
}

QVariant GameModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= m_visible.size())
        return {};
    const Game &game = m_visible.at(index.row());
    switch (role) {
    case NameRole: return game.name;
    case StoreRole: return game.store;
    case CoverRole: return game.cover;
    case GameIdRole: return game.id;
    }
    return {};
}

QHash<int, QByteArray> GameModel::roleNames() const {
    return {{NameRole, "name"}, {StoreRole, "store"}, {CoverRole, "cover"}, {GameIdRole, "gameId"}};
}

void GameModel::setGames(const QList<Game> &games) {
    m_all = games;
    // Most recently played first, as in Steam's library; games never played
    // follow, alphabetically.
    std::sort(m_all.begin(), m_all.end(), [](const Game &a, const Game &b) {
        if (a.lastPlayed != b.lastPlayed)
            return a.lastPlayed > b.lastPlayed;
        return QString::compare(a.name, b.name, Qt::CaseInsensitive) < 0;
    });
    rebuild();
}

void GameModel::setCover(const QString &gameId, const QString &cover) {
    for (auto &game : m_all)
        if (game.id == gameId)
            game.cover = cover;
    for (int row = 0; row < m_visible.size(); ++row)
        if (m_visible[row].id == gameId) {
            m_visible[row].cover = cover;
            emit dataChanged(index(row), index(row), {CoverRole});
        }
}

void GameModel::setFilter(const QString &text) {
    if (text == m_filter)
        return;
    m_filter = text;
    rebuild();
}

const Game *GameModel::at(int row) const {
    return row >= 0 && row < m_visible.size() ? &m_visible.at(row) : nullptr;
}

void GameModel::rebuild() {
    beginResetModel();
    m_visible.clear();
    for (const auto &game : std::as_const(m_all))
        if (m_filter.isEmpty() || game.name.contains(m_filter, Qt::CaseInsensitive))
            m_visible.append(game);
    endResetModel();
}
