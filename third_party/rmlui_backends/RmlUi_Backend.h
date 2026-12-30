#pragma once

#include <RmlUi/Core/Input.h>
#include <RmlUi/Core/RenderInterface.h>
#include <RmlUi/Core/SystemInterface.h>
#include <RmlUi/Core/Types.h>

#include <functional>

using KeyDownCallback = bool (*)(Rml::Context* context, Rml::Input::KeyIdentifier key, int key_modifier, float native_dp_ratio, bool priority);

/**
    This interface serves as a basic abstraction over the various backends included with RmlUi. It is mainly intended as an example to get something
    simple up and running, and provides just enough functionality for the included samples.

    This interface may be used directly for simple applications and testing. However, for anything more advanced we recommend to use the backend as a
    starting point and copy relevant parts into the main loop of your application. On the other hand, the underlying platform and renderer used by the
    backend are intended to be re-usable as is.
 */
namespace Backend {

// Initializes the backend, including the custom system and render interfaces, and opens a window for rendering the RmlUi context.
bool Initialize(const char* window_name, int width, int height, bool allow_resize);
// Closes the window and release all resources owned by the backend, including the system and render interfaces.
void Shutdown();

// Returns a pointer to the custom system interface which should be provided to RmlUi.
Rml::SystemInterface* GetSystemInterface();
// Returns a pointer to the custom render interface which should be provided to RmlUi.
Rml::RenderInterface* GetRenderInterface();

// Polls and processes events from the current platform, and applies any relevant events to the provided RmlUi context and the key down callback.
// @return False to indicate that the application should be closed.
bool ProcessEvents(Rml::Context* context, KeyDownCallback key_down_callback = nullptr, bool power_save = false);
// Request application closure during the next event processing call.
void RequestExit();

// Hurbex: the "interface size" setting. `scale` receives the window size in dp (pixels divided
// by Windows' scale) and returns the factor to multiply Windows' scale with (1 = as Windows
// asks). Applied at once to `context` when given, then at every resize and screen change.
void SetInterfaceScale(Rml::Context* context, std::function<float(float width_dp, float height_dp)> scale);

// Hurbex: full screen = the window covers the whole screen it is on, without the Windows title bar
// (Hurbex shows its own, ui/screens/windowbar.rml); it then follows a change of resolution or of
// screen by itself. Called again, it fits the screen again (after a game). Off = the simple
// window, with the Windows title bar, of the size given to Initialize; its "maximize" button goes
// back to full screen. `changed` is called at each change of mode, whatever asked it.
void SetFullScreen(bool full_screen);
bool IsFullScreen();
void SetOnFullScreenChanged(std::function<void(bool full_screen)> changed);
// Hurbex: the buttons of Hurbex's title bar. Close() asks the way Alt+F4 does (WM_CLOSE).
void Minimize();
void Close();

// Hurbex: asks the graphics driver for the memory it keeps in reserve (pictures freed since).
void TrimGraphicsMemory();

// Hurbex: sleep during a game. CloseGraphics() gives back everything the graphics card holds for
// Hurbex, the window's own picture included; nothing may be drawn until OpenGraphics(), which returns
// true at once when it is open already, false if Windows refuses for now (try again).
void CloseGraphics();
bool OpenGraphics();

// Prepares the render state to accept rendering commands from RmlUi, call before rendering the RmlUi context.
void BeginFrame();
// Presents the rendered frame to the screen, call after rendering the RmlUi context.
void PresentFrame();

} // namespace Backend
