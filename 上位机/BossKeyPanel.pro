QT += widgets

CONFIG += c++17
CONFIG -= app_bundle

TEMPLATE = app
TARGET = BossKeyPanel
DESTDIR = ../..

RC_FILE = app.rc
RESOURCES = resources.qrc
SOURCES += main.cpp

win32 {
    LIBS += -lole32 -lshell32 -luuid -luser32 -lkernel32
}
