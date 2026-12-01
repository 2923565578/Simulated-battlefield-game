#include "world/Chunk.h"

#include <glad/glad.h>

#include <cstddef>

namespace {

inline int blockIndex(int x, int y, int z) {
    return (y * CHUNK_D + z) * CHUNK_W + x;
}

constexpr int kStride = sizeof(BlockVertex);

} // namespace

Chunk::Chunk(int chunkX, int chunkZ) : cx(chunkX), cz(chunkZ) {
    blocks.assign(CHUNK_VOLUME, 0);
}

std::uint8_t Chunk::get(int x, int y, int z) const {
    if (x < 0 || x >= CHUNK_W || y < 0 || y >= CHUNK_H || z < 0 || z >= CHUNK_D) return 0;
    return blocks[static_cast<std::size_t>(blockIndex(x, y, z))];
}

void Chunk::set(int x, int y, int z, std::uint8_t id) {
    if (x < 0 || x >= CHUNK_W || y < 0 || y >= CHUNK_H || z < 0 || z >= CHUNK_D) return;
    blocks[static_cast<std::size_t>(blockIndex(x, y, z))] = id;
    if (y > maxY) maxY = y;
}

void Chunk::upload(ChunkMesh& mesh, const std::vector<BlockVertex>& vertices,
                   const std::vector<std::uint32_t>& indices) {
    mesh.indexCount = static_cast<int>(indices.size());
    if (indices.empty()) return;

    if (mesh.vao == 0) {
        glGenVertexArrays(1, &mesh.vao);
        glGenBuffers(1, &mesh.vbo);
        glGenBuffers(1, &mesh.ebo);
    }

    glBindVertexArray(mesh.vao);

    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(vertices.size() * sizeof(BlockVertex)),
                 vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(indices.size() * sizeof(std::uint32_t)),
                 indices.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, kStride, reinterpret_cast<void*>(offsetof(BlockVertex, pos)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, kStride, reinterpret_cast<void*>(offsetof(BlockVertex, uv)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, kStride, reinterpret_cast<void*>(offsetof(BlockVertex, layer)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, kStride, reinterpret_cast<void*>(offsetof(BlockVertex, ao)));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, kStride, reinterpret_cast<void*>(offsetof(BlockVertex, normal)));

    glBindVertexArray(0);
}

void Chunk::destroyGL() {
    if (opaque.vao != 0) glDeleteVertexArrays(1, &opaque.vao);
    if (opaque.vbo != 0) glDeleteBuffers(1, &opaque.vbo);
    if (opaque.ebo != 0) glDeleteBuffers(1, &opaque.ebo);
    if (water.vao != 0) glDeleteVertexArrays(1, &water.vao);
    if (water.vbo != 0) glDeleteBuffers(1, &water.vbo);
    if (water.ebo != 0) glDeleteBuffers(1, &water.ebo);

    opaque = ChunkMesh{};
    water = ChunkMesh{};
}
