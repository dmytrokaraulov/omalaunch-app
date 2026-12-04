#include "coverfetcher.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>
#include <QUrlQuery>

#include "logging.h"

namespace {

constexpr int MissDays = 7;
constexpr qint64 MaxBytes = 8 * 1024 * 1024;

// "Hades II", "hades ii" and "Hades II™" are the same name.
QString normalized(const QString &name) {
    static const QRegularExpression other("[^\\p{L}\\p{N}]+");
    QString text = name.toLower();
    return text.replace(other, " ").trimmed();
}

}

CoverFetcher::CoverFetcher(const QString &directory, QObject *parent) : QObject(parent), m_directory(directory) {
    m_network.setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
}

QString CoverFetcher::fileKey(const QString &gameId) {
    static const QRegularExpression other("[^a-z0-9]+");
    QString key = gameId.toLower();
    return key.replace(other, "_");
}

QString CoverFetcher::path(const QString &gameId, const char *extension) const {
    return m_directory + "/" + fileKey(gameId) + "." + extension;
}

QString CoverFetcher::cached(const QString &gameId) const {
    const QString file = path(gameId, "jpg");
    return QFileInfo(file).size() > 0 ? file : QString();
}

bool CoverFetcher::recentlyMissed(const QString &gameId) const {
    const QFileInfo marker(path(gameId, "miss"));
    return marker.exists() && marker.lastModified().daysTo(QDateTime::currentDateTime()) < MissDays;
}

QString CoverFetcher::appIdFromSearch(const QJsonDocument &search, const QString &name) {
    const QString wanted = normalized(name);
    for (const auto &value : search.object().value("items").toArray()) {
        const QJsonObject item = value.toObject();
        if (!wanted.isEmpty() && normalized(item.value("name").toString()) == wanted)
            return QString::number(item.value("id").toInteger());
    }
    return {};
}

bool CoverFetcher::isUsableImage(const QByteArray &bytes) {
    if (bytes.isEmpty() || bytes.size() > MaxBytes)
        return false;
    const QImage image = QImage::fromData(bytes);
    return image.width() >= 200 && image.height() >= 100;
}

QStringList CoverFetcher::imageUrls(const QString &steamAppId) {
    const QString base = "https://cdn.cloudflare.steamstatic.com/steam/apps/" + steamAppId;
    // The tall library cover first; the wide header when a game has no tall one.
    return {base + "/library_600x900.jpg", base + "/header.jpg"};
}

void CoverFetcher::request(const QString &gameId, const QString &name, const QString &steamAppId, const QString &url) {
    if (!m_enabled || !cached(gameId).isEmpty() || recentlyMissed(gameId) || (steamAppId.isEmpty() && name.isEmpty()))
        return;
    if (m_job.id == gameId && m_busy)
        return;
    for (const Job &queued : std::as_const(m_queue))
        if (queued.id == gameId)
            return;
    qCInfo(lcCovers) << "queued" << name << "(" << gameId << ") from" << (!url.isEmpty() ? url : steamAppId.isEmpty() ? "a Steam search" : "Steam app " + steamAppId);
    m_queue.append({gameId, name, steamAppId, url.isEmpty() ? QStringList() : QStringList{url}});
    if (!m_busy)
        next();
}

void CoverFetcher::next() {
    if (m_queue.isEmpty()) {
        m_busy = false;
        return;
    }
    m_busy = true;
    m_job = m_queue.takeFirst();
    if (!m_job.urls.isEmpty())
        download();
    else if (m_job.appId.isEmpty())
        search();
    else {
        m_job.urls = imageUrls(m_job.appId);
        download();
    }
}

namespace {

QNetworkRequest requestFor(const QUrl &url) {
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, "omalaunch (Omarchy game launcher)");
    request.setTransferTimeout(15000);
    return request;
}

// A server that answers "not found" is a real answer; anything else (offline,
// timeout, server trouble) is worth trying again on a later start.
bool isDefinitive(QNetworkReply *reply) {
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    return status == 404 || status == 403 || status == 410;
}

}

void CoverFetcher::search() {
    QUrl url("https://store.steampowered.com/api/storesearch/");
    QUrlQuery query;
    query.addQueryItem("term", m_job.name);
    query.addQueryItem("cc", "us");
    query.addQueryItem("l", "en");
    url.setQuery(query);

    QElapsedTimer time;
    time.start();
    QNetworkReply *reply = m_network.get(requestFor(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, time] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            qCWarning(lcCovers) << "store search for" << m_job.name << "failed:" << reply->errorString() << "(" << time.elapsed() << "ms ); will retry next start";
            finish(false);
            return;
        }
        m_job.appId = appIdFromSearch(QJsonDocument::fromJson(reply->read(MaxBytes)), m_job.name);
        qCInfo(lcCovers) << "store search for" << m_job.name << "->" << (m_job.appId.isEmpty() ? "no exact match" : "app " + m_job.appId) << "(" << time.elapsed() << "ms )";
        if (m_job.appId.isEmpty()) {
            finish(true);
            return;
        }
        m_job.urls = imageUrls(m_job.appId);
        download();
    });
}

void CoverFetcher::download() {
    if (m_job.urls.isEmpty()) {
        finish(true);
        return;
    }
    const QUrl url(m_job.urls.takeFirst());
    QElapsedTimer time;
    time.start();
    QNetworkReply *reply = m_network.get(requestFor(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, url, time] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        qCInfo(lcCovers) << "GET" << url.toString() << "->" << (status ? QString::number(status) : reply->errorString()) << "(" << time.elapsed() << "ms )";
        if (reply->error() == QNetworkReply::NoError) {
            const QByteArray bytes = reply->read(MaxBytes + 1);
            if (isUsableImage(bytes)) {
                qCInfo(lcCovers) << "saved cover for" << m_job.name << bytes.size() << "bytes";
                QDir().mkpath(m_directory);
                QSaveFile file(path(m_job.id, "jpg"));
                if (file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit()) {
                    emit ready(m_job.id, path(m_job.id, "jpg"));
                    finish(false);
                    return;
                }
            }
            download();
        } else if (isDefinitive(reply)) {
            download();
        } else {
            finish(false);
        }
    });
}

void CoverFetcher::finish(bool miss) {
    if (miss)
        qCInfo(lcCovers) << "no cover found for" << m_job.name << "; not asking again for" << MissDays << "days";
    if (miss) {
        QDir().mkpath(m_directory);
        QFile marker(path(m_job.id, "miss"));
        if (marker.open(QIODevice::WriteOnly))
            marker.write(QDateTime::currentDateTime().toString(Qt::ISODate).toUtf8());
    }
    next();
}
