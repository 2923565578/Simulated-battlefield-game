#pragma once

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

constexpr int CHUNK_W = 16; // 区块宽
constexpr int CHUNK_H = 64; // 区块高
constexpr int CHUNK_D = 16; // 区块深
constexpr int CHUNK_VOLUME = CHUNK_W * CHUNK_H * CHUNK_D; // 一个区块的方块总数

// 一个方块顶点的全部数据：位置、贴图坐标、贴图层、AO 明暗、法线
struct BlockVertex {
    glm::vec3 pos;     // 位置
    glm::vec2 uv;      // 贴图坐标
    float layer;       // 用图集哪一层
    float ao;          // 环境光遮蔽（角落压暗）
    glm::vec3 normal;  // 法线方向
};

// 一块可画网格：顶点数组、顶点缓冲、索引缓冲、索引数量
struct ChunkMesh {
    unsigned int vao = 0;    // 顶点数组对象
    unsigned int vbo = 0;    // 顶点缓冲
    unsigned int ebo = 0;    // 索引缓冲
    int indexCount = 0;      // 索引个数
};

// 一句话：一个区块，存它的方块数组和两套网格（不透明 + 水）
class Chunk {
public:
    Chunk(int cx, int cz); // 按区块坐标创建

    int cx = 0;      // 区块世界坐标 X
    int cz = 0;      // 区块世界坐标 Z
    bool dirty = true; // 是否需要重新生成网格
    int maxY = 0;    // 区块里最高的方块高度

    std::vector<std::uint8_t> blocks; // 区块内所有方块编号

    std::uint8_t get(int x, int y, int z) const; // 取某个方块
    void set(int x, int y, int z, std::uint8_t id); // 放某个方块

    void upload(ChunkMesh& mesh, const std::vector<BlockVertex>& vertices,
                const std::vector<std::uint32_t>& indices); // 把网格数据上传 GPU
    void destroyGL(); // 删除 GPU 上的网格

    ChunkMesh opaque; // 不透明方块网格
    ChunkMesh water;  // 水网格
};
