#pragma once

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

constexpr int CHUNK_W = 16;
constexpr int CHUNK_H = 64;
constexpr int CHUNK_D = 16;
constexpr int CHUNK_VOLUME = CHUNK_W * CHUNK_H * CHUNK_D;

struct BlockVertex {
    glm::vec3 pos;
    glm::vec2 uv;
    float layer;
    float ao;
    glm::vec3 normal;
};

struct ChunkMesh {
    unsigned int vao = 0;
    unsigned int vbo = 0;
    unsigned int ebo = 0;
    int indexCount = 0;
};

class Chunk {
public:
    Chunk(int cx, int cz);

    int cx = 0;
    int cz = 0;
    bool dirty = true;
    int maxY = 0;

    std::vector<std::uint8_t> blocks;

    std::uint8_t get(int x, int y, int z) const;
    void set(int x, int y, int z, std::uint8_t id);

    void upload(ChunkMesh& mesh, const std::vector<BlockVertex>& vertices,
                const std::vector<std::uint32_t>& indices);
    void destroyGL();

    ChunkMesh opaque;
    ChunkMesh water;
};
