#include "launchwatch.h"

#include "logging.h"
#include "processes.h"

LaunchWatch::LaunchWatch(QObject *parent) : QObject(parent) {
    m_timer.setInterval(250);
    connect(&m_timer, &QTimer::timeout, this, &LaunchWatch::tick);
}

void LaunchWatch::start(const QString &name, const QString &program, int timeoutMs) {
    m_name = name;
    m_program = program;
    m_timeoutMs = timeoutMs;
    m_clock.start();
    qCInfo(lcApp).noquote() << "waiting for" << program << "to start";
    m_timer.start();
}

void LaunchWatch::tick() {
    if (Processes::programRunning(m_program)) {
        m_timer.stop();
        qCInfo(lcApp).noquote() << m_program << "started after" << m_clock.elapsed() / 1000 << "s";
        emit started();
    } else if (m_clock.elapsed() >= m_timeoutMs) {
        m_timer.stop();
        qCWarning(lcApp).noquote() << m_program << "did not start within" << m_timeoutMs / 1000 << "s";
        emit timedOut();
    }
}
