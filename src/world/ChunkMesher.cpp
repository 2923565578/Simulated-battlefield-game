#include "world/ChunkMesher.h"

#include "world/Block.h"
#include "world/Chunk.h"
#include "world/World.h"

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

namespace {

struct Face {
    int n[3];
    int base[3];
    int u[3];
    int v[3];
    int texSlot; // 0 = top, 1 = side, 2 = bottom
};

// Corners are emitted in counter-clockwise order when viewed from outside.
const Face kFaces[6] = {
    {{1, 0, 0}, {1, 0, 1}, {0, 0, -1}, {0, 1, 0}, 1},
    {{-1, 0, 0}, {0, 0, 0}, {0, 0, 1}, {0, 1, 0}, 1},
    {{0, 1, 0}, {0, 1, 1}, {1, 0, 0}, {0, 0, -1}, 0},
    {{0, -1, 0}, {0, 0, 0}, {1, 0, 0}, {0, 0, 1}, 2},
    {{0, 0, 1}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}, 1},
    {{0, 0, -1}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, 1},
};

const glm::vec2 kUVs[4] = {
    {0.0f, 0.0f},
    {1.0f, 0.0f},
    {1.0f, 1.0f},
    {0.0f, 1.0f},
};

float vertexAO(bool side1, bool side2, bool corner) {
    if (side1 && side2) return 0.45f;
    const int level = 3 - (static_cast<int>(side1) + static_cast<int>(side2) + static_cast<int>(corner));
    return 0.45f + 0.55f * (static_cast<float>(level) / 3.0f);
}

int textureLayer(BlockId id, int slot) {
    const BlockDef& def = blockDef(id);
    if (slot == 0) return def.texTop;
    if (slot == 2) return def.texBottom;
    return def.texSide;
}

void emitFace(std::vector<BlockVertex>& vertices, std::vector<std::uint32_t>& indices,
              int wx, int wy, int wz, const Face& face, int layer, const float ao[4]) {
    const std::uint32_t start = static_cast<std::uint32_t>(vertices.size());
    const glm::vec3 normal(static_cast<float>(face.n[0]), static_cast<float>(face.n[1]),
                           static_cast<float>(face.n[2]));

    for (int k = 0; k < 4; ++k) {
        const int su = (k == 1 || k == 2) ? 1 : 0;
        const int sv = (k >= 2) ? 1 : 0;

        BlockVertex vertex;
        vertex.pos = glm::vec3(static_cast<float>(wx + face.base[0] + su * face.u[0] + sv * face.v[0]),
                               static_cast<float>(wy + face.base[1] + su * face.u[1] + sv * face.v[1]),
                               static_cast<float>(wz + face.base[2] + su * face.u[2] + sv * face.v[2]));
        vertex.uv = kUVs[k];
        vertex.layer = static_cast<float>(layer);
        vertex.ao = ao[k];
        vertex.normal = normal;
        vertices.push_back(vertex);
    }

    if (ao[0] + ao[2] > ao[1] + ao[3]) {
        indices.push_back(start + 0);
        indices.push_back(start + 1);
        indices.push_back(start + 2);
        indices.push_back(start + 0);
        indices.push_back(start + 2);
        indices.push_back(start + 3);
    } else {
        indices.push_back(start + 1);
        indices.push_back(start + 2);
        indices.push_back(start + 3);
        indices.push_back(start + 1);
        indices.push_back(start + 3);
        indices.push_back(start + 0);
    }
}

} // namespace

namespace ChunkMesher {

void build(World& world, Chunk& chunk) {
    std::vector<BlockVertex> opaqueVertices;
    std::vector<BlockVertex> waterVertices;
    std::vector<std::uint32_t> opaqueIndices;
    std::vector<std::uint32_t> waterIndices;

    opaqueVertices.reserve(4096);
    waterVertices.reserve(1024);
    opaqueIndices.reserve(6144);
    waterIndices.reserve(1536);

    const int baseX = chunk.cx * CHUNK_W;
    const int baseZ = chunk.cz * CHUNK_D;
    const int maxY = (chunk.maxY > 0) ? chunk.maxY : 0;

    for (int y = 0; y <= maxY; ++y) {
        for (int z = 0; z < CHUNK_D; ++z) {
            for (int x = 0; x < CHUNK_W; ++x) {
                const std::uint8_t rawId = chunk.get(x, y, z);
                if (rawId == 0) continue;

                const BlockId id = static_cast<BlockId>(rawId);
                const int wx = baseX + x;
                const int wz = baseZ + z;
                const bool water = isWater(id);

                for (const Face& face : kFaces) {
                    if (water && face.n[1] < 0) continue;

                    const std::uint8_t neighborRaw = world.getBlock(wx + face.n[0], y + face.n[1], wz + face.n[2]);
                    if (water) {
                        // Water only needs a surface where it touches air.
                        if (neighborRaw != 0) continue;
                    } else {
                        if (isOpaque(static_cast<BlockId>(neighborRaw))) continue;
                    }

                    const int layer = textureLayer(id, face.texSlot);
                    float ao[4] = {1.0f, 1.0f, 1.0f, 1.0f};

                    if (!water) {
                        for (int k = 0; k < 4; ++k) {
                            const int su = (k == 1 || k == 2) ? 1 : -1;
                            const int sv = (k >= 2) ? 1 : -1;

                            const bool side1 = world.isSolidBlock(
                                wx + face.n[0] + su * face.u[0],
                                y + face.n[1] + su * face.u[1],
                                wz + face.n[2] + su * face.u[2]);
                            const bool side2 = world.isSolidBlock(
                                wx + face.n[0] + sv * face.v[0],
                                y + face.n[1] + sv * face.v[1],
                                wz + face.n[2] + sv * face.v[2]);
                            const bool corner = world.isSolidBlock(
                                wx + face.n[0] + su * face.u[0] + sv * face.v[0],
                                y + face.n[1] + su * face.u[1] + sv * face.v[1],
                                wz + face.n[2] + su * face.u[2] + sv * face.v[2]);
                            ao[k] = vertexAO(side1, side2, corner);
                        }
                    }

                    if (water) {
                        emitFace(waterVertices, waterIndices, wx, y, wz, face, layer, ao);
                    } else {
                        emitFace(opaqueVertices, opaqueIndices, wx, y, wz, face, layer, ao);
                    }
                }
            }
        }
    }

    chunk.upload(chunk.opaque, opaqueVertices, opaqueIndices);
    chunk.upload(chunk.water, waterVertices, waterIndices);
}

} // namespace ChunkMesher
