#include "world/Chunk.h"

#include <glad/glad.h>

#include <cstddef>

namespace {

// 核心：把区块内的三维坐标换算成数组下标
inline int blockIndex(int x, int y, int z) {
    return (y * CHUNK_D + z) * CHUNK_W + x;
}

constexpr int kStride = sizeof(BlockVertex); // 一个顶点占多少字节

} // namespace

Chunk::Chunk(int chunkX, int chunkZ) : cx(chunkX), cz(chunkZ) {
    blocks.assign(CHUNK_VOLUME, 0); // 初始化整个区块为空方块
}

std::uint8_t Chunk::get(int x, int y, int z) const {
    if (x < 0 || x >= CHUNK_W || y < 0 || y >= CHUNK_H || z < 0 || z >= CHUNK_D) return 0; // 越界当空气
    return blocks[static_cast<std::size_t>(blockIndex(x, y, z))];
}

void Chunk::set(int x, int y, int z, std::uint8_t id) {
    if (x < 0 || x >= CHUNK_W || y < 0 || y >= CHUNK_H || z < 0 || z >= CHUNK_D) return; // 越界忽略
    blocks[static_cast<std::size_t>(blockIndex(x, y, z))] = id;
    if (y > maxY) maxY = y; // 更新最高方块高度
}

// 核心：把顶点和索引写进 GPU 缓冲，并告诉显卡每个数据怎么读
void Chunk::upload(ChunkMesh& mesh, const std::vector<BlockVertex>& vertices,
                   const std::vector<std::uint32_t>& indices) {
    mesh.indexCount = static_cast<int>(indices.size());
    if (indices.empty()) return; // 没三角形就不上传

    if (mesh.vao == 0) { // 缓冲还没创建过才新建
        glGenVertexArrays(1, &mesh.vao);
        glGenBuffers(1, &mesh.vbo);
        glGenBuffers(1, &mesh.ebo);
    }

    glBindVertexArray(mesh.vao);

    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(vertices.size() * sizeof(BlockVertex)),
                 vertices.data(), GL_STATIC_DRAW); // 上传顶点数据

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(indices.size() * sizeof(std::uint32_t)),
                 indices.data(), GL_STATIC_DRAW); // 上传索引数据

    // 下面按顶点结构，告诉显卡每个字段在缓冲里的位置和类型
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, kStride, reinterpret_cast<void*>(offsetof(BlockVertex, pos))); // 位置 3 个数
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, kStride, reinterpret_cast<void*>(offsetof(BlockVertex, uv)));  // 贴图坐标 2 个数
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, kStride, reinterpret_cast<void*>(offsetof(BlockVertex, layer))); // 贴图层 1 个数
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, kStride, reinterpret_cast<void*>(offsetof(BlockVertex, ao)));   // AO 1 个数
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, kStride, reinterpret_cast<void*>(offsetof(BlockVertex, normal))); // 法线 3 个数

    glBindVertexArray(0);
}

void Chunk::destroyGL() {
    // 删除不透明网格的缓冲
    if (opaque.vao != 0) glDeleteVertexArrays(1, &opaque.vao);
    if (opaque.vbo != 0) glDeleteBuffers(1, &opaque.vbo);
    if (opaque.ebo != 0) glDeleteBuffers(1, &opaque.ebo);
    // 删除水网格的缓冲
    if (water.vao != 0) glDeleteVertexArrays(1, &water.vao);
    if (water.vbo != 0) glDeleteBuffers(1, &water.vbo);
    if (water.ebo != 0) glDeleteBuffers(1, &water.ebo);

    opaque = ChunkMesh{}; // 重置为默认状态
    water = ChunkMesh{};
}
