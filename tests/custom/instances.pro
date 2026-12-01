QT = core testlib
CONFIG += console c++17 testcase
CONFIG -= app_bundle debug_and_release
TEMPLATE = app
TARGET = instances-test
SOURCES += instances.cpp ../../app/gui/instancelauncher.cpp
HEADERS += ../../app/gui/instancelauncher.h
INCLUDEPATH += ../../app
