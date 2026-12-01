#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include <glm/glm.hpp>

#include "world/Block.h"
#include "world/Chunk.h"

constexpr int WORLD_CX = 16;
constexpr int WORLD_CZ = 16;
constexpr int WORLD_W = WORLD_CX * CHUNK_W;
constexpr int WORLD_D = WORLD_CZ * CHUNK_D;
constexpr int SEA_LEVEL = 26;

// One block change made after world generation. Used by the save system so
// the world can be rebuilt from its seed plus the list of edits.
struct BlockEdit {
    int x = 0;
    int y = 0;
    int z = 0;
    std::uint8_t id = 0;
};

class World {
public:
    void generate(std::uint32_t seed);
    void remeshAll();
    void shutdown();

    Chunk* chunkAt(int cx, int cz);
    const Chunk* chunkAt(int cx, int cz) const;

    std::uint8_t getBlock(int x, int y, int z) const;
    bool isSolidBlock(int x, int y, int z) const;
    bool isWaterBlock(int x, int y, int z) const;

    bool setBlock(int x, int y, int z, std::uint8_t id);
    void setBlockNoDirty(int x, int y, int z, std::uint8_t id);

    int surfaceHeight(int x, int z) const;
    glm::vec3 findSpawn() const;

    void update(const glm::vec3& center, int maxRebuilds);

    void beginEditTracking();
    void clearEdits() { m_edits.clear(); }
    void restoreEdits(std::vector<BlockEdit> edits) {
        m_edits = std::move(edits);
        m_trackEdits = true;
    }
    const std::vector<BlockEdit>& edits() const { return m_edits; }

    std::uint32_t seed() const { return m_seed; }
    const std::vector<std::unique_ptr<Chunk>>& chunks() const { return m_chunks; }

private:
    std::vector<std::unique_ptr<Chunk>> m_chunks;
    std::vector<BlockEdit> m_edits;
    std::uint32_t m_seed = 0;
    bool m_trackEdits = false;

    void markNeighbors(int cx, int cz, int localX, int localZ);
};
