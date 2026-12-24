TEMPLATE = app
TARGET = prettypresenterbridge
CONFIG += console c++17
CONFIG -= app_bundle
QT -= gui
QT += network
HEADERS += channel.h
SOURCES += host.cpp
