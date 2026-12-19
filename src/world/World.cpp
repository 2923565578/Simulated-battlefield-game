#include "world/World.h"

#include "world/ChunkMesher.h"
#include "world/WorldGen.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

Chunk* World::chunkAt(int cx, int cz) {
    if (cx < 0 || cx >= WORLD_CX || cz < 0 || cz >= WORLD_CZ) return nullptr; // 越界保护
    return m_chunks[static_cast<std::size_t>(cz * WORLD_CX + cx)].get();
}

const Chunk* World::chunkAt(int cx, int cz) const {
    if (cx < 0 || cx >= WORLD_CX || cz < 0 || cz >= WORLD_CZ) return nullptr; // 越界保护
    return m_chunks[static_cast<std::size_t>(cz * WORLD_CX + cx)].get();
}

// 核心：建好所有空区块，再交给生成器填地形、做装饰
void World::generate(std::uint32_t seed) {
    m_seed = seed;
    m_chunks.clear();
    m_chunks.reserve(static_cast<std::size_t>(WORLD_CX * WORLD_CZ));

    for (int cz = 0; cz < WORLD_CZ; ++cz) {
        for (int cx = 0; cx < WORLD_CX; ++cx) {
            m_chunks.push_back(std::make_unique<Chunk>(cx, cz)); // 逐个创建空区块
        }
    }

    worldgen::generateTerrain(*this, seed); // 填地形
    worldgen::decorate(*this, seed);        // 种树装饰
}

// 核心：遍历所有区块，逐个重建网格，并打印耗时
void World::remeshAll() {
    const auto start = std::chrono::high_resolution_clock::now(); // 记开始时间

    std::printf("[World] meshing %d chunks...\n", WORLD_CX * WORLD_CZ);
    int done = 0;
    for (const auto& chunk : m_chunks) {
        ChunkMesher::build(*this, *chunk); // 重建该区块网格
        chunk->dirty = false;
        ++done;
        if (done % 64 == 0) {
            std::printf("[World] meshed %d/%d\n", done, WORLD_CX * WORLD_CZ);
        }
    }

    const auto end = std::chrono::high_resolution_clock::now(); // 记结束时间
    const double ms = std::chrono::duration<double, std::milli>(end - start).count();
    std::printf("[World] meshed in %.0f ms\n", ms);
}

void World::beginEditTracking() {
    m_edits.clear();
    m_trackEdits = true; // 之后的改动都记录下来
}

void World::shutdown() {
    for (const auto& chunk : m_chunks) {
        if (chunk) chunk->destroyGL(); // 逐个释放 GPU 网格
    }
    m_chunks.clear();
}

// 核心：把世界坐标换算到所属区块，取方块；越界给默认值
std::uint8_t World::getBlock(int x, int y, int z) const {
    if (y < 0) return static_cast<std::uint8_t>(BlockId::Stone); // 最底层当作石头
    if (y >= CHUNK_H) return 0;
    if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_D) return 0;

    const Chunk* chunk = chunkAt(x / CHUNK_W, z / CHUNK_D);
    if (!chunk) return 0;
    return chunk->get(x % CHUNK_W, y, z % CHUNK_D);
}

bool World::isSolidBlock(int x, int y, int z) const {
    return isSolid(static_cast<BlockId>(getBlock(x, y, z)));
}

bool World::isWaterBlock(int x, int y, int z) const {
    return isWater(static_cast<BlockId>(getBlock(x, y, z)));
}

// 核心：放方块 → 标记区块脏 → 记录改动 → 若在边缘则标记相邻区块
bool World::setBlock(int x, int y, int z, std::uint8_t id) {
    if (y < 0 || y >= CHUNK_H) return false;
    if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_D) return false;

    const int cx = x / CHUNK_W;
    const int cz = z / CHUNK_D;
    Chunk* chunk = chunkAt(cx, cz);
    if (!chunk) return false;

    const int lx = x % CHUNK_W; // 区块内局部 X
    const int lz = z % CHUNK_D; // 区块内局部 Z
    chunk->set(lx, y, lz, id);
    chunk->dirty = true; // 需要重建网格

    if (m_trackEdits) { // 记录这次改动
        m_edits.push_back(BlockEdit{x, y, z, id});
    }

    markNeighbors(cx, cz, lx, lz); // 边缘改动要影响相邻区块
    return true;
}

void World::setBlockNoDirty(int x, int y, int z, std::uint8_t id) {
    if (y < 0 || y >= CHUNK_H) return;
    if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_D) return;

    Chunk* chunk = chunkAt(x / CHUNK_W, z / CHUNK_D);
    if (!chunk) return;
    chunk->set(x % CHUNK_W, y, z % CHUNK_D, id); // 直接放，不标记脏
}

// 核心：只有改动在区块边缘时，才把相邻区块也标脏
void World::markNeighbors(int cx, int cz, int localX, int localZ) {
    if (localX != 0 && localX != CHUNK_W - 1 && localZ != 0 && localZ != CHUNK_D - 1) return; // 不在边缘就不动

    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dz == 0) continue; // 跳过自己
            Chunk* neighbor = chunkAt(cx + dx, cz + dz);
            if (neighbor) neighbor->dirty = true;
        }
    }
}

