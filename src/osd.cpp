#include "osd.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>

#include "logging.h"

namespace Osd {

bool available() {
    static const bool found = !QStandardPaths::findExecutable("omarchy-shell").isEmpty();
    return found;
}

QByteArray payload(const QString &message, int durationMs) {
    // The rocket is the icon the launcher's own "Launching…" message uses.
    return QJsonDocument(QJsonObject{{"icon", QString::fromUtf8("\xf3\xb1\x93\x9e")},
                                     {"message", message},
                                     {"duration", durationMs}})
        .toJson(QJsonDocument::Compact);
}

void show(const QString &message, int durationMs) {
    if (!available())
        return;
    qCInfo(lcApp).noquote() << "osd:" << message << (durationMs ? "(" + QString::number(durationMs) + " ms)" : "");
    // Detached: the pill is shown by the shell, and this must also work when
    // the app quits right afterwards.
    QProcess::startDetached("omarchy-shell", {"osd", "show", QString::fromUtf8(payload(message, durationMs))});
}

void close() {
    if (!available())
        return;
    qCInfo(lcApp) << "osd closed";
    QProcess::startDetached("omarchy-shell", {"osd", "close"});
}

}
