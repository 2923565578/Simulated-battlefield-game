#include "render/EntityRenderer.h"

#include <glad/glad.h>

#include "engine/AssetPath.h"

#include <cstddef>
#include <cstdint>

namespace {

struct FaceDef {
    glm::vec3 normal;
    glm::vec3 corners[4];
};

const FaceDef kFaces[6] = {
    {{1, 0, 0},  {{0.5f, -0.5f, 0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}, {0.5f, 0.5f, 0.5f}}},
    {{-1, 0, 0}, {{-0.5f, -0.5f, -0.5f}, {-0.5f, -0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, -0.5f}}},
    {{0, 1, 0},  {{-0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f}}},
    {{0, -1, 0}, {{-0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, 0.5f}, {-0.5f, -0.5f, 0.5f}}},
    {{0, 0, 1},  {{-0.5f, -0.5f, 0.5f}, {0.5f, -0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}}},
    {{0, 0, -1}, {{0.5f, -0.5f, -0.5f}, {-0.5f, -0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}}},
};

const glm::vec2 kUVs[4] = {
    {0.0f, 0.0f},
    {1.0f, 0.0f},
    {1.0f, 1.0f},
    {0.0f, 1.0f},
};

constexpr int kStride = sizeof(EntityRenderer::Vertex);

} // namespace

bool EntityRenderer::init(std::string& error) {
    if (!m_shader.load(assetPath("shaders/entity.vert"), assetPath("shaders/entity.frag"), error)) {
        return false;
    }

    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, 512 * kStride, nullptr, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, kStride,
                          reinterpret_cast<void*>(offsetof(Vertex, pos)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, kStride,
                          reinterpret_cast<void*>(offsetof(Vertex, normal)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, kStride,
                          reinterpret_cast<void*>(offsetof(Vertex, uv)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, kStride,
                          reinterpret_cast<void*>(offsetof(Vertex, layer)));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, kStride,
                          reinterpret_cast<void*>(offsetof(Vertex, tint)));

    glBindVertexArray(0);
    m_capacity = 512;
    return true;
}

void EntityRenderer::shutdown() {
    if (m_vao != 0) glDeleteVertexArrays(1, &m_vao);
    if (m_vbo != 0) glDeleteBuffers(1, &m_vbo);
    m_vao = 0;
    m_vbo = 0;
    m_shader.destroy();
}

void EntityRenderer::begin() {
    m_vertices.clear();
}

void EntityRenderer::addBox(const glm::mat4& transform, const glm::vec3& size, int layer,
                            const glm::vec3& tint) {
    const glm::vec3 half = size * 0.5f;

    for (const FaceDef& face : kFaces) {
        const std::uint32_t start = static_cast<std::uint32_t>(m_vertices.size());
        (void)start;

        for (int k = 0; k < 4; ++k) {
            const glm::vec3 local = face.corners[k] * size;
            const glm::vec4 world = transform * glm::vec4(local, 1.0f);

            Vertex vertex;
            vertex.pos = glm::vec3(world);
            vertex.normal = glm::mat3(transform) * face.normal;
            vertex.uv = kUVs[k];
            vertex.layer = static_cast<float>(layer);
            vertex.tint = tint;
            m_vertices.push_back(vertex);
        }

        const std::uint32_t base = static_cast<std::uint32_t>(m_vertices.size()) - 4;
        m_vertices.push_back(m_vertices[base + 0]);
        m_vertices.push_back(m_vertices[base + 1]);
        m_vertices.push_back(m_vertices[base + 2]);
        m_vertices.push_back(m_vertices[base + 0]);
        m_vertices.push_back(m_vertices[base + 2]);
        m_vertices.push_back(m_vertices[base + 3]);
    }

    (void)half;
}

void EntityRenderer::flush(const glm::mat4& viewProjection, const glm::vec3& cameraPos,
                           const glm::vec3& sunDir, const glm::vec3& sunColor,
                           const glm::vec3& ambient, const glm::vec3& fogColor,
                           float fogStart, float fogEnd) {
    if (m_vertices.empty()) return;

    m_shader.use();
    m_shader.setMat4("uViewProj", viewProjection);
    m_shader.setVec3("uCameraPos", cameraPos);
    m_shader.setVec3("uSunDir", sunDir);
    m_shader.setVec3("uSunColor", sunColor);
    m_shader.setVec3("uAmbient", ambient);
    m_shader.setVec3("uFogColor", fogColor);
    m_shader.setFloat("uFogStart", fogStart);
    m_shader.setFloat("uFogEnd", fogEnd);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    const std::size_t bytes = m_vertices.size() * sizeof(Vertex);
    if (m_vertices.size() > m_capacity) {
        m_capacity = m_vertices.size() * 2;
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_capacity * sizeof(Vertex)),
                     nullptr, GL_DYNAMIC_DRAW);
    }

    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(bytes), m_vertices.data());
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_vertices.size()));

    glBindVertexArray(0);
}
