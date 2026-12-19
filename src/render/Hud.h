#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "engine/Shader.h"

// 一句话：界面渲染器，负责画血条/图标/文字等屏幕上的 2D 元素
class Hud {
public:
    bool init(unsigned int atlasTexture, std::string& error); // 加载着色器并接图集
    void destroy(); // 释放资源

    void begin(int width, int height); // 开始一帧，记录屏幕尺寸
    void rect(float x, float y, float width, float height, const glm::vec4& color); // 画矩形
    void icon(float x, float y, float size, int layer, const glm::vec4& tint);      // 画图集图标
    void text(float x, float y, float scale, const glm::vec4& color, const std::string& value); // 画文字
    void end(); // 把攒好的界面元素一次性画出来

    float textWidth(const std::string& value, float scale) const; // 算文字宽度

private:
    struct Vertex { // 界面顶点
        float x, y;       // 屏幕坐标
        float u, v;       // 贴图坐标
        float r, g, b, a; // 颜色
        float layer;      // 贴图层
        float useTexture; // 是否用贴图（1 是，0 纯色）
    };

    // 加一个四边形（两个三角形）
    void pushQuad(const glm::vec2& p0, const glm::vec2& p1, const glm::vec2& p2, const glm::vec2& p3,
                  const glm::vec2& uv0, const glm::vec2& uv1, const glm::vec2& uv2, const glm::vec2& uv3,
                  const glm::vec4& color, float layer, float useTexture);

    std::vector<Vertex> m_vertices; // 待画界面顶点
    Shader m_shader;                // 界面着色器
    unsigned int m_vao = 0;
    unsigned int m_vbo = 0;
    unsigned int m_atlasTexture = 0; // 图集纹理
    int m_width = 0;  // 屏幕宽
    int m_height = 0; // 屏幕高
};
