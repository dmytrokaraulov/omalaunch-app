#include "themedicon.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>

#include "logging.h"
#include "theme.h"

namespace {

constexpr auto HookName = "50-omalaunch-icon";

// A color only counts when it is a plain #RRGGBB.
QString validColor(const QHash<QString, QString> &colors, const QString &key, const QString &fallback) {
    static const QRegularExpression valid("^#[0-9a-fA-F]{6}$");
    const QString value = colors.value(key);
    return valid.match(value).hasMatch() ? value : fallback;
}

QString readFile(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

QString bundledTemplate() {
    return readFile(":/omalaunch.svg.in");
}

}

QString ThemedIcon::render(const QString &svgTemplate, const QString &colorsPath) {
    // The menu draws its own icons in its text color, which is the theme's foreground.
    const QString color = validColor(Theme::readColors(colorsPath), "foreground", "#d4d4d8");
    QString svg = svgTemplate;
    return svg.replace("@COLOR@", color);
}

bool ThemedIcon::installIcon(const QString &svgTemplate, const QString &home, const QString &colorsPath) {
    const QString svg = render(svgTemplate, colorsPath);
    const QString path = home + "/.local/share/icons/hicolor/scalable/apps/omalaunch.svg";
    if (svg.isEmpty() || readFile(path) == svg)
        return false;

    QDir().mkpath(QFileInfo(path).absolutePath());
    // Written beside the target and renamed into place, so the launcher never
    // reads a half-written icon while a theme is being switched.
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(svg.toUtf8());
    return file.commit();
}

QString ThemedIcon::hookScript() {
    return "#!/bin/bash\n"
           "# Installed by omalaunch: recolors its launcher icon for the new theme.\n"
           "omalaunch --refresh-icon >/dev/null 2>&1 || true\n";
}

bool ThemedIcon::installHook(const QString &home) {
    const QString omarchy = QStandardPaths::findExecutable("omarchy");
    if (omarchy.isEmpty())
        return false;
    const QString installed = home + "/.config/omarchy/hooks/theme-set.d/" + HookName;
    if (readFile(installed) == hookScript())
        return false;

    // `omarchy hook install` copies the file under its own name, so the script
    // is written to a temporary folder under the name the hook should keep.
    QTemporaryDir directory;
    if (!directory.isValid())
        return false;
    const QString script = directory.path() + "/" + HookName;
    QFile file(script);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(hookScript().toUtf8());
    file.close();

    QProcess process;
    process.setStandardOutputFile(QProcess::nullDevice());
    process.setStandardErrorFile(QProcess::nullDevice());
    process.start(omarchy, {"hook", "install", "theme-set", script});
    return process.waitForFinished(5000) && process.exitCode() == 0;
}

void ThemedIcon::refresh(bool withHook, const QString &home) {
    const QString root = home.isEmpty() ? QDir::homePath() : home;
    if (!QFileInfo::exists(root + "/.config/omarchy"))
        return;

    const QString colors = root + "/.local/state/omarchy/current/theme/colors.toml";
    if (QFileInfo::exists(colors) && installIcon(bundledTemplate(), root, colors))
        qCInfo(lcTheme) << "launcher icon rewritten for the current theme";
    if (withHook && installHook(root))
        qCInfo(lcTheme) << "theme-set hook installed";
}
