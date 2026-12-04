#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>

// Waits for a game that another launcher was asked to start, so that a launch
// that does nothing can be reported instead of the app just disappearing.
class LaunchWatch : public QObject {
    Q_OBJECT

public:
    // Generous: a first start may set up Proton and the game's prefix.
    static constexpr int DefaultTimeoutMs = 180000;

    explicit LaunchWatch(QObject *parent = nullptr);

    bool busy() const { return m_timer.isActive(); }
    QString name() const { return m_name; }
    // program is the game's file name, such as "Game.exe". Any program from the
    // game's folder counts too: a start script, or another program picked in the
    // launcher, runs under a different name.
    void start(const QString &name, const QString &program, const QString &folder,
               int timeoutMs = DefaultTimeoutMs);

signals:
    void started();
    void timedOut();

private:
    void tick();

    QTimer m_timer;
    QElapsedTimer m_clock;
    QString m_name, m_program, m_folder;
    int m_timeoutMs = DefaultTimeoutMs;
};
