TEMPLATE = app
TARGET = host-resolution-test
QT = core
CONFIG += console c++17
CONFIG -= app_bundle debug_and_release
INCLUDEPATH += ../../app
SOURCES += host-resolution.cpp

DESTDIR = .
