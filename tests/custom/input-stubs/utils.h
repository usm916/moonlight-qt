#pragma once
/** @brief Model the desktop environment without inspecting or changing the real window manager. */
namespace WMUtils {
inline bool isRunningDesktopEnvironment()
{
    return true;
}
}
