#pragma once

#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QProcess>
#include <QTimer>

class Theme : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString accent READ accent NOTIFY changed)
    Q_PROPERTY(QString accentForeground READ accentForeground NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)
    Q_PROPERTY(QString background READ background NOTIFY changed)
    Q_PROPERTY(QString surface READ surface NOTIFY changed)
    Q_PROPERTY(QString selection READ selection NOTIFY changed)
    Q_PROPERTY(QString foreground READ foreground NOTIFY changed)
    Q_PROPERTY(QString subtle READ subtle NOTIFY changed)
    Q_PROPERTY(bool dark READ dark NOTIFY changed)
    // True while a window is showing; Hyprland's corner rounding is only
    // looked up then, instead of once a second for as long as the app lives.
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)

public:
    explicit Theme(const QString &currentDirectory = {}, QObject *parent = nullptr, const QString &hyprctl = {});
    ~Theme() override;

    QString accent() const { return color("accent", "#FFD60A"); }
    // The rest of Omarchy's palette. "surface" is the slightly lighter panel
    // color, "subtle" the dimmed text color; the fallbacks are a neutral dark.
    QString background() const { return color("background", "#0e0e10"); }
    QString surface() const { return color("lighter_background", "#18181b"); }
    QString selection() const { return color("selection", "#27272a"); }
    QString foreground() const { return color("foreground", "#e4e4e7"); }
    QString subtle() const { return color("dark_foreground", "#a1a1aa"); }
    bool dark() const { return m_colors.value("mode", "dark") != "light"; }
    QString accentForeground() const;
    int radius() const { return m_radius; }
    bool active() const { return m_active; }
    void setActive(bool active);

    static QString readAccent(const QString &path);
    static QHash<QString, QString> readColors(const QString &path);

signals:
    void changed();
    void activeChanged();

private:
    void reload();
    void refreshRounding();

    QString m_directory;
    QString color(const QString &key, const QString &fallback) const;

    QHash<QString, QString> m_colors;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QString m_hyprctl;
    int m_radius = 0;
    bool m_active = false;
    QProcess m_roundingProcess;
    QTimer m_roundingPoll, m_roundingTimeout;
};
