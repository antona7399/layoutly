QT += core gui qml quick quickcontrols2

CONFIG += c++17 release
TARGET = layoutly-qt
TEMPLATE = app

INCLUDEPATH += core qt
LIBS += -L$$PWD/build/fcitx -llayoutly_core

HEADERS += \
    qt/backend.h \
    qt/theme.h

SOURCES += \
    qt/main.cpp \
    qt/backend.cpp \
    qt/theme.cpp

RESOURCES += qt/resources.qrc
