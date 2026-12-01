#pragma once
#include <QtCore>
/** @brief Isolated preferences for the real SDL input code; no application settings are read. */
struct StreamingPreferences
{
    enum CaptureSysKeysMode
    {
        CSK_OFF,
        CSK_FULLSCREEN,
        CSK_ALWAYS
    };
    bool multiController = false;
    bool gamepadMouse = false;
    bool swapMouseButtons = false;
    bool reverseScrollDirection = false;
    bool swapFaceButtons = false;
    bool absoluteMouseMode = false;
    bool absoluteTouchMode = false;
    bool backgroundGamepad = false;
    CaptureSysKeysMode captureSysKeysMode = CSK_OFF;
};
