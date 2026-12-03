#include "notifier.h"

#include <QStandardPaths>

#include "logging.h"

Notifier::Notifier(QObject *parent) : QObject(parent) {}

bool Notifier::available() {
    static const bool found = !QStandardPaths::findExecutable("notify-send").isEmpty();
    return found;
}

QStringList Notifier::arguments(const QString &summary, const QString &body, Urgency urgency, int timeoutMs,
                                uint replaceId) {
    static const char *levels[] = {"low", "normal", "critical"};
    QStringList list{"--app-name=Games", "--icon=omalaunch", QString("--urgency=") + levels[urgency],
                     "--expire-time=" + QString::number(timeoutMs), "--print-id"};
    if (replaceId)
        list << "--replace-id=" + QString::number(replaceId);
    list << summary << body;
    return list;
}

void Notifier::show(const QString &summary, const QString &body, Urgency urgency, int timeoutMs) {
    if (!available())
        return;
    const Pending message{summary, body, urgency, timeoutMs};
    // notify-send answers with the new id, which the next message needs in order
    // to replace this one; so a message that comes in while one is on its way
    // waits, and only the newest of those waiting is sent.
    if (m_running) {
        m_pending = message;
        m_hasPending = true;
        return;
    }
    send(message);
}

void Notifier::send(const Pending &message) {
    // A message about something else must not replace the old one.
    if (message.summary != m_summary)
        m_id = 0;
    m_summary = message.summary;

    qCInfo(lcApp).noquote() << "notification:" << message.summary << "-" << message.body
                            << (m_id ? "(replaces " + QString::number(m_id) + ")" : "");
    m_running = new QProcess(this);
    connect(m_running, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
        QProcess *process = m_running;
        m_running = nullptr;
        bool ok = false;
        const uint id = process->readAllStandardOutput().trimmed().toUInt(&ok);
        if (ok)
            m_id = id;
        process->deleteLater();
        // The game was already up before this message finished being created.
        if (m_dismissWhenSent) {
            m_dismissWhenSent = false;
            dismiss();
            return;
        }
        if (m_hasPending) {
            m_hasPending = false;
            send(m_pending);
        }
    });
    connect(m_running, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        qCWarning(lcApp) << "notify-send could not start";
        m_running->deleteLater();
        m_running = nullptr;
    });
    m_running->setStandardErrorFile(QProcess::nullDevice());
    m_running->start("notify-send", arguments(message.summary, message.body, message.urgency, message.timeoutMs, m_id));
}

void Notifier::dismiss() {
    m_hasPending = false;
    if (m_summary.isEmpty())
        return;
    if (m_running) {
        m_dismissWhenSent = true;
        return;
    }
    qCInfo(lcApp) << "notification dismissed:" << m_summary;
    // Omarchy can take a notification away by its summary.
    const QString omarchy = QStandardPaths::findExecutable("omarchy");
    if (!omarchy.isEmpty() && !QProcess::startDetached(omarchy, {"notification", "dismiss", m_summary}))
        qCWarning(lcApp) << "could not dismiss the notification";
    m_summary.clear();
    m_id = 0;
}

void Notifier::flash(const QString &summary, const QString &body, int timeoutMs) {
    if (!available())
        return;
    // Detached, so it still goes out when the app quits right afterwards.
    QStringList list = arguments(summary, body, Normal, timeoutMs, 0);
    list.removeAll("--print-id");
    qCInfo(lcApp).noquote() << "notification:" << summary << "-" << body;
    QProcess::startDetached("notify-send", list);
}
