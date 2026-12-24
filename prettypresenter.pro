# A second build route for BSD desktops with qmake installed.
TEMPLATE = app
CONFIG += c++17
QT += widgets network sql dbus
TARGET = prettypresenter
INCLUDEPATH += src
HEADERS += src/model.h src/history.h src/encyclopedia.h src/players.h src/panel.h
SOURCES += src/history.cpp src/encyclopedia.cpp src/players.cpp src/panel.cpp
RESOURCES += assets/resources.qrc
isEmpty(TEST_PROGRAM) {
    SOURCES += src/main.cpp src/appearance.cpp
    RESOURCES += assets/guide.qrc
} else {
    TARGET = $$TEST_PROGRAM
    SOURCES += tests/$${TEST_PROGRAM}.cpp
}
