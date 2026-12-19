#include "render/Renderer.h"

#include <glad/glad.h>

#include "engine/AssetPath.h"
#include "render/Frustum.h"
#include "sim/GameTime.h"
#include "world/Chunk.h"
#include "world/World.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

constexpr float kFogStart = 72.0f; // 雾开始变浓的距离
constexpr float kFogEnd = 190.0f;  // 雾完全遮住的距离

} // namespace

// 核心：加载方块/水/天空/线框四套着色器，创建图集和线框缓冲
bool Renderer::init(std::string& error) {
    const std::string assetRoot = "shaders/";

    if (!m_blockShader.load(assetPath(assetRoot + "block.vert"), assetPath(assetRoot + "block.frag"), error)) return false;
    if (!m_waterShader.load(assetPath(assetRoot + "block.vert"), assetPath(assetRoot + "water.frag"), error)) return false;
    if (!m_skyShader.load(assetPath(assetRoot + "sky.vert"), assetPath(assetRoot + "sky.frag"), error)) return false;
    if (!m_lineShader.load(assetPath(assetRoot + "line.vert"), assetPath(assetRoot + "line.frag"), error)) return false;

    if (!m_atlas.create()) { // 创建方块图集
        error = "failed to create block texture atlas";
        return false;
    }

    glGenVertexArrays(1, &m_skyVao); // 天空用一个空 VAO 画全屏三角形

    glGenVertexArrays(1, &m_lineVao); // 线框 VAO/VBO
    glGenBuffers(1, &m_lineVbo);
    glBindVertexArray(m_lineVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_lineVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 3 * 24, nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 3, nullptr);
    glBindVertexArray(0);

    return true;
}

void Renderer::shutdown() {
    m_blockShader.destroy();
    m_waterShader.destroy();
    m_skyShader.destroy();
    m_lineShader.destroy();
    m_atlas.destroy();

    if (m_skyVao != 0) glDeleteVertexArrays(1, &m_skyVao);
    if (m_lineVao != 0) glDeleteVertexArrays(1, &m_lineVao);
    if (m_lineVbo != 0) glDeleteBuffers(1, &m_lineVbo);

    m_skyVao = 0;
    m_lineVao = 0;
    m_lineVbo = 0;
}

// 核心：关闭深度测试画天空，把相机方向、太阳和颜色传给天空着色器
void Renderer::drawSky(const glm::vec3& cameraPos, const glm::vec3& forward,
                       const glm::vec3& right, const glm::vec3& up,
                       float tanHalfFov, float aspect, const GameTime& time) {
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);

    m_skyShader.use();
    m_skyShader.setVec3("uCameraPos", cameraPos);
    m_skyShader.setVec3("uForward", forward);
    m_skyShader.setVec3("uRight", right);
    m_skyShader.setVec3("uUp", up);
    m_skyShader.setVec3("uSunDir", time.sunDirection());
    m_skyShader.setVec3("uSunColor", time.sunColor());
    m_skyShader.setVec3("uZenith", time.zenithColor());
    m_skyShader.setVec3("uHorizon", time.horizonColor());
    m_skyShader.setFloat("uTanHalfFov", tanHalfFov);
    m_skyShader.setFloat("uAspect", aspect);
    m_skyShader.setFloat("uTime", m_time);

    glBindVertexArray(m_skyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3); // 一个全屏三角形
    glBindVertexArray(0);

    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

// 核心：按水/不透明取对应网格，有数据就画
void Renderer::drawChunkMesh(const Chunk& chunk, bool waterPass) {
    const ChunkMesh& mesh = waterPass ? chunk.water : chunk.opaque;
    if (mesh.indexCount == 0 || mesh.vao == 0) return;

    glBindVertexArray(mesh.vao);
    glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr);
}

