#pragma once
// Android implementation of the vf::Window contract. The desktop build uses
// window.hpp (GLFW); including "platform/window.hpp" selects this header when
// VF_MOBILE is defined. Nothing outside this pair knows which WSI is in use.
#include <android/native_window.h>
#include <glm/glm.hpp>

#include <functional>
#include <string>
#include <vector>

#include "platform/touch_zones.hpp"
#include "rhi/surface_provider.hpp"

struct android_app;
struct AInputEvent;

namespace vf {

class Window {
public:
    Window() = default;
    ~Window() { shutdown(); }
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    // The activity android_main received. Set before any init().
    static void setNativeApp(android_app* app);
    // Handle the pending activity commands and input, waiting up to timeoutMs
    // for the first one (-1 = until one arrives). Android blocks its UI thread
    // until commands are taken, so long work must keep calling this.
    static void pumpApp(android_app* app, int timeoutMs);

    // Takes over the activity's events and waits for its surface. False when
    // the activity is closed first. The size and title arguments are ignored:
    // the game is always fullscreen.
    bool init(int width, int height, const std::string& title, bool visible = true);
    void shutdown();
    void pollEvents();
    void waitEvents();

    bool shouldClose() const { return m_destroyed; }
    void frameBufferSize(int& w, int& h) const;
    VkSurfaceKHR createSurface(VkInstance instance) const;

    bool keyPressed(int key) const;
    bool mouseDown(int button) const;
    void getMouseDelta(double& dx, double& dy) const;
    glm::ivec2 framebufferSize() const;

    // The game is always fullscreen on Android; these are no-ops.
    void setFullscreen(bool on) { (void)on; }
    bool fullscreen() const { return true; }

    bool resized() const { return m_resized; }
    void clearResized() { m_resized = false; }

    void setMouseCaptured(bool captured) { m_mouseCaptured = captured; }
    bool mouseCaptured() const { return m_mouseCaptured; }

    void* handle() const { return m_nativeWindow; }
    bool focused() const { return m_resumed && m_hasFocus && !m_destroyed; }
    bool iconified() const { return !m_nativeWindow; }

    vf::SurfaceProvider surfaceProvider() const;

    // --- Android-only lifecycle / input hooks -----------------------------
    // True while there is nothing to draw: no surface, or the activity paused.
    bool suspended() const { return !m_resumed || !m_nativeWindow; }
    // Runs when Android is about to take the surface away, while it is still
    // valid. Anything built on it must be gone when this returns.
    void setSurfaceReleaseHandler(std::function<void()> release)
    {
        m_releaseSurface = std::move(release);
    }

    // Virtual controls read by the game (left-half stick + right-half look).
    glm::vec2 stick() const { return m_stick; }
    void setButton(TouchButton b, bool down);

    // Menus take over the whole touch surface: one finger acts as the mouse.
    // Gameplay touches stay with the stick.
    void setUiTouchMode(bool on);
    struct UiTouch {
        float x, y;
        bool down;
    };
    // What the menu finger did since the last call, in order, so a tap that
    // starts and ends between two frames is not lost.
    std::vector<UiTouch> takeUiTouches();

private:
    void handleAppCommand(int32_t cmd);
    int32_t handleInput(AInputEvent* event);
    void releasePointer(int32_t id);
    void releaseAllPointers();

    android_app* m_app = nullptr;
    ANativeWindow* m_nativeWindow = nullptr;
    std::function<void()> m_releaseSurface;
    bool m_resized = false, m_destroyed = false;
    bool m_resumed = true, m_hasFocus = true;
    bool m_mouseCaptured = false;

    struct Pointer {
        int32_t id = -1;
        float x = 0.f, y = 0.f;
        float startX = 0.f, startY = 0.f;
    };
    Pointer m_stickPointer, m_lookPointer, m_buttonPointer;
    glm::vec2 m_stick { 0.f };
    mutable double m_lookDx = 0.0, m_lookDy = 0.0;
    unsigned m_buttons = 0;
    bool m_uiTouch = false;
    int32_t m_uiPointer = -1;
    float m_uiX = 0.f, m_uiY = 0.f;
    std::vector<UiTouch> m_uiTouches;
};

} // namespace vf
