#pragma once

#include <string>

struct GLFWwindow; // 只先声明一下窗口类型，不引入完整头文件

// 一句话：封装游戏窗口和鼠标键盘输入，负责创建窗口、读按键、读鼠标移动
class Window {
public:
    bool init(int width, int height, const std::string& title); // 创建窗口并初始化输入
    void shutdown(); // 销毁窗口并退出 GLFW

    void poll();             // 刷新一帧的输入状态
    bool shouldClose() const; // 窗口是否被关闭
    void swapBuffers();      // 交换前后缓冲，把画面显示出来

    GLFWwindow* handle() const { return m_window; } // 返回底层窗口指针

    int width() const { return m_width; }   // 窗口宽
    int height() const { return m_height; }  // 窗口高

    bool keyDown(int key) const;     // 按键当前是否按住
    bool keyPressed(int key) const; // 按键是不是这一帧刚按下
    bool mouseDown(int button) const;     // 鼠标键当前是否按住
    bool mousePressed(int button) const;  // 鼠标键是不是这一帧刚按下

    float mouseDX() const { return m_dx; } // 鼠标这一帧的水平移动量
    float mouseDY() const { return m_dy; } // 鼠标这一帧的竖直移动量
    float scroll() const { return m_scroll; } // 这一帧的滚轮量

    void addScroll(float delta) { m_scroll += delta; } // 累加滚轮量

    void setCursorCaptured(bool captured); // 锁定/释放鼠标到窗口内
    bool cursorCaptured() const { return m_captured; } // 鼠标是否被锁定

private:
    GLFWwindow* m_window = nullptr; // 底层窗口指针
    int m_width = 0;                // 窗口宽
    int m_height = 0;               // 窗口高
    bool m_captured = false;        // 鼠标是否被锁定

    static constexpr int KEY_COUNT = 512;  // 按键数组大小
    static constexpr int MOUSE_COUNT = 8;  // 鼠标键数组大小

    bool m_keyCur[KEY_COUNT]{};    // 按键当前状态
    bool m_keyPrev[KEY_COUNT]{};   // 按键上一帧状态（用来判断"刚按下"）
    bool m_mouseCur[MOUSE_COUNT]{};  // 鼠标键当前状态
    bool m_mousePrev[MOUSE_COUNT]{}; // 鼠标键上一帧状态

    double m_lastX = 0.0; // 上一帧鼠标 X 位置
    double m_lastY = 0.0; // 上一帧鼠标 Y 位置
    float m_dx = 0.0f;    // 这一帧水平移动量
    float m_dy = 0.0f;    // 这一帧竖直移动量
    float m_scroll = 0.0f; // 这一帧滚轮量
    bool m_firstMouse = true; // 是否第一次读到鼠标（避免开局猛甩）
};
