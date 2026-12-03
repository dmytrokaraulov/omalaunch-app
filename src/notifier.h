#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>

// Shows what a launch is doing as a desktop notification. Omarchy's shell draws
// these in its own style (the same as the volume and battery messages), so
// there is no window of our own to keep around while a game starts.
//
// One notification is reused for a whole launch: each show() replaces the one
// before it, so the text changes in place instead of stacking up.
class Notifier : public QObject {
    Q_OBJECT

public:
    enum Urgency { Low, Normal, Critical };

    explicit Notifier(QObject *parent = nullptr);

    // Whether notify-send is installed. Without it everything below does nothing.
    static bool available();

    // The notify-send arguments for a message; public so tests can check them.
    // replaceId of 0 means a new notification.
    static QStringList arguments(const QString &summary, const QString &body, Urgency urgency, int timeoutMs,
                                 uint replaceId);

    // Shows a message, replacing the one this notifier showed before. A
    // Critical one stays until it is dismissed.
    void show(const QString &summary, const QString &body, Urgency urgency = Normal, int timeoutMs = 30000);

    // Takes the current message away, for when the thing it announced is done.
    void dismiss();

    // A message that is not part of a launch and is not replaced later.
    static void flash(const QString &summary, const QString &body, int timeoutMs = 4000);

private:
    struct Pending {
        QString summary, body;
        Urgency urgency;
        int timeoutMs;
    };

    void send(const Pending &message);

    QProcess *m_running = nullptr;
    bool m_hasPending = false;
    bool m_dismissWhenSent = false;
    Pending m_pending{};
    QString m_summary;
    uint m_id = 0;
};
