QT += core gui widgets

CONFIG += c++17 release
TEMPLATE = app
TARGET = AutoEdit

SOURCES += \
    main.cpp \
    backend.cpp \
    corrector.cpp

HEADERS += \
    backend.h \
    corrector.h

win32:LIBS += -luser32
macx:LIBS += -framework Carbon -framework ApplicationServices
macx:CONFIG += app_bundle
