#pragma once

#include <string>

#include <glm/glm.hpp>

#include "engine/Shader.h"
#include "engine/TextureAtlas.h"

class World;
class Chunk;
class GameTime;
class Frustum;

// 一句话：主渲染器，负责画天空、世界方块（不透明 + 水）和方块高亮框
class Renderer {
public:
    bool init(std::string& error); // 加载各套着色器并创建图集
    void shutdown();              // 释放所有着色器和缓冲

    void drawSky(const glm::vec3& cameraPos, const glm::vec3& forward,
                 const glm::vec3& right, const glm::vec3& up,
                 float tanHalfFov, float aspect, const GameTime& time); // 画天空背景

    void drawWorld(World& world, const glm::vec3& cameraPos,
                   const glm::mat4& viewProjection, const GameTime& time,
                   const Frustum& frustum); // 画整个世界

    void drawHighlight(const glm::ivec3& block, const glm::mat4& viewProjection); // 画选中方块的线框

    void setTime(float seconds) { m_time = seconds; } // 设动画时间
    unsigned int atlasTexture() const { return m_atlas.texture(); } // 图集纹理编号

private:
    Shader m_blockShader;  // 不透明方块着色器
    Shader m_waterShader;  // 水着色器
    Shader m_skyShader;    // 天空着色器
    Shader m_lineShader;   // 线框着色器

    BlockAtlas m_atlas;    // 方块图集

    unsigned int m_skyVao = 0;  // 天空网格
    unsigned int m_lineVao = 0;  // 线框网格
    unsigned int m_lineVbo = 0;  // 线框缓冲

    float m_time = 0.0f; // 动画时间

    void drawChunkMesh(const Chunk& chunk, bool waterPass); // 画一个区块的网格
};
