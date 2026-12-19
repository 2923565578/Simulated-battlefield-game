#include "render/Hud.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "engine/AssetPath.h"

#define STB_EASY_FONT_IMPLEMENTATION
#include <stb_easy_font.h>

#include <cstddef>
#include <cstring>

namespace {

constexpr int kStride = 10 * static_cast<int>(sizeof(float)); // 一个界面顶点 10 个浮点

} // namespace

// 核心：加载界面着色器，记录图集，创建 VAO/VBO 和顶点字段
bool Hud::init(unsigned int atlasTexture, std::string& error) {
    if (!m_shader.load(assetPath("shaders/ui.vert"), assetPath("shaders/ui.frag"), error)) return false;

    m_atlasTexture = atlasTexture;

    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, 4096 * kStride, nullptr, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, kStride, reinterpret_cast<void*>(offsetof(Hud::Vertex, x))); // 坐标
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, kStride, reinterpret_cast<void*>(offsetof(Hud::Vertex, u))); // 贴图坐标
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, kStride, reinterpret_cast<void*>(offsetof(Hud::Vertex, r))); // 颜色 RGBA
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, kStride, reinterpret_cast<void*>(offsetof(Hud::Vertex, layer))); // 贴图层
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, kStride, reinterpret_cast<void*>(offsetof(Hud::Vertex, useTexture))); // 是否用贴图

    glBindVertexArray(0);
    return true;
}

void Hud::destroy() {
    if (m_vao != 0) glDeleteVertexArrays(1, &m_vao);
    if (m_vbo != 0) glDeleteBuffers(1, &m_vbo);
    m_vao = 0;
    m_vbo = 0;
    m_shader.destroy();
}

void Hud::begin(int width, int height) {
    m_width = width;
    m_height = height;
    m_vertices.clear();
    m_vertices.reserve(4096);
}

// 核心：把一个四边形（两个三角形）的 6 个顶点加入列表
void Hud::pushQuad(const glm::vec2& p0, const glm::vec2& p1, const glm::vec2& p2, const glm::vec2& p3,
                   const glm::vec2& uv0, const glm::vec2& uv1, const glm::vec2& uv2, const glm::vec2& uv3,
                   const glm::vec4& color, float layer, float useTexture) {
    const glm::vec2 positions[4] = {p0, p1, p2, p3};
    const glm::vec2 uvs[4] = {uv0, uv1, uv2, uv3};
    const int order[6] = {0, 1, 2, 0, 2, 3}; // 两个三角形

    for (int index : order) {
        Vertex vertex;
        vertex.x = positions[index].x;
        vertex.y = positions[index].y;
        vertex.u = uvs[index].x;
        vertex.v = uvs[index].y;
        vertex.r = color.r;
        vertex.g = color.g;
        vertex.b = color.b;
        vertex.a = color.a;
        vertex.layer = layer;
        vertex.useTexture = useTexture;
        m_vertices.push_back(vertex);
    }
}

// 核心：画一个纯色矩形（不用贴图）
void Hud::rect(float x, float y, float width, float height, const glm::vec4& color) {
    const glm::vec2 zero(0.0f);
    pushQuad({x, y}, {x + width, y}, {x + width, y + height}, {x, y + height},
             zero, zero, zero, zero, color, 0.0f, 0.0f);
}

// 核心：画一个图集图标（用贴图）
void Hud::icon(float x, float y, float size, int layer, const glm::vec4& tint) {
    pushQuad({x, y}, {x + size, y}, {x + size, y + size}, {x, y + size},
             {0.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 0.0f}, {0.0f, 0.0f},
             tint, static_cast<float>(layer), 1.0f);
}

// 核心：用 stb_easy_font 把文字拆成小方块，加入界面顶点
void Hud::text(float x, float y, float scale, const glm::vec4& color, const std::string& value) {
    if (value.empty()) return;

    static char buffer[1 << 18];
    static char textBuffer[4096];

    const std::size_t length = value.size() < sizeof(textBuffer) - 1 ? value.size() : sizeof(textBuffer) - 1;
    std::memcpy(textBuffer, value.data(), length);
    textBuffer[length] = '\0';

    unsigned char bakedColor[4] = {255, 255, 255, 255};
    const int quads = stb_easy_font_print(x, y, textBuffer, bakedColor, buffer, sizeof(buffer)); // 排文字
    if (quads <= 0) return;

    const glm::vec2 zero(0.0f);
    const int order[6] = {0, 1, 2, 0, 2, 3};

    for (int quad = 0; quad < quads; ++quad) { // 每个字符一个小方块
        const char* source = buffer + static_cast<std::size_t>(quad) * 64;
        glm::vec2 points[4];

        for (int k = 0; k < 4; ++k) {
            const float* position = reinterpret_cast<const float*>(source + k * 16);
            points[k].x = x + (position[0] - x) * scale; // 按缩放放大
            points[k].y = y + (position[1] - y) * scale;
        }

        for (int index : order) {
            Vertex vertex;
            vertex.x = points[index].x;
            vertex.y = points[index].y;
            vertex.u = zero.x;
            vertex.v = zero.y;
            vertex.r = color.r;
            vertex.g = color.g;
            vertex.b = color.b;
            vertex.a = color.a;
            vertex.layer = 0.0f;
            vertex.useTexture = 0.0f;
            m_vertices.push_back(vertex);
        }
    }
}

// 核心：算一段文字在当前缩放下的像素宽度
float Hud::textWidth(const std::string& value, float scale) const {
    if (value.empty()) return 0.0f;
    char buffer[4096];
    const std::size_t length = value.size() < sizeof(buffer) - 1 ? value.size() : sizeof(buffer) - 1;
    std::memcpy(buffer, value.data(), length);
    buffer[length] = '\0';
    return static_cast<float>(stb_easy_font_width(buffer)) * scale;
}

// 核心：关掉深度测试，用正交投影把界面元素一次性画到屏幕上
void Hud::end() {
    if (m_vertices.empty()) return;

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    m_shader.use();

    const glm::mat4 projection = glm::ortho(0.0f, static_cast<float>(m_width),
                                            static_cast<float>(m_height), 0.0f, -1.0f, 1.0f); // 屏幕正交投影
    m_shader.setMat4("uProjection", projection);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D_ARRAY, m_atlasTexture);
    m_shader.setInt("uAtlas", 0);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(m_vertices.size() * sizeof(Vertex)),
                 m_vertices.data(), GL_DYNAMIC_DRAW);

    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_vertices.size()));

    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}
