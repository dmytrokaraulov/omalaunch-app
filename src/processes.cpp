#include "processes.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>

#include "logging.h"

namespace Processes {
namespace {

// Calls visit with the command line of every readable process other than this
// one (arguments separated by NUL), until it returns true.
template <typename Visit>
void forEachCommandLine(Visit visit) {
    const qint64 self = QCoreApplication::applicationPid();
    const QDir proc("/proc");
    for (const QString &entry : proc.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        bool isPid = false;
        const qint64 pid = entry.toLongLong(&isPid);
        if (!isPid || pid == self)
            continue;
        QFile cmdline("/proc/" + entry + "/cmdline");
        if (!cmdline.open(QIODevice::ReadOnly))
            continue;
        if (visit(cmdline.readAll(), entry))
            return;
    }
}

}

bool commandLineContains(const QString &text) {
    Log::Timer timer("look for " + text + " in /proc", 20, Log::Timer::OnlySlow);
    const QByteArray needle = text.toUtf8();
    bool found = false;
    forEachCommandLine([&](QByteArray command, const QString &) {
        command.replace('\0', ' ');
        found = command.contains(needle);
        return found;
    });
    return found;
}

bool programRunning(const QString &fileName, const QString &folder) {
    const QString inside = folder.isEmpty() ? QString() : QDir::cleanPath(folder) + '/';
    bool found = false;
    forEachCommandLine([&](const QByteArray &command, const QString &) {
        QString program = QString::fromUtf8(command.left(command.indexOf('\0')));
        program.replace('\\', '/');
        // Proton shows a Linux folder as a drive, such as "Z:/home/...".
        if (program.size() > 1 && program.at(1) == ':')
            program.remove(0, 2);
        found = (!fileName.isEmpty() && program.section('/', -1).compare(fileName, Qt::CaseInsensitive) == 0)
                || (!inside.isEmpty() && program.startsWith(inside, Qt::CaseInsensitive));
        return found;
    });
    return found;
}

namespace {

// The program of a command line, with forward slashes.
QString programOf(const QByteArray &command) {
    QString program = QString::fromUtf8(command.left(command.indexOf('\0')));
    program.replace('\\', '/');
    return program;
}

}

QStringList winePrefixes(const QString &fileName) {
    QStringList prefixes;
    forEachCommandLine([&](const QByteArray &command, const QString &pid) {
        if (programOf(command).section('/', -1).compare(fileName, Qt::CaseInsensitive) != 0)
            return false;
        QFile environment("/proc/" + pid + "/environ");
        if (environment.open(QIODevice::ReadOnly))
            for (const QByteArray &entry : environment.readAll().split('\0'))
                if (entry.startsWith("WINEPREFIX="))
                    prefixes << QString::fromUtf8(entry.mid(11));
        return false;
    });
    return prefixes;
}

bool windowsGameRunning(const QString &windowsFolder) {
    if (windowsFolder.isEmpty())
        return false;
    const QString inside = QDir::cleanPath(windowsFolder) + '/';
    bool found = false;
    forEachCommandLine([&](const QByteArray &command, const QString &) {
        const QString program = programOf(command);
        if (!program.startsWith(inside, Qt::CaseInsensitive) || !program.endsWith(".exe", Qt::CaseInsensitive))
            return false;
        const QString name = program.section('/', -1);
        found = true;
        for (const char *helper : {"launcher", "error", "crash", "repair", "switcher", "browser"})
            found = found && !name.contains(QLatin1String(helper), Qt::CaseInsensitive);
        return found;
    });
    return found;
}

int countByProgram(const QString &pathSuffix) {
    const QByteArray suffix = pathSuffix.toUtf8();
    int count = 0;
    forEachCommandLine([&](const QByteArray &command, const QString &) {
        const QByteArray program = command.left(command.indexOf('\0'));
        count += program.endsWith(suffix);
        return false;
    });
    return count;
}

}