// 核心：从顶往下找第一个非空气、非水、非树叶的方块，作为地表高度
int World::surfaceHeight(int x, int z) const {
    for (int y = CHUNK_H - 1; y >= 0; --y) {
        const std::uint8_t id = getBlock(x, y, z);
        if (id != 0 && id != static_cast<std::uint8_t>(BlockId::Water) &&
            id != static_cast<std::uint8_t>(BlockId::Leaves)) {
            return y;
        }
    }
    return -1;
}

// 核心：在中心附近找一块开阔、平坦、高度合适的草地当出生点
glm::vec3 World::findSpawn() const {
    const int centerX = WORLD_W / 2;
    const int centerZ = WORLD_D / 2;

    float bestScore = -1.0e9f; // 最高分
    glm::ivec3 best(centerX, 0, centerZ);
    bool found = false;

    for (int dz = -40; dz <= 40; ++dz) {
        for (int dx = -40; dx <= 40; ++dx) {
            const int x = centerX + dx;
            const int z = centerZ + dz;
            if (x < 3 || z < 3 || x >= WORLD_W - 3 || z >= WORLD_D - 3) continue; // 靠近边缘跳过

            const int h = surfaceHeight(x, z);
            if (h <= SEA_LEVEL + 2 || h >= 46) continue; // 太低太高跳过
            if (getBlock(x, h, z) != static_cast<std::uint8_t>(BlockId::Grass)) continue; // 只要草地

            bool clear = true;
            for (int y = 1; y <= 4; ++y) { // 头顶上方要有 4 格空间
                if (getBlock(x, h + y, z) != 0) {
                    clear = false;
                    break;
                }
            }
            if (!clear) continue;

            int lowest = h;  // 周围最低高度
            int highest = h; // 周围最高高度
            for (int oz = -3; oz <= 3; ++oz) {
                for (int ox = -3; ox <= 3; ++ox) {
                    const int neighborHeight = surfaceHeight(x + ox, z + oz);
                    lowest = std::min(lowest, neighborHeight);
                    highest = std::max(highest, neighborHeight);
                }
            }

            if (highest > h + 2) continue; // 被墙围住，跳过
            if (lowest < h - 4) continue;  // 站在尖柱上，跳过

            const float distance = std::sqrt(static_cast<float>(dx * dx + dz * dz));
            const float score = static_cast<float>(h) * 1.2f - distance * 0.35f +
                                (highest == h ? 4.0f : 0.0f); // 越高、越近、越平分越高

            if (score > bestScore) {
                bestScore = score;
                best = glm::ivec3(x, h, z);
                found = true;
            }
        }
    }

    if (found) { // 找到就返回地面上方一点点的位置
        return glm::vec3(static_cast<float>(best.x) + 0.5f,
                         static_cast<float>(best.y) + 1.02f,
                         static_cast<float>(best.z) + 0.5f);
    }

    // 兜底：向外一圈圈找一块高地
    for (int radius = 0; radius < 60; radius += 2) {
        for (int dz = -radius; dz <= radius; dz += 2) {
            for (int dx = -radius; dx <= radius; dx += 2) {
                const int x = centerX + dx;
                const int z = centerZ + dz;
                const int h = surfaceHeight(x, z);
                if (h > SEA_LEVEL + 1 && h < 50) {
                    return glm::vec3(static_cast<float>(x) + 0.5f,
                                     static_cast<float>(h) + 1.02f,
                                     static_cast<float>(z) + 0.5f);
                }
            }
        }
    }

    return glm::vec3(centerX + 0.5f, 50.0f, centerZ + 0.5f); // 再不行就从高处落下
}

// 核心：把脏区块按离玩家距离排序，每帧只重建限额内最近的几个
void World::update(const glm::vec3& center, int maxRebuilds) {
    struct Dirty { // 一个待重建区块 + 到玩家距离平方
        Chunk* chunk;
        float distanceSq;
    };

    std::vector<Dirty> dirty;
    dirty.reserve(16);

    for (const auto& chunk : m_chunks) {
        if (!chunk || !chunk->dirty) continue; // 只收集脏区块
        const float cx = static_cast<float>(chunk->cx * CHUNK_W + CHUNK_W / 2);
        const float cz = static_cast<float>(chunk->cz * CHUNK_D + CHUNK_D / 2);
        const float dx = cx - center.x;
        const float dz = cz - center.z;
        dirty.push_back({chunk.get(), dx * dx + dz * dz}); // 距离平方（不用开方）
    }

    if (dirty.empty()) return;

    std::sort(dirty.begin(), dirty.end(), [](const Dirty& a, const Dirty& b) {
        return a.distanceSq < b.distanceSq; // 近的排前面
    });

    const int count = std::min(maxRebuilds, static_cast<int>(dirty.size()));
    for (int i = 0; i < count; ++i) { // 只重建最近的几个
        ChunkMesher::build(*this, *dirty[i].chunk);
        dirty[i].chunk->dirty = false;
    }
}
