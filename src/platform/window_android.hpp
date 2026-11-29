#pragma once
// Android implementation of the vf::Window contract. The desktop build uses
// window.hpp (GLFW); including "platform/window.hpp" selects this header when
// VF_MOBILE is defined. Nothing outside this pair knows which WSI is in use.
#include <android/native_window.h>
#include <glm/glm.hpp>
#include <string>

#include "rhi/surface_provider.hpp"

struct android_app;
struct AInputEvent;

namespace vf {

// Touch buttons are exposed through the same keyPressed()/mouseDown() shape
// the game's input code already uses, so gamePollKeys() needs no Android
// branch. Values are deliberately small positive ints, away from GLFW's range.
enum class TouchButton : int {
    Use = 1,
    Jump = 2,
    Dig = 3,
    Torch = 4,
    Pause = 5,
};

class Window {
public:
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
    bool focused() const { return m_focused && !m_destroyed; }
    bool iconified() const { return !m_nativeWindow; }

    vf::SurfaceProvider surfaceProvider() const;

    // --- Android-only lifecycle / input hooks -----------------------------
    void attach(android_app* app);
    // Returns true when a lifecycle change needs the App to act between frames.
    bool surfaceLost() const { return m_surfaceLost; }
    void clearSurfaceLost() { m_surfaceLost = false; }

    // Virtual controls read by the game (left-half stick + right-half look).
    glm::vec2 stick() const { return m_stick; }
    void setButton(TouchButton b, bool down);

    // Menus take over the whole touch surface: one finger becomes an ImGui
    // mouse position, held while down. Gameplay touches stay with the stick.
    void setUiTouchMode(bool on) { m_uiTouch = on; }
    bool consumeTap(float& x, float& y, bool& down) const;

private:
    void handleAppCommand(int32_t cmd);
    int32_t handleInput(AInputEvent* event);
    void updateButtonZones(float x, float y, int32_t pointerId, bool down);
    void releasePointer(int32_t id);

    android_app* m_app = nullptr;
    ANativeWindow* m_nativeWindow = nullptr;
    int m_width = 1, m_height = 1;
    bool m_resized = false, m_destroyed = false, m_focused = true;
    bool m_mouseCaptured = false, m_surfaceLost = false;

    struct Pointer {
        int32_t id = -1;
        float x = 0.f, y = 0.f;
        float startX = 0.f, startY = 0.f;
        bool look = false;
        bool button = false;
    };
    Pointer m_stickPointer, m_lookPointer, m_buttonPointer;
    glm::vec2 m_stick { 0.f };
    mutable double m_lookDx = 0.0, m_lookDy = 0.0;
    unsigned m_buttons = 0;
    bool m_uiTouch = false;
    int32_t m_tapId = -1;
    float m_tapX = 0.f, m_tapY = 0.f;
    bool m_tapDown = false;
};

} // namespace vf
