#include "world/VillageGen.h"

#include "world/Block.h"
#include "world/World.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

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

void put(World& world, int x, int y, int z, BlockId id) {
    world.setBlockNoDirty(x, y, z, static_cast<std::uint8_t>(id));
}

void buildHouse(World& world, int hx, int hz, int base, int towardX, int towardZ) {
    const int half = 3;

    for (int dz = -half; dz <= half; ++dz) {
        for (int dx = -half; dx <= half; ++dx) {
            const int x = hx + dx;
            const int z = hz + dz;
            const bool edgeX = (std::abs(dx) == half);
            const bool edgeZ = (std::abs(dz) == half);

            // Floor.
            put(world, x, base, z, BlockId::Planks);

            // Clear interior.
            for (int y = base + 1; y <= base + 7; ++y) put(world, x, y, z, BlockId::Air);

            if (!edgeX && !edgeZ) continue;

            const bool corner = edgeX && edgeZ;
            for (int y = base + 1; y <= base + 3; ++y) {
                put(world, x, y, z, corner ? BlockId::Wood : BlockId::Planks);
            }
        }
    }

    // Door opening on the side of the house facing the plaza.
    int doorX = hx;
    int doorZ = hz;
    int dirX = 0;
    int dirZ = 0;
    if (std::abs(towardX) >= std::abs(towardZ)) {
        dirX = towardX > 0 ? 1 : -1;
        doorX = hx + dirX * half;
        for (int dz = -1; dz <= 1; ++dz) {
            put(world, doorX, base + 1, hz + dz, BlockId::Air);
            put(world, doorX, base + 2, hz + dz, BlockId::Air);
        }
    } else {
        dirZ = towardZ > 0 ? 1 : -1;
        doorZ = hz + dirZ * half;
        for (int dx = -1; dx <= 1; ++dx) {
            put(world, hx + dx, base + 1, doorZ, BlockId::Air);
            put(world, hx + dx, base + 2, doorZ, BlockId::Air);
        }
    }

    // Windows on the walls beside the door.
    for (int y = base + 2; y <= base + 2; ++y) {
        put(world, hx - half, y, hz, BlockId::Glass);
        put(world, hx + half, y, hz, BlockId::Glass);
        put(world, hx, y, hz - half, BlockId::Glass);
        put(world, hx, y, hz + half, BlockId::Glass);
    }

    // Roof.
    for (int dz = -half; dz <= half; ++dz) {
        for (int dx = -half; dx <= half; ++dx) {
            put(world, hx + dx, base + 4, hz + dz, BlockId::Planks);
        }
    }
    for (int dz = -half + 1; dz <= half - 1; ++dz) {
        for (int dx = -half + 1; dx <= half - 1; ++dx) {
            put(world, hx + dx, base + 5, hz + dz, BlockId::Cobble);
        }
    }
}

