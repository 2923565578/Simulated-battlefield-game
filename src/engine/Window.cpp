#include "engine/Window.h"

#include <glad/glad.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cstdio>

namespace {

} // namespace

// 核心：初始化 GLFW → 设置 OpenGL 版本 → 创建窗口 → 加载 OpenGL 函数
bool Window::init(int width, int height, const std::string& title) {
    if (!glfwInit()) { // 初始化 GLFW，失败就退出
        std::printf("[Window] glfwInit failed\n");
        return false;
    }

    // 下面几行：告诉 GLFW 我们要用 OpenGL 3.3 核心模式
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);              // 主版本 3
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);              // 次版本 3
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE); // 核心模式
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);     // 向前兼容
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);                  // 窗口可缩放
    glfwWindowHint(GLFW_SAMPLES, 4);                            // 4 倍抗锯齿

    m_window = glfwCreateWindow(width, height, title.c_str(), nullptr, nullptr); // 创建窗口
    if (!m_window) { // 创建失败
        std::printf("[Window] failed to create window\n");
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(m_window); // 把这个窗口设为当前绘图上下文
    glfwSwapInterval(1);               // 开启垂直同步（1 帧交换一次）
    glfwSetWindowUserPointer(m_window, this); // 把当前对象指针存进窗口，回调里好用

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { // 加载 OpenGL 函数
        std::printf("[Window] failed to load OpenGL functions\n");
        return false;
    }

    std::printf("[Window] OpenGL %s\n", glGetString(GL_VERSION)); // 打印 OpenGL 版本

    glfwGetFramebufferSize(m_window, &m_width, &m_height); // 读窗口实际宽高

    m_captured = true;
    glfwSetInputMode(m_window, GLFW_CURSOR, GLFW_CURSOR_DISABLED); // 鼠标锁定在窗口内
    m_firstMouse = true;

    glfwSetWindowUserPointer(m_window, this);
    // 滚轮回调：滚动时累加竖直滚轮量
    glfwSetScrollCallback(m_window, [](GLFWwindow* window, double, double yoffset) {
        Window* self = static_cast<Window*>(glfwGetWindowUserPointer(window));
        if (self) self->addScroll(static_cast<float>(yoffset));
    });

    return true;
}

void Window::shutdown() {
    if (m_window) {      // 窗口存在才销毁
        glfwDestroyWindow(m_window);
        m_window = nullptr;
    }
    glfwTerminate();     // 退出 GLFW
}

// 核心：把上一帧状态存成旧状态 → 轮询事件 → 读当前按键/鼠标/尺寸/鼠标位置
void Window::poll() {
    for (int i = 0; i < KEY_COUNT; ++i) m_keyPrev[i] = m_keyCur[i];   // 旧按键状态备份
    for (int i = 0; i < MOUSE_COUNT; ++i) m_mousePrev[i] = m_mouseCur[i]; // 旧鼠标键备份

    m_dx = 0.0f;   // 重置鼠标移动量
    m_dy = 0.0f;
    m_scroll = 0.0f; // 重置滚轮量

    glfwPollEvents(); // 处理系统事件（按键、鼠标、关闭等）

    for (int i = 0; i < KEY_COUNT; ++i) { // 读所有按键当前状态
        m_keyCur[i] = glfwGetKey(m_window, i) == GLFW_PRESS;
    }
    for (int i = 0; i < MOUSE_COUNT; ++i) { // 读所有鼠标键当前状态
        m_mouseCur[i] = glfwGetMouseButton(m_window, i) == GLFW_PRESS;
    }

    glfwGetFramebufferSize(m_window, &m_width, &m_height); // 刷新窗口宽高
    if (m_width <= 0) m_width = 1;   // 防止宽高为 0
    if (m_height <= 0) m_height = 1;

    double x = 0.0; // 鼠标当前位置
    double y = 0.0;
    glfwGetCursorPos(m_window, &x, &y);

    if (m_captured) { // 鼠标被锁定时才算移动量
        if (m_firstMouse) { // 第一帧先记录位置，避免开局猛甩
            m_lastX = x;
            m_lastY = y;
            m_firstMouse = false;
        }
        m_dx = static_cast<float>(x - m_lastX); // 这一帧水平移动
        m_dy = static_cast<float>(y - m_lastY); // 这一帧竖直移动
        m_lastX = x; // 记下当前位置供下一帧用
        m_lastY = y;
    } else {
        m_dx = 0.0f; // 鼠标没锁定就不算移动
        m_dy = 0.0f;
    }
}

bool Window::shouldClose() const {
    return glfwWindowShouldClose(m_window) != 0; // 窗口是否请求关闭
}

void Window::swapBuffers() {
    glfwSwapBuffers(m_window); // 交换前后缓冲，显示刚画好的画面
}

bool Window::keyDown(int key) const {
    if (key < 0 || key >= KEY_COUNT) return false; // 越界保护
    return m_keyCur[key]; // 当前是否按住
}

bool Window::keyPressed(int key) const {
    if (key < 0 || key >= KEY_COUNT) return false; // 越界保护
    return m_keyCur[key] && !m_keyPrev[key]; // 当前按下、上一帧没按 = 刚按下
}

bool Window::mouseDown(int button) const {
    if (button < 0 || button >= MOUSE_COUNT) return false; // 越界保护
    return m_mouseCur[button]; // 当前是否按住
}

bool Window::mousePressed(int button) const {
    if (button < 0 || button >= MOUSE_COUNT) return false; // 越界保护
    return m_mouseCur[button] && !m_mousePrev[button]; // 当前按下、上一帧没按 = 刚按下
}

void Window::setCursorCaptured(bool captured) {
    if (m_captured == captured) return; // 状态没变就不动
    m_captured = captured;
    // 锁定模式下隐藏并锁在窗口内，否则恢复普通光标
    glfwSetInputMode(m_window, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    m_firstMouse = true; // 重新锁定后重置鼠标基准位置
}
