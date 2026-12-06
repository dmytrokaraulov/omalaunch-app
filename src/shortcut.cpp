#include "shortcut.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QRegularExpression>

#include "hyprland.h"
#include "logging.h"

namespace Shortcut {
namespace {

const QString Begin = QStringLiteral("-- >>> omalaunch shortcut (added by Omalaunch; delete this block to take it away)");
const QString End = QStringLiteral("-- <<< omalaunch shortcut");

QString read(const QString &file) {
    QFile in(file);
    return in.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(in.readAll()) : QString();
}

// QFile, not QSaveFile: a bindings file that is a link into a dotfiles folder
// stays a link.
bool write(const QString &file, const QString &text) {
    QFile out(file);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        return false;
    return out.write(text.toUtf8()) >= 0;
}

QString line(const Combo &combo) {
    return QStringLiteral("o.bind(\"%1\", \"Games\", { launch = \"omalaunch\" })").arg(combo.lua);
}

}

QList<Combo> candidates() {
    // SHIFT 1, CTRL 4, ALT 8, SUPER 64.
    return {
        {"SUPER + ALT + P", 72, "P"},
        {"SUPER + ALT + G", 72, "G"},
        {"SUPER + CTRL + G", 68, "G"},
        {"SUPER + ALT + L", 72, "L"},
    };
}

QString readable(const QString &lua) {
    QStringList parts;
    for (const QString &part : lua.split(" + ", Qt::SkipEmptyParts))
        parts << (part.size() > 1 ? part.left(1).toUpper() + part.mid(1).toLower() : part.toUpper());
    return parts.join(" + ");
}

State stateOf(const QString &text) {
    if (text.contains(Begin) && text.contains(End))
        return State::Added;
    // A line of the person's own, not a comment, that binds something to omalaunch.
    static const QRegularExpression own(R"(^\s*(?!--).*bind.*omalaunch)", QRegularExpression::MultilineOption);
    return own.match(text).hasMatch() ? State::Present : State::Absent;
}

QString labelIn(const QString &text) {
    const int begin = text.indexOf(Begin);
    const int end = text.indexOf(End);
    if (begin < 0 || end < begin)
        return {};
    static const QRegularExpression quoted(R"re(o\.bind\("([^"]+)")re");
    const auto match = quoted.match(text.mid(begin, end - begin));
    return match.hasMatch() ? readable(match.captured(1)) : QString();
}

QString withoutBlock(const QString &text) {
    const int begin = text.indexOf(Begin);
    const int end = text.indexOf(End);
    if (begin < 0 || end < begin)
        return text;
    int stop = end + End.size();
    if (stop < text.size() && text.at(stop) == '\n')
        ++stop;
    int start = begin;
    // The blank line this app put in front of its block goes with it.
    if (start >= 2 && text.at(start - 1) == '\n' && text.at(start - 2) == '\n')
        --start;
    return text.left(start) + text.mid(stop);
}

QString withBlock(const QString &text, const Combo &combo) {
    QString base = withoutBlock(text);
    if (!base.isEmpty() && !base.endsWith('\n'))
        base += '\n';
    if (!base.isEmpty())
        base += '\n';
    return base + Begin + '\n' + line(combo) + '\n' + End + '\n';
}

bool firstFree(const QSet<QString> &used, Combo *combo) {
    for (const Combo &candidate : candidates()) {
        if (!used.contains(QString::number(candidate.mask) + ":" + candidate.key)) {
            *combo = candidate;
            return true;
        }
    }
    return false;
}

QString path(const QString &home) {
    return home + "/.config/hypr/bindings.lua";
}

State state(const QString &home) {
    if (!Hyprland::available() || !QFileInfo(path(home)).isFile())
        return State::Unavailable;
    return stateOf(read(path(home)));
}

QString label(const QString &home) {
    const QString added = labelIn(read(path(home)));
    return added.isEmpty() ? readable(candidates().first().lua) : added;
}

Result add(const QString &home) {
    Result result;
    const QString file = path(home);
    if (state(home) == State::Unavailable) {
        result.message = QObject::tr("The Hyprland bindings file was not found");
        return result;
    }
    const QString before = read(file);
    if (stateOf(before) != State::Absent) {
        result.ok = true;
        result.label = label(home);
        return result;
    }

    QSet<QString> used;
    for (const QJsonValue &bind : Hyprland::binds()) {
        const QJsonObject object = bind.toObject();
        used.insert(QString::number(object.value("modmask").toInt()) + ":" + object.value("key").toString().toUpper());
    }
    Combo combo;
    if (!firstFree(used, &combo)) {
        result.message = QObject::tr("Every shortcut Omalaunch could use is taken already");
        return result;
    }

    const QString backup = file + ".bak." + QString::number(QDateTime::currentSecsSinceEpoch());
    const QString errorsBefore = Hyprland::configErrors();
    QFile::copy(file, backup);
    if (!write(file, withBlock(before, combo))) {
        result.message = QObject::tr("Could not write %1").arg(file);
        return result;
    }
    Hyprland::reload();
    const QString errorsAfter = Hyprland::configErrors();
    if (!errorsAfter.isEmpty() && errorsAfter != errorsBefore) {
        qCWarning(lcApp) << "Hyprland refused the shortcut; putting the bindings back:" << errorsAfter.left(160);
        write(file, before);
        Hyprland::reload();
        result.message = QObject::tr("Hyprland did not accept it, so nothing was changed");
        return result;
    }
    qCInfo(lcApp) << "keyboard shortcut added:" << combo.lua << "| copy of the file:" << backup;
    result.ok = true;
    result.label = readable(combo.lua);
    return result;
}

Result remove(const QString &home) {
    Result result;
    const QString file = path(home);
    const QString before = read(file);
    if (stateOf(before) != State::Added) {
        result.ok = true;
        return result;
    }
    const QString backup = file + ".bak." + QString::number(QDateTime::currentSecsSinceEpoch());
    QFile::copy(file, backup);
    if (!write(file, withoutBlock(before))) {
        result.message = QObject::tr("Could not write %1").arg(file);
        return result;
    }
    Hyprland::reload();
    qCInfo(lcApp) << "keyboard shortcut removed | copy of the file:" << backup;
    result.ok = true;
    return result;
}

}
