#include "configeditor.h"

#include <QStringList>

namespace ConfigEditor {

QString quote(const QString &text) {
    return '"' + text + '"';
}

bool quotable(const QString &text) {
    return !text.contains('"') && !text.contains('\n') && !text.contains('\r');
}

QString setValue(const QString &text, const QString &section, const QString &key, const QString &value) {
    const QString line = key + " = " + value;
    QStringList lines = text.split('\n');

    // The section runs from its header to the next header, which may be a
    // [[game]] table.
    int start = -1;
    int end = lines.size();
    for (int i = 0; i < lines.size(); ++i) {
        const QString trimmed = lines[i].trimmed();
        if (!trimmed.startsWith('['))
            continue;
        if (start >= 0) {
            end = i;
            break;
        }
        if (trimmed == '[' + section + ']')
            start = i;
    }

    if (start < 0) {
        // Not there yet: add the section at the end, after a blank line.
        QString result = text;
        if (!result.isEmpty() && !result.endsWith('\n'))
            result += '\n';
        if (!result.isEmpty() && !result.endsWith("\n\n"))
            result += '\n';
        return result + '[' + section + "]\n" + line + '\n';
    }

    int lastKeyLine = start;
    for (int i = start + 1; i < end; ++i) {
        const QString trimmed = lines[i].trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith('#'))
            continue;
        lastKeyLine = i;
        const int equals = trimmed.indexOf('=');
        if (equals > 0 && trimmed.left(equals).trimmed() == key) {
            // Keep a Windows line ending if the file has one.
            lines[i] = line + (lines[i].endsWith('\r') ? "\r" : "");
            return lines.join('\n');
        }
    }
    lines.insert(lastKeyLine + 1, line + (lines[lastKeyLine].endsWith('\r') ? "\r" : ""));
    return lines.join('\n');
}

}
