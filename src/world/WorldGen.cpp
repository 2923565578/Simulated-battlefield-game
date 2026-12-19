#include "world/WorldGen.h"

#include "world/Block.h"
#include "world/World.h"

#include <algorithm>
#include <cmath>

namespace {

// 核心：哈希函数，把坐标和种子搅成看起来随机的整数
inline std::uint32_t hashU(std::uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

// 核心：按坐标和种子得到 0~1 的随机小数
inline float hash01(int x, int z, std::uint32_t seed) {
    const std::uint32_t h = hashU(static_cast<std::uint32_t>(x) * 0x27d4eb2dU ^
                                  static_cast<std::uint32_t>(z) * 0x165667b1U ^ seed);
    return static_cast<float>(h & 0xFFFFFFU) / 16777215.0f;
}

// 核心：线性插值，t 从 0 到 1 时 a 平滑过渡到 b
inline float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

// 核心：值噪声——在格子四个角取随机值，按位置平滑插值
float valueNoise(float x, float z, std::uint32_t seed) {
    const int xi = static_cast<int>(std::floor(x));
    const int zi = static_cast<int>(std::floor(z));
    const float fx = x - static_cast<float>(xi); // 格子内横向位置 0~1
    const float fz = z - static_cast<float>(zi); // 格子内纵向位置 0~1
    const float u = fx * fx * (3.0f - 2.0f * fx); // 平滑曲线
    const float v = fz * fz * (3.0f - 2.0f * fz);

    const float a = hash01(xi, zi, seed);     // 四个角随机值
    const float b = hash01(xi + 1, zi, seed);
    const float c = hash01(xi, zi + 1, seed);
    const float d = hash01(xi + 1, zi + 1, seed);

    return lerp(lerp(a, b, u), lerp(c, d, u), v); // 两次插值得到该点噪声
}

// 核心：分形噪声——把不同频率的噪声叠加起来，得到自然起伏的地形
float fbm(float x, float z, int octaves, std::uint32_t seed) {
    float sum = 0.0f;      // 累加结果
    float amplitude = 1.0f; // 每层权重
    float frequency = 1.0f; // 每层频率
    float total = 0.0f;

    for (int i = 0; i < octaves; ++i) {
        sum += valueNoise(x * frequency, z * frequency, seed + static_cast<std::uint32_t>(i) * 1013U) * amplitude;
        total += amplitude;
        amplitude *= 0.5f;  // 权重减半
        frequency *= 2.0f;  // 频率加倍
    }

    return sum / total; // 归一化到 0~1
}

// 核心：算某个 XZ 位置的地表高度，中间高、四周低成一座岛
int terrainHeight(int x, int z, std::uint32_t seed) {
    const float nx = (static_cast<float>(x) + 0.5f) / static_cast<float>(WORLD_W) * 2.0f - 1.0f;
    const float nz = (static_cast<float>(z) + 0.5f) / static_cast<float>(WORLD_D) * 2.0f - 1.0f;
    const float distance = std::sqrt(nx * nx + nz * nz); // 到世界中心的距离

    // 岛形遮罩：中心是 1，海边是 0
    float mask = 1.0f - std::clamp((distance - 0.42f) / 0.68f, 0.0f, 1.0f);
    mask = mask * mask * (3.0f - 2.0f * mask); // 平滑过渡

    const float base = fbm(static_cast<float>(x) * 0.018f, static_cast<float>(z) * 0.018f, 4, seed);       // 大起伏
    const float detail = fbm(static_cast<float>(x) * 0.075f, static_cast<float>(z) * 0.075f, 2, seed + 77U); // 小细节

    const float height = static_cast<float>(SEA_LEVEL - 3) +
                         mask * (7.0f + (base - 0.47f) * 38.0f + (detail - 0.5f) * 5.0f);

    return static_cast<int>(std::floor(height));
}

// 核心：在指定位置种一棵树（树干 + 顶部树叶团）
void plantTree(World& world, int x, int y, int z, std::uint32_t seed) {
    const int trunkHeight = 4 + (hash01(x, z, seed + 401U) < 0.45f ? 1 : 0) +
                            (hash01(x, z, seed + 402U) < 0.15f ? 1 : 0); // 树干高度随机
    const int top = y + trunkHeight;

    if (top + 2 >= CHUNK_H) return; // 长到顶就不种

    for (int i = 1; i <= trunkHeight; ++i) { // 竖直放树干
        world.setBlockNoDirty(x, y + i, z, static_cast<std::uint8_t>(BlockId::Wood));
    }

    for (int dy = -1; dy <= 2; ++dy) { // 树冠三层
        for (int dz = -2; dz <= 2; ++dz) {
            for (int dx = -2; dx <= 2; ++dx) {
                if (dx * dx + dz * dz > 6.2f) continue; // 超出圆范围
                if (dy == 2 && (std::abs(dx) > 1 || std::abs(dz) > 1)) continue; // 顶层收窄
                if (dx == 0 && dz == 0 && dy <= 1) continue; // 树干位置不放树叶

                const int leafY = top + dy;
                if (leafY < 0 || leafY >= CHUNK_H) continue;
                if (world.getBlock(x + dx, leafY, z + dz) != 0) continue; // 已有方块不盖

                world.setBlockNoDirty(x + dx, leafY, z + dz,
                                      static_cast<std::uint8_t>(BlockId::Leaves));
            }
        }
    }
}

} // namespace

namespace worldgen {

// 核心：逐格算高度，从底往上填石头/泥土/草地，低处填沙子，水面下灌水
void generateTerrain(World& world, std::uint32_t seed) {
    for (int cz = 0; cz < WORLD_CZ; ++cz) {
        for (int cx = 0; cx < WORLD_CX; ++cx) {
            Chunk* chunk = world.chunkAt(cx, cz);
            if (!chunk) continue;

            for (int lz = 0; lz < CHUNK_D; ++lz) {
                for (int lx = 0; lx < CHUNK_W; ++lx) {
                    const int wx = cx * CHUNK_W + lx;
                    const int wz = cz * CHUNK_D + lz;
                    const int height = std::clamp(terrainHeight(wx, wz, seed), 1, CHUNK_H - 8);

                    for (int y = 0; y <= height; ++y) {
                        std::uint8_t id = static_cast<std::uint8_t>(BlockId::Stone); // 默认石头

                        if (y == height) { // 最表层
                            if (height <= SEA_LEVEL + 1) {
                                id = static_cast<std::uint8_t>(BlockId::Sand); // 低处沙
                            } else {
                                id = static_cast<std::uint8_t>(BlockId::Grass); // 高处草
                            }
                        } else if (y > height - 4) { // 表层下面 3 层
                            if (height <= SEA_LEVEL + 1) {
                                id = static_cast<std::uint8_t>(BlockId::Sand);
                            } else {
                                id = static_cast<std::uint8_t>(BlockId::Dirt); // 泥土
                            }
                        }

                        if (y == 0) id = static_cast<std::uint8_t>(BlockId::Stone); // 最底层石头
                        chunk->set(lx, y, lz, id);
                    }

                    for (int y = height + 1; y <= SEA_LEVEL; ++y) { // 地表到海平面之间灌水
                        chunk->set(lx, y, lz, static_cast<std::uint8_t>(BlockId::Water));
                    }
                }
            }
        }
    }
}

// 核心：在草地上按概率随机撒树
void decorate(World& world, std::uint32_t seed) {
    for (int z = 2; z < WORLD_D - 2; z += 4) {
        for (int x = 2; x < WORLD_W - 2; x += 4) {
            if (hash01(x, z, seed + 501U) > 0.075f) continue; // 大部分位置不种树

            const int jitterX = static_cast<int>(hash01(x, z, seed + 502U) * 3.0f) - 1; // 位置抖动
            const int jitterZ = static_cast<int>(hash01(x, z, seed + 503U) * 3.0f) - 1;
            const int tx = std::clamp(x + jitterX, 1, WORLD_W - 2);
            const int tz = std::clamp(z + jitterZ, 1, WORLD_D - 2);

            const int surface = world.surfaceHeight(tx, tz);
            if (surface <= SEA_LEVEL + 1 || surface >= 46) continue; // 太低太高不种
            if (world.getBlock(tx, surface, tz) != static_cast<std::uint8_t>(BlockId::Grass)) continue; // 只在草地种

            plantTree(world, tx, surface, tz, seed);
        }
    }
}

} // namespace worldgen
