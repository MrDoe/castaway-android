#pragma once
// Every app TU includes this one header; the mobile build substitutes the
// NativeActivity implementation without any caller knowing which WSI is used.
#ifdef VF_MOBILE
#include "platform/window_android.hpp"
#else
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <string>

#include "rhi/surface_provider.hpp"

namespace vf {

class Window {
public:
    bool init(int width, int height, const std::string& title, bool visible = true);
    void shutdown();
    void pollEvents();
    void waitEvents();

    bool shouldClose() const;
    void frameBufferSize(int& w, int& h) const;
    VkSurfaceKHR createSurface(VkInstance instance) const;

    // input helpers -------------------------------------------------
    bool keyPressed(int key) const { return glfwGetKey(m_window, key) == GLFW_PRESS; }
    bool mouseDown(int button) const { return glfwGetMouseButton(m_window, button) == GLFW_PRESS; }
    void getMouseDelta(double& dx, double& dy) const;
    glm::ivec2 framebufferSize() const;

    // Borderless-style fullscreen on the monitor the window is on, at its
    // current video mode; false returns to the previous window.
    void setFullscreen(bool on);
    bool fullscreen() const { return glfwGetWindowMonitor(m_window) != nullptr; }

    bool resized() const { return m_resized; }
    void clearResized() { m_resized = false; }

    void setMouseCaptured(bool captured);
    bool mouseCaptured() const { return m_mouseCaptured; }

    GLFWwindow* handle() const { return m_window; }
    bool focused() const { return glfwGetWindowAttrib(m_window, GLFW_FOCUSED) != 0; }
    bool iconified() const { return glfwGetWindowAttrib(m_window, GLFW_ICONIFIED) != 0; }

    // Platform-neutral descriptor for Context::init(); keeps GLFW out of the RHI.
    vf::SurfaceProvider surfaceProvider() const;

private:
    static void sFramebufferResizeCb(GLFWwindow* w, int width, int height);

    GLFWwindow* m_window = nullptr;
    bool m_resized = false;
    bool m_mouseCaptured = false;
    int m_windowX = 80, m_windowY = 80, m_windowW = 1600, m_windowH = 900;
    mutable double m_lastMouseX = 0.0, m_lastMouseY = 0.0;
};

} // namespace vf
#endif // VF_MOBILE
