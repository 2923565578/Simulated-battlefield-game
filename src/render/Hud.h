#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "engine/Shader.h"

class Hud {
public:
    bool init(unsigned int atlasTexture, std::string& error);
    void destroy();

    void begin(int width, int height);
    void rect(float x, float y, float width, float height, const glm::vec4& color);
    void icon(float x, float y, float size, int layer, const glm::vec4& tint);
    void text(float x, float y, float scale, const glm::vec4& color, const std::string& value);
    void end();

    float textWidth(const std::string& value, float scale) const;

private:
    struct Vertex {
        float x, y;
        float u, v;
        float r, g, b, a;
        float layer;
        float useTexture;
    };

    void pushQuad(const glm::vec2& p0, const glm::vec2& p1, const glm::vec2& p2, const glm::vec2& p3,
                  const glm::vec2& uv0, const glm::vec2& uv1, const glm::vec2& uv2, const glm::vec2& uv3,
                  const glm::vec4& color, float layer, float useTexture);

    std::vector<Vertex> m_vertices;
    Shader m_shader;
    unsigned int m_vao = 0;
    unsigned int m_vbo = 0;
    unsigned int m_atlasTexture = 0;
    int m_width = 0;
    int m_height = 0;
};
