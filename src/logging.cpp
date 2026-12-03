#include "logging.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMutex>
#include <QMutexLocker>
#include <QSysInfo>

#include <cstdio>
#include <unistd.h>

Q_LOGGING_CATEGORY(lcApp, "app")
Q_LOGGING_CATEGORY(lcScan, "scan")
Q_LOGGING_CATEGORY(lcBattleNet, "battlenet")
Q_LOGGING_CATEGORY(lcCovers, "covers")
Q_LOGGING_CATEGORY(lcHypr, "hypr")
Q_LOGGING_CATEGORY(lcTheme, "theme")
Q_LOGGING_CATEGORY(lcPerf, "perf")

namespace Log {
namespace {

constexpr qint64 MaxBytes = 5 * 1024 * 1024;

QMutex lock;
QFile file;
QString logPath;
bool toTerminal = false;
QtMessageHandler previous = nullptr;
QElapsedTimer started;

void rotate() {
    file.close();
    QFile::remove(logPath + ".1");
    QFile::rename(logPath, logPath + ".1");
    file.setFileName(logPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append))
        fputs("omalaunch: cannot write the log file\n", stderr);
}

void handler(QtMsgType type, const QMessageLogContext &context, const QString &message) {
    const char *level = "INFO ";
    switch (type) {
    case QtDebugMsg: level = "DEBUG"; break;
    case QtInfoMsg: level = "INFO "; break;
    case QtWarningMsg: level = "WARN "; break;
    case QtCriticalMsg: level = "ERROR"; break;
    case QtFatalMsg: level = "FATAL"; break;
    }
    // Qt's own messages have no category, or "default" or "qt.*"/"qml".
    QString category = context.category ? QString::fromLatin1(context.category) : QString();
    if (category.isEmpty() || category == "default")
        category = "qt";

    // One line per message, so the file can be searched and compared.
    QString text = message;
    text.replace('\n', " | ").replace('\r', ' ');
    const QString line = QDateTime::currentDateTime().toString("yyyy-MM-ddTHH:mm:ss.zzz") + " " + level + " "
                         + category.leftJustified(9) + " " + text + "\n";

    QMutexLocker locker(&lock);
    if (file.isOpen()) {
        file.write(line.toUtf8());
        file.flush();
        if (file.size() > MaxBytes)
            rotate();
    }
    if (toTerminal || type >= QtCriticalMsg)
        fputs(line.toUtf8().constData(), stderr);
    if (type == QtFatalMsg)
        abort();
}

int openDescriptors() {
    return QDir("/proc/self/fd").entryList(QDir::NoDotAndDotDot).size();
}

int threadCount() {
    return QDir("/proc/self/task").entryList(QDir::Dirs | QDir::NoDotAndDotDot).size();
}

}

double residentMegabytes() {
    QFile statm("/proc/self/statm");
    if (!statm.open(QIODevice::ReadOnly))
        return 0;
    const auto parts = statm.readAll().split(' ');
    return parts.size() > 1 ? parts.at(1).toLongLong() * sysconf(_SC_PAGESIZE) / 1048576.0 : 0;
}

qint64 uptimeMs() {
    return started.isValid() ? started.elapsed() : 0;
}

void install(const QString &path) {
    started.start();
    logPath = path;
    QDir().mkpath(QFileInfo(path).absolutePath());
    file.setFileName(path);
    if (file.exists() && file.size() > MaxBytes) {
        QFile::remove(path + ".1");
        QFile::rename(path, path + ".1");
    }
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append))
        fprintf(stderr, "omalaunch: cannot write the log file %s\n", qPrintable(path));
    toTerminal = isatty(fileno(stderr));
    // Everything the app says is kept, including debug lines.
    QLoggingCategory::setFilterRules("*.debug=true\nqt.*.debug=false\n");
    previous = qInstallMessageHandler(handler);
}

QString path() {
    return logPath;
}

void logStartup() {
    qCInfo(lcApp).noquote() << "=== omalaunch" << QCoreApplication::applicationVersion() << "started, pid"
                  << QCoreApplication::applicationPid() << "===";
    qCInfo(lcApp).noquote() << "qt" << qVersion() << "| platform" << QGuiApplication::platformName() << "|"
                  << QSysInfo::prettyProductName() << "| kernel" << QSysInfo::kernelVersion();
    qCInfo(lcApp).noquote() << "session: wayland" << qEnvironmentVariable("WAYLAND_DISPLAY")
                  << "| desktop" << qEnvironmentVariable("XDG_CURRENT_DESKTOP")
                  << "| hyprland" << (qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE") ? "no" : "yes")
                  << "| omarchy" << QFileInfo::exists(QDir::homePath() + "/.config/omarchy")
                  << "| offline" << qEnvironmentVariableIsSet("OMALAUNCH_OFFLINE");
    qCInfo(lcApp).noquote() << "log file" << logPath;
}

Timer::~Timer() {
    const qint64 ms = m_time.elapsed();
    if (ms >= m_warn)
        qCWarning(lcPerf).noquote() << "slow:" << m_what << ms << "ms";
    else if (m_report == Always)
        qCDebug(lcPerf).noquote() << m_what << ms << "ms";
}

Watchdog::Watchdog(QObject *parent) : QObject(parent) {
    m_last.start();
    m_tick.setInterval(250);
    connect(&m_tick, &QTimer::timeout, this, &Watchdog::tick);
    m_tick.start();
    // The first sample is soon, to see the cost of starting; then every minute.
    m_sample.setInterval(60000);
    connect(&m_sample, &QTimer::timeout, this, &Watchdog::sample);
    m_sample.start();
    QTimer::singleShot(3000, this, &Watchdog::sample);
}

void Watchdog::tick() {
    // This timer fires every 250 ms; if it fires much later, something held the
    // window's thread (a slow command, a blocking read) for that long.
    const qint64 gap = m_last.restart();
    if (gap > 500)
        qCWarning(lcPerf) << "ui thread stalled" << gap - 250 << "ms";
}

void Watchdog::sample() {
    qCInfo(lcPerf).noquote() << "resources: rss" << QString::number(residentMegabytes(), 'f', 1) << "MB, threads"
                             << threadCount() << ", open files" << openDescriptors();
}

}