void flattenArea(World& world, int cx, int cz, int radius, int base) {
    const int outer = radius + 10;
    const int span = outer * 2 + 1;
    std::vector<int> original(static_cast<std::size_t>(span) * span, base);

    for (int dz = -outer; dz <= outer; ++dz) {
        for (int dx = -outer; dx <= outer; ++dx) {
            const int h = world.surfaceHeight(cx + dx, cz + dz);
            original[static_cast<std::size_t>((dz + outer) * span + (dx + outer))] =
                (h > 0) ? h : base;
        }
    }

    const int flatRadius = radius - 6;

    for (int dz = -outer; dz <= outer; ++dz) {
        for (int dx = -outer; dx <= outer; ++dx) {
            const float distance = std::sqrt(static_cast<float>(dx * dx + dz * dz));
            if (distance > static_cast<float>(outer)) continue;

            int target = base;
            if (distance > static_cast<float>(flatRadius)) {
                float t = std::clamp((distance - static_cast<float>(flatRadius)) /
                                         (static_cast<float>(outer - flatRadius)),
                                     0.0f, 1.0f);
                t = t * t * (3.0f - 2.0f * t);

                const int terrain = original[static_cast<std::size_t>((dz + outer) * span +
                                                                     (dx + outer))];
                target = static_cast<int>(std::lround(
                    static_cast<float>(base) + static_cast<float>(terrain - base) * t));
            }

            target = std::max(target, SEA_LEVEL + 1);

            const int x = cx + dx;
            const int z = cz + dz;
            if (x < 1 || z < 1 || x >= WORLD_W - 1 || z >= WORLD_D - 1) continue;

            for (int y = 1; y <= target; ++y) {
                const BlockId id = (y == target) ? BlockId::Grass
                                  : (y >= target - 3) ? BlockId::Dirt
                                                      : BlockId::Stone;
                if (world.getBlock(x, y, z) != static_cast<std::uint8_t>(id)) {
                    put(world, x, y, z, id);
                }
            }

            for (int y = target + 1; y <= target + 12; ++y) {
                if (world.getBlock(x, y, z) != 0) put(world, x, y, z, BlockId::Air);
            }
        }
    }
}

void layPath(World& world, int cx, int cz, int base, int halfLength) {
    for (int dz = -halfLength; dz <= halfLength; ++dz) {
        for (int dx = -2; dx <= 2; ++dx) {
            const int x = cx + dx;
            const int z = cz + dz;
            if (world.getBlock(x, base, z) == static_cast<std::uint8_t>(BlockId::Grass)) {
                put(world, x, base, z, BlockId::Cobble);
            }
        }
    }
    for (int dx = -halfLength; dx <= halfLength; ++dx) {
        for (int dz = -2; dz <= 2; ++dz) {
            const int x = cx + dx;
            const int z = cz + dz;
            if (world.getBlock(x, base, z) == static_cast<std::uint8_t>(BlockId::Grass)) {
                put(world, x, base, z, BlockId::Cobble);
            }
        }
    }
}

void buildFarm(World& world, int fx, int fz, int base, VillageLayout& layout) {
    for (int dz = -2; dz <= 2; ++dz) {
        for (int dx = -4; dx <= 4; ++dx) {
            const int x = fx + dx;
            const int z = fz + dz;

            if (dz == 0) {
                put(world, x, base, z, BlockId::Water);
                continue;
            }

            // Planks border around the plot.
            if (std::abs(dx) == 4 || std::abs(dz) == 2) {
                put(world, x, base, z, BlockId::Wood);
                put(world, x, base + 1, z, BlockId::Air);
                continue;
            }

            put(world, x, base, z, BlockId::Farmland);
            put(world, x, base + 1, z, BlockId::Air);
            layout.farms.push_back(glm::ivec3(x, base, z));
        }
    }
}

void buildWell(World& world, int cx, int cz, int base) {
    for (int dz = -2; dz <= 2; ++dz) {
        for (int dx = -2; dx <= 2; ++dx) {
            const bool rim = (std::abs(dx) == 2 || std::abs(dz) == 2);
            put(world, cx + dx, base, cz + dz, rim ? BlockId::Cobble : BlockId::Water);
            for (int y = base + 1; y <= base + 5; ++y) {
                put(world, cx + dx, y, cz + dz, BlockId::Air);
            }
            if (rim) put(world, cx + dx, base + 1, cz + dz, BlockId::Cobble);
        }
    }

    // Four posts holding a small wooden roof.
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sz = -1; sz <= 1; sz += 2) {
            for (int y = base + 1; y <= base + 3; ++y) {
                put(world, cx + sx * 2, y, cz + sz * 2, BlockId::Wood);
            }
        }
    }

    for (int dz = -2; dz <= 2; ++dz) {
        for (int dx = -2; dx <= 2; ++dx) {
            put(world, cx + dx, base + 4, cz + dz, BlockId::Planks);
        }
    }
}