// 核心：先画不透明方块（视锥剔除），再按从远到近画透明水
void Renderer::drawWorld(World& world, const glm::vec3& cameraPos,
                         const glm::mat4& viewProjection, const GameTime& time,
                         const Frustum& frustum) {
    const glm::vec3 fogColor = time.horizonColor();

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glDisable(GL_BLEND);

    // —— 不透明方块通道 ——
    m_blockShader.use();
    m_blockShader.setMat4("uViewProj", viewProjection);
    m_blockShader.setVec3("uSunDir", time.sunDirection());
    m_blockShader.setVec3("uSunColor", time.sunColor());
    m_blockShader.setVec3("uAmbient", time.ambientColor());
    m_blockShader.setVec3("uFogColor", fogColor);
    m_blockShader.setVec3("uCameraPos", cameraPos);
    m_blockShader.setFloat("uFogStart", kFogStart);
    m_blockShader.setFloat("uFogEnd", kFogEnd);

    m_atlas.bind(0);
    m_blockShader.setInt("uAtlas", 0);

    for (const auto& chunkPtr : world.chunks()) {
        if (!chunkPtr) continue;
        const Chunk& chunk = *chunkPtr;

        const glm::vec3 min(static_cast<float>(chunk.cx * CHUNK_W), 0.0f,
                            static_cast<float>(chunk.cz * CHUNK_D));
        const glm::vec3 max(min.x + CHUNK_W, static_cast<float>(CHUNK_H), min.z + CHUNK_D);
        if (!frustum.aabbVisible(min, max)) continue; // 不在视野内就跳过

        drawChunkMesh(chunk, false);
    }
    glBindVertexArray(0);

    // —— 透明水通道：按离相机距离从远到近排序再画 ——
    struct WaterChunk {
        const Chunk* chunk;
        float distanceSq;
    };

    std::vector<WaterChunk> waterChunks;
    waterChunks.reserve(64);

    for (const auto& chunkPtr : world.chunks()) {
        if (!chunkPtr || chunkPtr->water.indexCount == 0) continue;
        const Chunk& chunk = *chunkPtr;

        const glm::vec3 min(static_cast<float>(chunk.cx * CHUNK_W), 0.0f,
                            static_cast<float>(chunk.cz * CHUNK_D));
        const glm::vec3 max(min.x + CHUNK_W, static_cast<float>(CHUNK_H), min.z + CHUNK_D);
        if (!frustum.aabbVisible(min, max)) continue;

        const glm::vec3 center(min.x + CHUNK_W * 0.5f, static_cast<float>(SEA_LEVEL),
                               min.z + CHUNK_D * 0.5f);
        const glm::vec3 delta = center - cameraPos;
        waterChunks.push_back({&chunk, glm::dot(delta, delta)}); // 距离平方
    }

    std::sort(waterChunks.begin(), waterChunks.end(), [](const WaterChunk& a, const WaterChunk& b) {
        return a.distanceSq > b.distanceSq; // 远的排前面
    });

    if (!waterChunks.empty()) {
        m_waterShader.use();
        m_waterShader.setMat4("uViewProj", viewProjection);
        m_waterShader.setVec3("uSunDir", time.sunDirection());
        m_waterShader.setVec3("uSunColor", time.sunColor());
        m_waterShader.setVec3("uAmbient", time.ambientColor());
        m_waterShader.setVec3("uFogColor", fogColor);
        m_waterShader.setVec3("uCameraPos", cameraPos);
        m_waterShader.setFloat("uFogStart", kFogStart);
        m_waterShader.setFloat("uFogEnd", kFogEnd);
        m_waterShader.setFloat("uTime", m_time);

        m_atlas.bind(0);
        m_waterShader.setInt("uAtlas", 0);

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); // 半透明混合
        glDepthMask(GL_FALSE); // 水不写深度，避免挡住后面的水

        for (const WaterChunk& entry : waterChunks) {
            drawChunkMesh(*entry.chunk, true);
        }

        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    glBindVertexArray(0);
}

// 核心：画选中方块的白色线框（12 条边），用于指示指向的方块
void Renderer::drawHighlight(const glm::ivec3& block, const glm::mat4& viewProjection) {
    const float expand = 0.003f; // 线框略微放大，避免和方块面重合
    const glm::vec3 min(static_cast<float>(block.x) - expand,
                        static_cast<float>(block.y) - expand,
                        static_cast<float>(block.z) - expand);
    const glm::vec3 max(static_cast<float>(block.x + 1) + expand,
                        static_cast<float>(block.y + 1) + expand,
                        static_cast<float>(block.z + 1) + expand);

    const glm::vec3 corners[8] = { // 立方体 8 个角
        {min.x, min.y, min.z}, {max.x, min.y, min.z}, {max.x, min.y, max.z}, {min.x, min.y, max.z},
        {min.x, max.y, min.z}, {max.x, max.y, min.z}, {max.x, max.y, max.z}, {min.x, max.y, max.z},
    };

    const int edges[12][2] = { // 12 条边，每条连接两个角
        {0, 1}, {1, 2}, {2, 3}, {3, 0},
        {4, 5}, {5, 6}, {6, 7}, {7, 4},
        {0, 4}, {1, 5}, {2, 6}, {3, 7},
    };

    float vertices[24 * 3];
    int cursor = 0;
    for (const auto& edge : edges) {
        for (int k = 0; k < 2; ++k) {
            const glm::vec3& p = corners[edge[k]];
            vertices[cursor++] = p.x;
            vertices[cursor++] = p.y;
            vertices[cursor++] = p.z;
        }
    }

    m_lineShader.use();
    m_lineShader.setMat4("uViewProj", viewProjection);
    m_lineShader.setVec4("uColor", glm::vec4(1.0f, 1.0f, 1.0f, 0.75f));

    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glBindVertexArray(m_lineVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_lineVbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);
    glLineWidth(2.0f);
    glDrawArrays(GL_LINES, 0, 24); // 12 条边 × 2 点

    glLineWidth(1.0f);
    glBindVertexArray(0);
    glDisable(GL_BLEND);
}
