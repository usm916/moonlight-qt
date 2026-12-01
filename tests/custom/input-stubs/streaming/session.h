#pragma once
#include "streaming/input/input.h"
#include <utility>
/** @brief Link unrelated hotkey branches without a stream or decoder. */
namespace Overlay {
enum OverlayType
{
    OverlayDebug
};
class OverlayManager
{
public:
    void setOverlayState(OverlayType, bool)
    {
        qFatal("Unexpected overlay action");
    }
    bool isOverlayEnabled(OverlayType)
    {
        qFatal("Unexpected overlay action");
        return false;
    }
};
}
/** @brief Reject session actions; cursor hotkeys must operate entirely locally. */
class Session
{
public:
    inline static Session* s_ActiveSession = nullptr;
    static Session* get()
    {
        qFatal("Unexpected streaming session access");
        return nullptr;
    }
    void toggleFullscreen()
    {
        qFatal("Unexpected full-screen action");
    }
    void notifyMouseEmulationMode(bool)
    {
        qFatal("Unexpected gamepad action");
    }
    Overlay::OverlayManager& getOverlayManager()
    {
        qFatal("Unexpected overlay action");
        static Overlay::OverlayManager unused;
        return unused;
    }
    void setShouldExit(bool)
    {
        qFatal("Unexpected session exit");
    }
};
