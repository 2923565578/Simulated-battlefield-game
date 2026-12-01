#include "world/World.h"

#include "world/ChunkMesher.h"
#include "world/WorldGen.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

Chunk* World::chunkAt(int cx, int cz) {
    if (cx < 0 || cx >= WORLD_CX || cz < 0 || cz >= WORLD_CZ) return nullptr;
    return m_chunks[static_cast<std::size_t>(cz * WORLD_CX + cx)].get();
}

const Chunk* World::chunkAt(int cx, int cz) const {
    if (cx < 0 || cx >= WORLD_CX || cz < 0 || cz >= WORLD_CZ) return nullptr;
    return m_chunks[static_cast<std::size_t>(cz * WORLD_CX + cx)].get();
}

void World::generate(std::uint32_t seed) {
    m_seed = seed;
    m_chunks.clear();
    m_chunks.reserve(static_cast<std::size_t>(WORLD_CX * WORLD_CZ));

    for (int cz = 0; cz < WORLD_CZ; ++cz) {
        for (int cx = 0; cx < WORLD_CX; ++cx) {
            m_chunks.push_back(std::make_unique<Chunk>(cx, cz));
        }
    }

    worldgen::generateTerrain(*this, seed);
    worldgen::decorate(*this, seed);
}

void World::remeshAll() {
    const auto start = std::chrono::high_resolution_clock::now();

    std::printf("[World] meshing %d chunks...\n", WORLD_CX * WORLD_CZ);
    int done = 0;
    for (const auto& chunk : m_chunks) {
        ChunkMesher::build(*this, *chunk);
        chunk->dirty = false;
        ++done;
        if (done % 64 == 0) {
            std::printf("[World] meshed %d/%d\n", done, WORLD_CX * WORLD_CZ);
        }
    }

    const auto end = std::chrono::high_resolution_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(end - start).count();
    std::printf("[World] meshed in %.0f ms\n", ms);
}

void World::beginEditTracking() {
    m_edits.clear();
    m_trackEdits = true;
}

void World::shutdown() {
    for (const auto& chunk : m_chunks) {
        if (chunk) chunk->destroyGL();
    }
    m_chunks.clear();
}

std::uint8_t World::getBlock(int x, int y, int z) const {
    if (y < 0) return static_cast<std::uint8_t>(BlockId::Stone);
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

bool World::setBlock(int x, int y, int z, std::uint8_t id) {
    if (y < 0 || y >= CHUNK_H) return false;
    if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_D) return false;

    const int cx = x / CHUNK_W;
    const int cz = z / CHUNK_D;
    Chunk* chunk = chunkAt(cx, cz);
    if (!chunk) return false;

    const int lx = x % CHUNK_W;
    const int lz = z % CHUNK_D;
    chunk->set(lx, y, lz, id);
    chunk->dirty = true;

    if (m_trackEdits) {
        m_edits.push_back(BlockEdit{x, y, z, id});
    }

    markNeighbors(cx, cz, lx, lz);
    return true;
}

void World::setBlockNoDirty(int x, int y, int z, std::uint8_t id) {
    if (y < 0 || y >= CHUNK_H) return;
    if (x < 0 || z < 0 || x >= WORLD_W || z >= WORLD_D) return;

    Chunk* chunk = chunkAt(x / CHUNK_W, z / CHUNK_D);
    if (!chunk) return;
    chunk->set(x % CHUNK_W, y, z % CHUNK_D, id);
}

void World::markNeighbors(int cx, int cz, int localX, int localZ) {
    if (localX != 0 && localX != CHUNK_W - 1 && localZ != 0 && localZ != CHUNK_D - 1) return;

    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dz == 0) continue;
            Chunk* neighbor = chunkAt(cx + dx, cz + dz);
            if (neighbor) neighbor->dirty = true;
        }
    }
}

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

glm::vec3 World::findSpawn() const {
    const int centerX = WORLD_W / 2;
    const int centerZ = WORLD_D / 2;

    // Pick an open, flat-ish grass spot, preferring higher ground near the center.
    float bestScore = -1.0e9f;
    glm::ivec3 best(centerX, 0, centerZ);
    bool found = false;

    for (int dz = -40; dz <= 40; ++dz) {
        for (int dx = -40; dx <= 40; ++dx) {
            const int x = centerX + dx;
            const int z = centerZ + dz;
            if (x < 3 || z < 3 || x >= WORLD_W - 3 || z >= WORLD_D - 3) continue;

            const int h = surfaceHeight(x, z);
            if (h <= SEA_LEVEL + 2 || h >= 46) continue;
            if (getBlock(x, h, z) != static_cast<std::uint8_t>(BlockId::Grass)) continue;

            bool clear = true;
            for (int y = 1; y <= 4; ++y) {
                if (getBlock(x, h + y, z) != 0) {
                    clear = false;
                    break;
                }
            }
            if (!clear) continue;

            int lowest = h;
            int highest = h;
            for (int oz = -3; oz <= 3; ++oz) {
                for (int ox = -3; ox <= 3; ++ox) {
                    const int neighborHeight = surfaceHeight(x + ox, z + oz);
                    lowest = std::min(lowest, neighborHeight);
                    highest = std::max(highest, neighborHeight);
                }
            }

            if (highest > h + 2) continue; // surrounded by walls
            if (lowest < h - 4) continue;  // standing on a narrow spike

            const float distance = std::sqrt(static_cast<float>(dx * dx + dz * dz));
            const float score = static_cast<float>(h) * 1.2f - distance * 0.35f +
                                (highest == h ? 4.0f : 0.0f);

            if (score > bestScore) {
                bestScore = score;
                best = glm::ivec3(x, h, z);
                found = true;
            }
        }
    }

    if (found) {
        return glm::vec3(static_cast<float>(best.x) + 0.5f,
                         static_cast<float>(best.y) + 1.02f,
                         static_cast<float>(best.z) + 0.5f);
    }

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

    return glm::vec3(centerX + 0.5f, 50.0f, centerZ + 0.5f);
}

void World::update(const glm::vec3& center, int maxRebuilds) {
    struct Dirty {
        Chunk* chunk;
        float distanceSq;
    };

    std::vector<Dirty> dirty;
    dirty.reserve(16);

    for (const auto& chunk : m_chunks) {
        if (!chunk || !chunk->dirty) continue;
        const float cx = static_cast<float>(chunk->cx * CHUNK_W + CHUNK_W / 2);
        const float cz = static_cast<float>(chunk->cz * CHUNK_D + CHUNK_D / 2);
        const float dx = cx - center.x;
        const float dz = cz - center.z;
        dirty.push_back({chunk.get(), dx * dx + dz * dz});
    }

    if (dirty.empty()) return;

    std::sort(dirty.begin(), dirty.end(), [](const Dirty& a, const Dirty& b) {
        return a.distanceSq < b.distanceSq;
    });

    const int count = std::min(maxRebuilds, static_cast<int>(dirty.size()));
    for (int i = 0; i < count; ++i) {
        ChunkMesher::build(*this, *dirty[i].chunk);
        dirty[i].chunk->dirty = false;
    }
}
