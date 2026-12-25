# A second build route for BSD desktops with qmake installed.
TEMPLATE = app
CONFIG += c++17
QT += widgets network sql dbus
TARGET = prettypresenter
INCLUDEPATH += src
HEADERS += src/storage.h
SOURCES += src/storage.cpp
HEADERS += src/model.h src/history.h src/encyclopedia.h src/players.h src/panel.h
SOURCES += src/history.cpp src/encyclopedia.cpp src/players.cpp src/panel.cpp
HEADERS += src/cloudprovider.h src/musicreplica.h src/cloudsync.h src/cloudcontroller.h
SOURCES += src/cloudprovider.cpp src/cloudgoogle.cpp src/cloudlogin.cpp src/musicreplica.cpp src/cloudsync.cpp src/cloudcontroller.cpp
RESOURCES += assets/resources.qrc
isEmpty(TEST_PROGRAM) {
    HEADERS += src/about.h
    SOURCES += src/main.cpp src/appearance.cpp src/about.cpp
    RESOURCES += assets/guide.qrc
} else {
    TARGET = $$TEST_PROGRAM
    SOURCES += tests/$${TEST_PROGRAM}.cpp
}
