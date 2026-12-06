QT += core gui gui-private network quick quickcontrols2 testlib dbus
CONFIG += link_pkgconfig
PKGCONFIG += sdl3
CONFIG += c++17 testcase
TARGET = omalaunch_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += \
    ../src/backend.h \
    ../src/battlenet.h \
    ../src/battlenetart.h \
    ../src/battlenetinstall.h \
    ../src/configeditor.h \
    ../src/coverfetcher.h \
    ../src/game.h \
    ../src/gamepadmap.h \
    ../src/gamepadservice.h \
    ../src/shortcut.h \
    ../src/gamepad.h \
    ../src/gamemodel.h \
    ../src/gamesconfig.h \
    ../src/heroic.h \
    ../src/launchwatch.h \
    ../src/hyprland.h \
    ../src/logging.h \
    ../src/notifier.h \
    ../src/osd.h \
    ../src/playhistory.h \
    ../src/processes.h \
    ../src/shops.h \
    ../src/steamscanner.h \
    ../src/themedicon.h \
    ../src/theme.h \
    ../src/translator.h

SOURCES += \
    omalaunch_tests.cpp \
    ../src/backend.cpp \
    ../src/battlenet.cpp \
    ../src/battlenetart.cpp \
    ../src/battlenetinstall.cpp \
    ../src/configeditor.cpp \
    ../src/coverfetcher.cpp \
    ../src/gamemodel.cpp \
    ../src/gamepadmap.cpp \
    ../src/gamepadservice.cpp \
    ../src/shortcut.cpp \
    ../src/gamepad.cpp \
    ../src/gamesconfig.cpp \
    ../src/heroic.cpp \
    ../src/launchwatch.cpp \
    ../src/hyprland.cpp \
    ../src/logging.cpp \
    ../src/notifier.cpp \
    ../src/osd.cpp \
    ../src/playhistory.cpp \
    ../src/processes.cpp \
    ../src/shops.cpp \
    ../src/steamscanner.cpp \
    ../src/themedicon.cpp \
    ../src/theme.cpp \
    ../src/translator.cpp
