QT = core gui testlib qml quick quickcontrols2
CONFIG += console c++17 testcase
CONFIG -= app_bundle debug_and_release
TEMPLATE = app
TARGET = host-folders-test
SOURCES += hostfolders.cpp ../../app/gui/hostfoldermodel.cpp
HEADERS += ../../app/gui/hostfoldermodel.h
INCLUDEPATH += ../../app
DEFINES += MOONLIGHT_SOURCE_DIR=\\\"$$PWD/../..\\\"

RESOURCES += hostfolders.qrc
