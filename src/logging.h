#pragma once

#include <QElapsedTimer>
#include <QLoggingCategory>
#include <QObject>
#include <QString>
#include <QTimer>

// One log file for everything the app does, so a session can be read back
// later to find slow spots and bugs. Each line is
//   2026-11-09T03:20:01.123 INFO  battlenet  Battle.net logged in (11.2 s)
// and the file is ~/.local/state/omalaunch/omalaunch.log. It is rotated at
// 5 MB, keeping one older file. Qt's own warnings (QML errors and so on) go
// in the same file.
Q_DECLARE_LOGGING_CATEGORY(lcApp)
Q_DECLARE_LOGGING_CATEGORY(lcScan)
Q_DECLARE_LOGGING_CATEGORY(lcBattleNet)
Q_DECLARE_LOGGING_CATEGORY(lcCovers)
Q_DECLARE_LOGGING_CATEGORY(lcHypr)
Q_DECLARE_LOGGING_CATEGORY(lcTheme)
Q_DECLARE_LOGGING_CATEGORY(lcPerf)

namespace Log {

// Milliseconds since install(), which is the start of the app.
qint64 uptimeMs();

// Resident memory of this process in megabytes.
double residentMegabytes();

// Starts logging to path (and to the terminal when there is one).
void install(const QString &path);

// Where the log is going, empty before install().
QString path();

// Writes the environment of this run: versions, display, Omarchy and Hyprland.
void logStartup();

// Logs how long a scope took, as a warning when it passed warnAfterMs.
// It is how the app finds out which work blocks the window. Work that repeats
// every second asks for OnlySlow, so that it does not fill the log.
class Timer {
public:
    enum Report { Always, OnlySlow };
    Timer(const QString &what, int warnAfterMs = 100, Report report = Always)
        : m_what(what), m_warn(warnAfterMs), m_report(report) { m_time.start(); }
    ~Timer();
    qint64 elapsed() const { return m_time.elapsed(); }

private:
    QString m_what;
    int m_warn;
    Report m_report;
    QElapsedTimer m_time;
};

// Notices when the window's thread was stuck, and writes memory use now and
// then: the two things that show up as "the app feels slow".
class Watchdog : public QObject {
    Q_OBJECT

public:
    explicit Watchdog(QObject *parent = nullptr);

private:
    void tick();
    void sample();

    QTimer m_tick, m_sample;
    QElapsedTimer m_last;
};

}
