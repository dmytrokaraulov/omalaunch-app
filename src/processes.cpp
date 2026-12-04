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
        if (visit(cmdline.readAll()))
            return;
    }
}

}

bool commandLineContains(const QString &text) {
    Log::Timer timer("look for " + text + " in /proc", 20, Log::Timer::OnlySlow);
    const QByteArray needle = text.toUtf8();
    bool found = false;
    forEachCommandLine([&](QByteArray command) {
        command.replace('\0', ' ');
        found = command.contains(needle);
        return found;
    });
    return found;
}

bool programRunning(const QString &fileName, const QString &folder) {
    const QString inside = folder.isEmpty() ? QString() : QDir::cleanPath(folder) + '/';
    bool found = false;
    forEachCommandLine([&](const QByteArray &command) {
        QString program = QString::fromUtf8(command.left(command.indexOf('\0')));
        program.replace('\\', '/');
        // Proton shows a Linux folder as a drive, such as "Z:/home/...".
        if (program.size() > 1 && program.at(1) == ':')
            program.remove(0, 2);
        found = program.section('/', -1).compare(fileName, Qt::CaseInsensitive) == 0
                || (!inside.isEmpty() && program.startsWith(inside, Qt::CaseInsensitive));
        return found;
    });
    return found;
}

int countByProgram(const QString &pathSuffix) {
    const QByteArray suffix = pathSuffix.toUtf8();
    int count = 0;
    forEachCommandLine([&](const QByteArray &command) {
        const QByteArray program = command.left(command.indexOf('\0'));
        count += program.endsWith(suffix);
        return false;
    });
    return count;
}

}
