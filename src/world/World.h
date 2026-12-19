#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include <glm/glm.hpp>

#include "world/Block.h"
#include "world/Chunk.h"

constexpr int WORLD_CX = 16; // 世界横向区块数
constexpr int WORLD_CZ = 16; // 世界纵向区块数
constexpr int WORLD_W = WORLD_CX * CHUNK_W; // 世界总宽（方块）
constexpr int WORLD_D = WORLD_CZ * CHUNK_D; // 世界总深（方块）
constexpr int SEA_LEVEL = 26; // 海平面高度

// 世界生成后对单个方块的一次改动（存档时用：种子 + 改动列表就能重建世界）
struct BlockEdit {
    int x = 0;
    int y = 0;
    int z = 0;
    std::uint8_t id = 0;
};

// 一句话：管理整个世界的所有区块、随机种子、方块存取和网格重建
class World {
public:
    void generate(std::uint32_t seed); // 按种子生成整个世界
    void remeshAll();                  // 一次性给所有区块重建网格
    void shutdown();                   // 释放所有区块的 GPU 资源

    Chunk* chunkAt(int cx, int cz);           // 按区块坐标取区块（可写）
    const Chunk* chunkAt(int cx, int cz) const; // 按区块坐标取区块（只读）

    std::uint8_t getBlock(int x, int y, int z) const; // 取世界坐标方块
    bool isSolidBlock(int x, int y, int z) const;    // 该处是否实心
    bool isWaterBlock(int x, int y, int z) const;     // 该处是否水

    bool setBlock(int x, int y, int z, std::uint8_t id); // 改方块，并标记周边区块需重建
    void setBlockNoDirty(int x, int y, int z, std::uint8_t id); // 改方块但不标记重建

    int surfaceHeight(int x, int z) const; // 该处地表最高方块高度
    glm::vec3 findSpawn() const;           // 找一个合适的出生点

    void update(const glm::vec3& center, int maxRebuilds); // 分批重建离玩家近的脏区块

    void beginEditTracking(); // 开始记录方块改动
    void clearEdits() { m_edits.clear(); } // 清空改动记录
    void restoreEdits(std::vector<BlockEdit> edits) { // 恢复改动记录
        m_edits = std::move(edits);
        m_trackEdits = true;
    }
    const std::vector<BlockEdit>& edits() const { return m_edits; } // 取改动记录

    std::uint32_t seed() const { return m_seed; } // 取世界种子
    const std::vector<std::unique_ptr<Chunk>>& chunks() const { return m_chunks; } // 取所有区块

private:
    std::vector<std::unique_ptr<Chunk>> m_chunks; // 所有区块
    std::vector<BlockEdit> m_edits;              // 记录的方块改动
    std::uint32_t m_seed = 0;                    // 世界种子
    bool m_trackEdits = false;                    // 是否正在记录改动

    void markNeighbors(int cx, int cz, int localX, int localZ); // 标记相邻区块为脏
};
