#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "engine/Shader.h"

class EntityRenderer {
public:
    struct Vertex {
        glm::vec3 pos;
        glm::vec3 normal;
        glm::vec2 uv;
        float layer;
        glm::vec3 tint;
    };

    bool init(std::string& error);
    void shutdown();

    void begin();
    void addBox(const glm::mat4& transform, const glm::vec3& size, int layer,
                const glm::vec3& tint);
    void flush(const glm::mat4& viewProjection, const glm::vec3& cameraPos,
               const glm::vec3& sunDir, const glm::vec3& sunColor,
               const glm::vec3& ambient, const glm::vec3& fogColor,
               float fogStart, float fogEnd);

private:
    Shader m_shader;
    std::vector<Vertex> m_vertices;

    unsigned int m_vao = 0;
    unsigned int m_vbo = 0;
    std::size_t m_capacity = 0;
};
