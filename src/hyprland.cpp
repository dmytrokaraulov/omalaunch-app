#include "hyprland.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>

#include "logging.h"

namespace Hyprland {
namespace {

QString hyprctl() {
    static const QString path = QStandardPaths::findExecutable("hyprctl");
    return path;
}

QByteArray run(const QStringList &arguments) {
    // Runs on the window's thread; a slow hyprctl shows up in the log.
    Log::Timer timer("hyprctl " + arguments.join(' ').left(60), 50);
    QProcess process;
    process.setStandardErrorFile(QProcess::nullDevice());
    process.start(hyprctl(), arguments);
    if (!process.waitForFinished(1000)) {
        process.kill();
        qCWarning(lcHypr) << "hyprctl timed out after 1 s:" << arguments.join(' ').left(80);
        return {};
    }
    return process.readAllStandardOutput();
}

}

bool available() {
    return !hyprctl().isEmpty() && !qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE");
}

QJsonArray clients() {
    return available() ? QJsonDocument::fromJson(run({"-j", "clients"})).array() : QJsonArray();
}

QJsonObject activeWindow() {
    return available() ? QJsonDocument::fromJson(run({"-j", "activewindow"})).object() : QJsonObject();
}

QJsonArray binds() {
    return available() ? QJsonDocument::fromJson(run({"-j", "binds"})).array() : QJsonArray();
}

QString configErrors() {
    return available() ? QString::fromUtf8(run({"configerrors"})).trimmed() : QString();
}

void reload() {
    if (available())
        run({"reload"});
}

int activeWorkspaceId() {
    if (!available())
        return 0;
    return QJsonDocument::fromJson(run({"-j", "activeworkspace"})).object().value("id").toInt();
}

bool eval(const QString &lua) {
    if (!available())
        return false;
    const QByteArray answer = run({"eval", lua}).trimmed();
    if (answer != "ok")
        qCDebug(lcHypr) << "eval refused:" << lua.left(80) << "->" << answer.left(80);
    return answer == "ok";
}

bool dispatch(const QString &lua, const QString &legacy) {
    if (!available())
        return false;
    const QByteArray answer = run({"dispatch", lua}).trimmed();
    if (answer == "ok")
        return true;
    qCDebug(lcHypr) << "lua dispatch refused:" << lua.left(80) << "->" << answer.left(80);
    if (legacy.isEmpty())
        return false;
    const QByteArray legacyAnswer = run({"dispatch", legacy}).trimmed();
    if (legacyAnswer != "ok")
        qCWarning(lcHypr) << "dispatch failed both ways:" << legacy.left(80) << "->" << legacyAnswer.left(80);
    return legacyAnswer == "ok";
}

}
