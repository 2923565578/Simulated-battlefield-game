#pragma once

#include <string>

#include <glm/glm.hpp>

#include "engine/Shader.h"
#include "engine/TextureAtlas.h"

class World;
class Chunk;
class GameTime;
class Frustum;

class Renderer {
public:
    bool init(std::string& error);
    void shutdown();

    void drawSky(const glm::vec3& cameraPos, const glm::vec3& forward,
                 const glm::vec3& right, const glm::vec3& up,
                 float tanHalfFov, float aspect, const GameTime& time);

    void drawWorld(World& world, const glm::vec3& cameraPos,
                   const glm::mat4& viewProjection, const GameTime& time,
                   const Frustum& frustum);

    void drawHighlight(const glm::ivec3& block, const glm::mat4& viewProjection);

    void setTime(float seconds) { m_time = seconds; }
    unsigned int atlasTexture() const { return m_atlas.texture(); }

private:
    Shader m_blockShader;
    Shader m_waterShader;
    Shader m_skyShader;
    Shader m_lineShader;

    BlockAtlas m_atlas;

    unsigned int m_skyVao = 0;
    unsigned int m_lineVao = 0;
    unsigned int m_lineVbo = 0;

    float m_time = 0.0f;

    void drawChunkMesh(const Chunk& chunk, bool waterPass);
};