void plantTree(World& world, int x, int y, int z, std::uint32_t seed) {
    const int trunkHeight = 4 + (hash01(x, z, seed + 401U) < 0.45f ? 1 : 0) +
                            (hash01(x, z, seed + 402U) < 0.15f ? 1 : 0);
    const int top = y + trunkHeight;
    if (top + 2 >= CHUNK_H) return;

    for (int i = 1; i <= trunkHeight; ++i) {
        put(world, x, y + i, z, BlockId::Wood);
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

                put(world, x + dx, leafY, z + dz, BlockId::Leaves);
            }
        }
    }
}

int scoreSite(const World& world, int x, int z) {
    int lowest = 999;
    int highest = -999;
    for (int dz = -22; dz <= 22; dz += 4) {
        for (int dx = -22; dx <= 22; dx += 4) {
            const int h = world.surfaceHeight(x + dx, z + dz);
            if (h < 0) return -1;
            lowest = std::min(lowest, h);
            highest = std::max(highest, h);
        }
    }
    if (lowest <= SEA_LEVEL + 2) return -1;
    return highest - lowest;
}

} // namespace

namespace village {

VillageLayout build(World& world, std::uint32_t seed) {
    VillageLayout layout;

    // Find a reasonably flat, dry patch near the middle of the island.
    const int midX = WORLD_W / 2;
    const int midZ = WORLD_D / 2;

    int bestX = midX;
    int bestZ = midZ;
    int bestScore = 1 << 30;

    for (int radius = 0; radius <= 56; radius += 8) {
        for (int dz = -radius; dz <= radius; dz += 8) {
            for (int dx = -radius; dx <= radius; dx += 8) {
                if (radius > 0 && std::abs(dx) < radius && std::abs(dz) < radius) continue;

                const int x = midX + dx;
                const int z = midZ + dz;
                if (x < 30 || z < 30 || x >= WORLD_W - 30 || z >= WORLD_D - 30) continue;

                const int score = scoreSite(world, x, z);
                if (score < 0) continue;

                const int distancePenalty = (std::abs(dx) + std::abs(dz)) / 4;
                if (score + distancePenalty < bestScore) {
                    bestScore = score + distancePenalty;
                    bestX = x;
                    bestZ = z;
                }
            }
        }
    }

    const int base = world.surfaceHeight(bestX, bestZ);
    if (base <= SEA_LEVEL + 2) {
        std::printf("[Village] no suitable site found\n");
        return layout;
    }

    std::printf("[Village] site at %d,%d (ground %d, roughness %d)\n", bestX, bestZ, base, bestScore);

    const int cx = bestX;
    const int cz = bestZ;

    flattenArea(world, cx, cz, 25, base);

    // Roads.
    layPath(world, cx, cz, base, 22);

    // Well in the plaza.
    buildWell(world, cx, cz, base);

    // Four houses facing the plaza.
    const int housePositions[4][2] = {
        {-13, -13},
        {13, -13},
        {-13, 13},
        {13, 13},
    };

    for (const auto& pos : housePositions) {
        const int hx = cx + pos[0];
        const int hz = cz + pos[1];
        buildHouse(world, hx, hz, base, cx - hx, cz - hz);

        const int dirX = (cx - hx);
        const int dirZ = (cz - hz);
        glm::vec3 doorPos;
        if (std::abs(dirX) >= std::abs(dirZ)) {
            const int sx = hx + (dirX > 0 ? 1 : -1) * 4;
            doorPos = glm::vec3(static_cast<float>(sx) + 0.5f, static_cast<float>(base + 1),
                                static_cast<float>(hz) + 0.5f);
        } else {
            const int sz = hz + (dirZ > 0 ? 1 : -1) * 4;
            doorPos = glm::vec3(static_cast<float>(hx) + 0.5f, static_cast<float>(base + 1),
                                static_cast<float>(sz) + 0.5f);
        }
        layout.houses.push_back(doorPos);
    }

    // Farms on the east and west edge of the plaza.
    buildFarm(world, cx - 14, cz - 6, base, layout);
    buildFarm(world, cx - 14, cz + 6, base, layout);
    buildFarm(world, cx + 14, cz - 6, base, layout);
    buildFarm(world, cx + 14, cz + 6, base, layout);

    // Building plots for the villagers' builder.
    const int sitePositions[4][2] = {
        {-6, -18},
        {6, -18},
        {-6, 18},
        {6, 18},
    };
    for (const auto& pos : sitePositions) {
        const int sx = cx + pos[0];
        const int sz = cz + pos[1];
        for (int dz = -3; dz <= 3; ++dz) {
            for (int dx = -3; dx <= 3; ++dx) {
                put(world, sx + dx, base, sz + dz, BlockId::Cobble);
                for (int y = base + 1; y <= base + 8; ++y) {
                    put(world, sx + dx, y, sz + dz, BlockId::Air);
                }
            }
        }
        layout.buildSites.push_back(glm::ivec3(sx, base, sz));
    }

    // Plant a ring of trees so lumberjacks always have work.
    int planted = 0;
    for (int attempt = 0; attempt < 600 && planted < 46; ++attempt) {
        const float angle = hash01(attempt, 1, seed + 7001U) * 2.0f * 3.14159265f;
        const float radius = 30.0f + hash01(attempt, 2, seed + 7002U) * 26.0f;
        const int x = cx + static_cast<int>(std::cos(angle) * radius);
        const int z = cz + static_cast<int>(std::sin(angle) * radius);
        if (x < 2 || z < 2 || x >= WORLD_W - 2 || z >= WORLD_D - 2) continue;

        const int h = world.surfaceHeight(x, z);
        if (h <= SEA_LEVEL + 1 || h >= CHUNK_H - 14) continue;
        if (world.getBlock(x, h, z) != static_cast<std::uint8_t>(BlockId::Grass)) continue;

        bool tooClose = false;
        for (const glm::ivec3& tree : layout.trees) {
            if (std::abs(tree.x - x) < 5 && std::abs(tree.z - z) < 5) {
                tooClose = true;
                break;
            }
        }
        if (tooClose) continue;

        plantTree(world, x, h, z, seed);
        layout.trees.push_back(glm::ivec3(x, h, z));
        ++planted;
    }

    // Gather nearby trees so lumberjacks have something to do.
    for (int dz = -70; dz <= 70; ++dz) {
        for (int dx = -70; dx <= 70; ++dx) {
            const int x = cx + dx;
            const int z = cz + dz;
            if (x < 1 || z < 1 || x >= WORLD_W - 1 || z >= WORLD_D - 1) continue;
            if (dx * dx + dz * dz < 30 * 30) continue;

            const int h = world.surfaceHeight(x, z);
            if (h <= SEA_LEVEL + 1 || h >= CHUNK_H - 10) continue;

            if (world.getBlock(x, h, z) == static_cast<std::uint8_t>(BlockId::Wood)) {
                layout.trees.push_back(glm::ivec3(x, h, z));
            } else if (hash01(x, z, seed + 9973U) < 0.12f) {
                const int below = world.getBlock(x, h - 1, z);
                if (below == static_cast<std::uint8_t>(BlockId::Wood)) {
                    layout.trees.push_back(glm::ivec3(x, h - 1, z));
                }
            }
        }
    }

    layout.valid = true;
    layout.center = glm::vec3(static_cast<float>(cx) + 0.5f,
                              static_cast<float>(base + 1),
                              static_cast<float>(cz) + 0.5f);
    layout.groundY = base;

    std::printf("[Village] %d houses, %d farms, %d trees, %d build sites\n",
                static_cast<int>(layout.houses.size()),
                static_cast<int>(layout.farms.size()),
                static_cast<int>(layout.trees.size()),
                static_cast<int>(layout.buildSites.size()));

    return layout;
}

} // namespace village
