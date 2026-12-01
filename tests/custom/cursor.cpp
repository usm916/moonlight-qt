#include "streaming/input/input.h"
#include <QtTest>

/** @brief No controllers, touch, or host pointer movement are needed for cursor visibility tests. */
int SdlInputHandler::getAttachedGamepadMask()
{
    return 0;
}
void SdlInputHandler::updatePointerRegionLock() { }
bool SdlInputHandler::isMouseInVideoRegion(int, int, int, int)
{
    return false;
}
void SdlInputHandler::handleMouseMotionEvent(SDL_MouseMotionEvent*)
{
    qFatal("Unexpected pointer motion");
}
void SdlInputHandler::handleAbsoluteFingerEvent(SDL_TouchFingerEvent*)
{
    qFatal("Unexpected touch event");
}
void SdlInputHandler::handleRelativeFingerEvent(SDL_TouchFingerEvent*)
{
    qFatal("Unexpected touch event");
}

/** @brief Any host-directed keyboard/text send means that a shortcut escaped local handling. */
extern "C" int LiSendKeyboardEvent2(short, char, char, char)
{
    qFatal("Unexpected host key event");
    return -1;
}
extern "C" int LiSendUtf8TextEvent(const char*, unsigned int)
{
    qFatal("Unexpected host text event");
    return -1;
}

/** @brief Verify production cursor defaults, Ctrl+Alt+Shift+C, recapture, and fresh connections. */
class CursorTest : public QObject
{
    Q_OBJECT
private:
    SDL_Window* m_Window = nullptr; ///< Hidden dummy window; the user's desktop is never captured.

    /** @brief Send the actual cursor shortcut through the production keyboard event handler. */
    void toggleCursor(SdlInputHandler& input)
    {
        SDL_KeyboardEvent event = {};
        event.type = SDL_KEYDOWN;
        event.state = SDL_PRESSED;
        event.keysym.sym = SDLK_c;
        event.keysym.scancode = SDL_SCANCODE_C;
        event.keysym.mod = KMOD_CTRL | KMOD_ALT | KMOD_SHIFT;
        input.handleKeyEvent(&event);
    }

private slots:
    /** @brief Initialize a headless SDL video driver without changing application settings. */
    void initTestCase()
    {
        SDL_SetMainReady();
        SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
        SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
        QVERIFY2(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0, SDL_GetError());
    }

    /** @brief Create an isolated stream-sized window and reset global SDL cursor state. */
    void init()
    {
        m_Window = SDL_CreateWindow("Cursor test", 0, 0, 1280, 720, SDL_WINDOW_HIDDEN);
        QVERIFY2(m_Window, SDL_GetError());
        SDL_ShowCursor(SDL_ENABLE);
    }

    /** @brief Release capture and restore SDL state between test cases. */
    void cleanup()
    {
        SDL_SetRelativeMouseMode(SDL_FALSE);
        SDL_ShowCursor(SDL_ENABLE);
        SDL_DestroyWindow(m_Window);
        m_Window = nullptr;
    }

    /** @brief Shut down the isolated SDL instance. */
    void cleanupTestCase()
    {
        SDL_Quit();
    }

    /** @brief Cover both desktop and gaming preferences. */
    void initialVisibility_data()
    {
        QTest::addColumn<bool>("absoluteMouseMode");
        QTest::addColumn<int>("expected");
        QTest::newRow("remote-desktop") << true << int(SDL_ENABLE);
        QTest::newRow("games") << false << int(SDL_DISABLE);
    }

    /** @brief Capture uses the preference-selected visibility instead of previous global state. */
    void initialVisibility()
    {
        QFETCH(bool, absoluteMouseMode);
        QFETCH(int, expected);
        StreamingPreferences prefs;
        prefs.absoluteMouseMode = absoluteMouseMode;
        SdlInputHandler input(prefs, 1280, 720);
        input.setWindow(m_Window);
        SDL_ShowCursor(expected == SDL_ENABLE ? SDL_DISABLE : SDL_ENABLE);
        input.setCaptureActive(true);
        if (!absoluteMouseMode && SDL_GetRelativeMouseMode()) {
            // SDL hides the effective cursor in relative mode independently of ShowCursor's requested state.
            QVERIFY(input.isCaptureActive());
        }
        else {
            QCOMPARE(SDL_ShowCursor(SDL_QUERY), expected);
        }
        input.setCaptureActive(false);
        QCOMPARE(SDL_ShowCursor(SDL_QUERY), int(SDL_ENABLE));
    }

    /** @brief The shortcut hides/shows the cursor and preserves its chosen state on recapture. */
    void desktopShortcutAndRecapture()
    {
        StreamingPreferences prefs;
        prefs.absoluteMouseMode = true;
        SdlInputHandler input(prefs, 1280, 720);
        input.setWindow(m_Window);
        input.setCaptureActive(true);
        QCOMPARE(SDL_ShowCursor(SDL_QUERY), int(SDL_ENABLE));
        toggleCursor(input);
        QCOMPARE(SDL_ShowCursor(SDL_QUERY), int(SDL_DISABLE));
        input.setCaptureActive(false);
        QCOMPARE(SDL_ShowCursor(SDL_QUERY), int(SDL_ENABLE));
        input.setCaptureActive(true);
        QCOMPARE(SDL_ShowCursor(SDL_QUERY), int(SDL_DISABLE));
        toggleCursor(input);
        QCOMPARE(SDL_ShowCursor(SDL_QUERY), int(SDL_ENABLE));
        input.setCaptureActive(false);
    }

    /** @brief A new stream starts visible even if the preceding desktop stream hid its cursor. */
    void newDesktopConnectionResetsVisibility()
    {
        StreamingPreferences prefs;
        prefs.absoluteMouseMode = true;
        {
            SdlInputHandler input(prefs, 1280, 720);
            input.setWindow(m_Window);
            input.setCaptureActive(true);
            toggleCursor(input);
            QCOMPARE(SDL_ShowCursor(SDL_QUERY), int(SDL_DISABLE));
            input.setCaptureActive(false);
        }
        SdlInputHandler next(prefs, 1280, 720);
        next.setWindow(m_Window);
        next.setCaptureActive(true);
        QCOMPARE(SDL_ShowCursor(SDL_QUERY), int(SDL_ENABLE));
        next.setCaptureActive(false);
    }
};

QTEST_GUILESS_MAIN(CursorTest)
#include "cursor.moc"
