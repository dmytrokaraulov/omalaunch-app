#include "playhistory.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

PlayHistory::PlayHistory(const QString &path) : m_path(path) {
    load();
}

void PlayHistory::load() {
    QFile file(m_path);
    if (m_path.isEmpty() || !file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject object = QJsonDocument::fromJson(file.readAll()).object();
    for (auto it = object.begin(); it != object.end(); ++it)
        m_times.insert(it.key(), static_cast<qint64>(it.value().toDouble()));
}

void PlayHistory::record(const QString &gameId, qint64 seconds) {
    m_times.insert(gameId, seconds ? seconds : QDateTime::currentSecsSinceEpoch());
    save();
}

// Written beside the target and renamed into place, so a crash or a full disk
// never leaves a half-written history behind.
void PlayHistory::save() const {
    if (m_path.isEmpty())
        return;
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QJsonObject object;
    for (auto it = m_times.begin(); it != m_times.end(); ++it)
        object.insert(it.key(), static_cast<double>(it.value()));
    QSaveFile file(m_path);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(object).toJson(QJsonDocument::Compact));
        file.commit();
    }
}
