#include "engine/Window.h"

#include <glad/glad.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cstdio>

namespace {

} // namespace

bool Window::init(int width, int height, const std::string& title) {
    if (!glfwInit()) {
        std::printf("[Window] glfwInit failed\n");
        return false;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
    glfwWindowHint(GLFW_SAMPLES, 4);

    m_window = glfwCreateWindow(width, height, title.c_str(), nullptr, nullptr);
    if (!m_window) {
        std::printf("[Window] failed to create window\n");
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(m_window);
    glfwSwapInterval(1);
    glfwSetWindowUserPointer(m_window, this);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::printf("[Window] failed to load OpenGL functions\n");
        return false;
    }

    std::printf("[Window] OpenGL %s\n", glGetString(GL_VERSION));

    glfwGetFramebufferSize(m_window, &m_width, &m_height);

    m_captured = true;
    glfwSetInputMode(m_window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    m_firstMouse = true;

    glfwSetWindowUserPointer(m_window, this);
    glfwSetScrollCallback(m_window, [](GLFWwindow* window, double, double yoffset) {
        Window* self = static_cast<Window*>(glfwGetWindowUserPointer(window));
        if (self) self->addScroll(static_cast<float>(yoffset));
    });

    return true;
}

void Window::shutdown() {
    if (m_window) {
        glfwDestroyWindow(m_window);
        m_window = nullptr;
    }
    glfwTerminate();
}

void Window::poll() {
    for (int i = 0; i < KEY_COUNT; ++i) m_keyPrev[i] = m_keyCur[i];
    for (int i = 0; i < MOUSE_COUNT; ++i) m_mousePrev[i] = m_mouseCur[i];

    m_dx = 0.0f;
    m_dy = 0.0f;
    m_scroll = 0.0f;

    glfwPollEvents();

    for (int i = 0; i < KEY_COUNT; ++i) {
        m_keyCur[i] = glfwGetKey(m_window, i) == GLFW_PRESS;
    }
    for (int i = 0; i < MOUSE_COUNT; ++i) {
        m_mouseCur[i] = glfwGetMouseButton(m_window, i) == GLFW_PRESS;
    }

    glfwGetFramebufferSize(m_window, &m_width, &m_height);
    if (m_width <= 0) m_width = 1;
    if (m_height <= 0) m_height = 1;

    double x = 0.0;
    double y = 0.0;
    glfwGetCursorPos(m_window, &x, &y);

    if (m_captured) {
        if (m_firstMouse) {
            m_lastX = x;
            m_lastY = y;
            m_firstMouse = false;
        }
        m_dx = static_cast<float>(x - m_lastX);
        m_dy = static_cast<float>(y - m_lastY);
        m_lastX = x;
        m_lastY = y;
    } else {
        m_dx = 0.0f;
        m_dy = 0.0f;
    }
}

bool Window::shouldClose() const {
    return glfwWindowShouldClose(m_window) != 0;
}

void Window::swapBuffers() {
    glfwSwapBuffers(m_window);
}

bool Window::keyDown(int key) const {
    if (key < 0 || key >= KEY_COUNT) return false;
    return m_keyCur[key];
}

bool Window::keyPressed(int key) const {
    if (key < 0 || key >= KEY_COUNT) return false;
    return m_keyCur[key] && !m_keyPrev[key];
}

bool Window::mouseDown(int button) const {
    if (button < 0 || button >= MOUSE_COUNT) return false;
    return m_mouseCur[button];
}

bool Window::mousePressed(int button) const {
    if (button < 0 || button >= MOUSE_COUNT) return false;
    return m_mouseCur[button] && !m_mousePrev[button];
}

void Window::setCursorCaptured(bool captured) {
    if (m_captured == captured) return;
    m_captured = captured;
    glfwSetInputMode(m_window, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    m_firstMouse = true;
}
