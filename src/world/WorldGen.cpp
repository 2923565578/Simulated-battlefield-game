#include "world/WorldGen.h"

#include "world/Block.h"
#include "world/World.h"

#include <algorithm>
#include <cmath>

namespace {

inline std::uint32_t hashU(std::uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

inline float hash01(int x, int z, std::uint32_t seed) {
    const std::uint32_t h = hashU(static_cast<std::uint32_t>(x) * 0x27d4eb2dU ^
                                  static_cast<std::uint32_t>(z) * 0x165667b1U ^ seed);
    return static_cast<float>(h & 0xFFFFFFU) / 16777215.0f;
}

inline float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

float valueNoise(float x, float z, std::uint32_t seed) {
    const int xi = static_cast<int>(std::floor(x));
    const int zi = static_cast<int>(std::floor(z));
    const float fx = x - static_cast<float>(xi);
    const float fz = z - static_cast<float>(zi);
    const float u = fx * fx * (3.0f - 2.0f * fx);
    const float v = fz * fz * (3.0f - 2.0f * fz);

    const float a = hash01(xi, zi, seed);
    const float b = hash01(xi + 1, zi, seed);
    const float c = hash01(xi, zi + 1, seed);
    const float d = hash01(xi + 1, zi + 1, seed);

    return lerp(lerp(a, b, u), lerp(c, d, u), v);
}

float fbm(float x, float z, int octaves, std::uint32_t seed) {
    float sum = 0.0f;
    float amplitude = 1.0f;
    float frequency = 1.0f;
    float total = 0.0f;

    for (int i = 0; i < octaves; ++i) {
        sum += valueNoise(x * frequency, z * frequency, seed + static_cast<std::uint32_t>(i) * 1013U) * amplitude;
        total += amplitude;
        amplitude *= 0.5f;
        frequency *= 2.0f;
    }

    return sum / total;
}

int terrainHeight(int x, int z, std::uint32_t seed) {
    const float nx = (static_cast<float>(x) + 0.5f) / static_cast<float>(WORLD_W) * 2.0f - 1.0f;
    const float nz = (static_cast<float>(z) + 0.5f) / static_cast<float>(WORLD_D) * 2.0f - 1.0f;
    const float distance = std::sqrt(nx * nx + nz * nz);

    // 1 in the middle of the island, 0 at the shoreline.
    float mask = 1.0f - std::clamp((distance - 0.42f) / 0.68f, 0.0f, 1.0f);
    mask = mask * mask * (3.0f - 2.0f * mask);

    const float base = fbm(static_cast<float>(x) * 0.018f, static_cast<float>(z) * 0.018f, 4, seed);
    const float detail = fbm(static_cast<float>(x) * 0.075f, static_cast<float>(z) * 0.075f, 2, seed + 77U);

    const float height = static_cast<float>(SEA_LEVEL - 3) +
                         mask * (7.0f + (base - 0.47f) * 38.0f + (detail - 0.5f) * 5.0f);

    return static_cast<int>(std::floor(height));
}

void plantTree(World& world, int x, int y, int z, std::uint32_t seed) {
    const int trunkHeight = 4 + (hash01(x, z, seed + 401U) < 0.45f ? 1 : 0) +
                            (hash01(x, z, seed + 402U) < 0.15f ? 1 : 0);
    const int top = y + trunkHeight;

    if (top + 2 >= CHUNK_H) return;

    for (int i = 1; i <= trunkHeight; ++i) {
        world.setBlockNoDirty(x, y + i, z, static_cast<std::uint8_t>(BlockId::Wood));
    }

    for (int dy = -1; dy <= 2; ++dy) {
        for (int dz = -2; dz <= 2; ++dz) {
            for (int dx = -2; dx <= 2; ++dx) {
                if (dx * dx + dz * dz > 6.2f) continue;
                if (dy == 2 && (std::abs(dx) > 1 || std::abs(dz) > 1)) continue;
                if (dx == 0 && dz == 0 && dy <= 1) continue;

                const int leafY = top + dy;
                if (leafY < 0 || leafY >= CHUNK_H) continue;
                if (world.getBlock(x + dx, leafY, z + dz) != 0) continue;

                world.setBlockNoDirty(x + dx, leafY, z + dz,
                                      static_cast<std::uint8_t>(BlockId::Leaves));
            }
        }
    }
}

} // namespace

namespace worldgen {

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
                        std::uint8_t id = static_cast<std::uint8_t>(BlockId::Stone);

                        if (y == height) {
                            if (height <= SEA_LEVEL + 1) {
                                id = static_cast<std::uint8_t>(BlockId::Sand);
                            } else {
                                id = static_cast<std::uint8_t>(BlockId::Grass);
                            }
                        } else if (y > height - 4) {
                            if (height <= SEA_LEVEL + 1) {
                                id = static_cast<std::uint8_t>(BlockId::Sand);
                            } else {
                                id = static_cast<std::uint8_t>(BlockId::Dirt);
                            }
                        }

                        if (y == 0) id = static_cast<std::uint8_t>(BlockId::Stone);
                        chunk->set(lx, y, lz, id);
                    }

                    for (int y = height + 1; y <= SEA_LEVEL; ++y) {
                        chunk->set(lx, y, lz, static_cast<std::uint8_t>(BlockId::Water));
                    }
                }
            }
        }
    }
}

void decorate(World& world, std::uint32_t seed) {
    for (int z = 2; z < WORLD_D - 2; z += 4) {
        for (int x = 2; x < WORLD_W - 2; x += 4) {
            if (hash01(x, z, seed + 501U) > 0.075f) continue;

            const int jitterX = static_cast<int>(hash01(x, z, seed + 502U) * 3.0f) - 1;
            const int jitterZ = static_cast<int>(hash01(x, z, seed + 503U) * 3.0f) - 1;
            const int tx = std::clamp(x + jitterX, 1, WORLD_W - 2);
            const int tz = std::clamp(z + jitterZ, 1, WORLD_D - 2);

            const int surface = world.surfaceHeight(tx, tz);
            if (surface <= SEA_LEVEL + 1 || surface >= 46) continue;
            if (world.getBlock(tx, surface, tz) != static_cast<std::uint8_t>(BlockId::Grass)) continue;

            plantTree(world, tx, surface, tz, seed);
        }
    }
}

} // namespace worldgen
