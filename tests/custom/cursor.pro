QT = core gui testlib
CONFIG += console c++17 testcase
CONFIG -= app_bundle debug_and_release
TEMPLATE = app
TARGET = cursor-test
INCLUDEPATH += input-stubs ../../app ../../moonlight-common-c/moonlight-common-c/src
SOURCES += cursor.cpp ../../app/streaming/input/input.cpp ../../app/streaming/input/keyboard.cpp
win32 {
    INCLUDEPATH += ../../libs/windows/include/x64/SDL2
    LIBS += -L$$PWD/../../libs/windows/lib/x64 -lSDL2
    DEFINES += SDL_MAIN_HANDLED
}
macx {
    INCLUDEPATH += ../../libs/mac/include ../../libs/mac/include/SDL2
    LIBS += -L$$PWD/../../libs/mac/lib -lSDL2
    DEFINES += SDL_MAIN_HANDLED
}
unix:!macx {
    CONFIG += link_pkgconfig
    PKGCONFIG += sdl2
}
