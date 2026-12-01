#pragma once

#include <string>

struct GLFWwindow;

class Window {
public:
    bool init(int width, int height, const std::string& title);
    void shutdown();

    void poll();
    bool shouldClose() const;
    void swapBuffers();

    GLFWwindow* handle() const { return m_window; }

    int width() const { return m_width; }
    int height() const { return m_height; }

    bool keyDown(int key) const;
    bool keyPressed(int key) const;
    bool mouseDown(int button) const;
    bool mousePressed(int button) const;

    float mouseDX() const { return m_dx; }
    float mouseDY() const { return m_dy; }
    float scroll() const { return m_scroll; }

    void addScroll(float delta) { m_scroll += delta; }


    void setCursorCaptured(bool captured);
    bool cursorCaptured() const { return m_captured; }

private:
    GLFWwindow* m_window = nullptr;
    int m_width = 0;
    int m_height = 0;
    bool m_captured = false;

    static constexpr int KEY_COUNT = 512;
    static constexpr int MOUSE_COUNT = 8;

    bool m_keyCur[KEY_COUNT]{};
    bool m_keyPrev[KEY_COUNT]{};
    bool m_mouseCur[MOUSE_COUNT]{};
    bool m_mousePrev[MOUSE_COUNT]{};

    double m_lastX = 0.0;
    double m_lastY = 0.0;
    float m_dx = 0.0f;
    float m_dy = 0.0f;
    float m_scroll = 0.0f;
    bool m_firstMouse = true;
};
