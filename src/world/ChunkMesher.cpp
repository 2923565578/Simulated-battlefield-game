#include "world/ChunkMesher.h"

#include "world/Block.h"
#include "world/Chunk.h"
#include "world/World.h"

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

namespace {

// 一个方块面的定义：法线、基准角、两个边沿方向、用顶/侧/底哪张贴图
struct Face {
    int n[3];    // 法线方向（哪个面）
    int base[3]; // 基准角坐标
    int u[3];    // 第一条边方向
    int v[3];    // 第二条边方向
    int texSlot; // 0 = 顶面，1 = 侧面，2 = 底面
};

// 六个面的定义；顶点按从外面看逆时针顺序排出
const Face kFaces[6] = {
    {{1, 0, 0}, {1, 0, 1}, {0, 0, -1}, {0, 1, 0}, 1},  // +X 面
    {{-1, 0, 0}, {0, 0, 0}, {0, 0, 1}, {0, 1, 0}, 1},  // -X 面
    {{0, 1, 0}, {0, 1, 1}, {1, 0, 0}, {0, 0, -1}, 0},  // +Y 顶面
    {{0, -1, 0}, {0, 0, 0}, {1, 0, 0}, {0, 0, 1}, 2},  // -Y 底面
    {{0, 0, 1}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}, 1},   // +Z 面
    {{0, 0, -1}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, 1}, // -Z 面
};

// 四个角对应的贴图坐标（左上、右上、右下、左下）
const glm::vec2 kUVs[4] = {
    {0.0f, 0.0f},
    {1.0f, 0.0f},
    {1.0f, 1.0f},
    {0.0f, 1.0f},
};

// 核心：根据周围是否有实心块，算这个角的 AO 明暗（周围越满越暗）
float vertexAO(bool side1, bool side2, bool corner) {
    if (side1 && side2) return 0.45f; // 两边都被挡住，最暗
    const int level = 3 - (static_cast<int>(side1) + static_cast<int>(side2) + static_cast<int>(corner));
    return 0.45f + 0.55f * (static_cast<float>(level) / 3.0f);
}

// 核心：按面的槽位（顶/侧/底）选出该方块用的贴图层
int textureLayer(BlockId id, int slot) {
    const BlockDef& def = blockDef(id);
    if (slot == 0) return def.texTop;
    if (slot == 2) return def.texBottom;
    return def.texSide;
}

// 核心：把一个面的四个顶点加进顶点列表，再补两个三角形的索引
void emitFace(std::vector<BlockVertex>& vertices, std::vector<std::uint32_t>& indices,
              int wx, int wy, int wz, const Face& face, int layer, const float ao[4]) {
    const std::uint32_t start = static_cast<std::uint32_t>(vertices.size()); // 这个面第一个顶点的下标
    const glm::vec3 normal(static_cast<float>(face.n[0]), static_cast<float>(face.n[1]),
                           static_cast<float>(face.n[2]));

    for (int k = 0; k < 4; ++k) { // 四个角
        const int su = (k == 1 || k == 2) ? 1 : 0; // 沿 u 方向取 0 或 1
        const int sv = (k >= 2) ? 1 : 0;          // 沿 v 方向取 0 或 1

        BlockVertex vertex;
        vertex.pos = glm::vec3(static_cast<float>(wx + face.base[0] + su * face.u[0] + sv * face.v[0]),
                               static_cast<float>(wy + face.base[1] + su * face.u[1] + sv * face.v[1]),
                               static_cast<float>(wz + face.base[2] + su * face.u[2] + sv * face.v[2])); // 算顶点位置
        vertex.uv = kUVs[k];       // 贴图坐标
        vertex.layer = static_cast<float>(layer); // 贴图层
        vertex.ao = ao[k];         // 该角 AO
        vertex.normal = normal;     // 法线
        vertices.push_back(vertex);
    }

    // 选对角线方向：让两个三角形朝向正确，避免背面剔除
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

// 核心：遍历区块每个方块，只给"朝空气/透明块"的面建三角形，分成不透明和水两套
void build(World& world, Chunk& chunk) {
    std::vector<BlockVertex> opaqueVertices;  // 不透明顶点
    std::vector<BlockVertex> waterVertices;    // 水顶点
    std::vector<std::uint32_t> opaqueIndices;  // 不透明索引
    std::vector<std::uint32_t> waterIndices;  // 水索引

    opaqueVertices.reserve(4096); // 预分配空间，减少扩容
    waterVertices.reserve(1024);
    opaqueIndices.reserve(6144);
    waterIndices.reserve(1536);

    const int baseX = chunk.cx * CHUNK_W; // 区块世界起点 X
    const int baseZ = chunk.cz * CHUNK_D; // 区块世界起点 Z
    const int maxY = (chunk.maxY > 0) ? chunk.maxY : 0;

    for (int y = 0; y <= maxY; ++y) {
        for (int z = 0; z < CHUNK_D; ++z) {
            for (int x = 0; x < CHUNK_W; ++x) {
                const std::uint8_t rawId = chunk.get(x, y, z);
                if (rawId == 0) continue; // 空气不建面

                const BlockId id = static_cast<BlockId>(rawId);
                const int wx = baseX + x; // 世界坐标 X
                const int wz = baseZ + z; // 世界坐标 Z
                const bool water = isWater(id);

                for (const Face& face : kFaces) { // 检查六个面
                    if (water && face.n[1] < 0) continue; // 水面不画朝下的底

                    const std::uint8_t neighborRaw = world.getBlock(wx + face.n[0], y + face.n[1], wz + face.n[2]);
                    if (water) {
                        if (neighborRaw != 0) continue; // 水只在挨着空气处露表面
                    } else {
                        if (isOpaque(static_cast<BlockId>(neighborRaw))) continue; // 挨着实心块的面看不见，不画
                    }

                    const int layer = textureLayer(id, face.texSlot); // 选贴图层
                    float ao[4] = {1.0f, 1.0f, 1.0f, 1.0f};

                    if (!water) { // 实心块才算 AO
                        for (int k = 0; k < 4; ++k) {
                            const int su = (k == 1 || k == 2) ? 1 : -1;
                            const int sv = (k >= 2) ? 1 : -1;

                            const bool side1 = world.isSolidBlock( // 沿 u 方向相邻是否实心
                                wx + face.n[0] + su * face.u[0],
                                y + face.n[1] + su * face.u[1],
                                wz + face.n[2] + su * face.u[2]);
                            const bool side2 = world.isSolidBlock( // 沿 v 方向相邻是否实心
                                wx + face.n[0] + sv * face.v[0],
                                y + face.n[1] + sv * face.v[1],
                                wz + face.n[2] + sv * face.v[2]);
                            const bool corner = world.isSolidBlock( // 角上是否实心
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

    chunk.upload(chunk.opaque, opaqueVertices, opaqueIndices); // 上传不透明网格
    chunk.upload(chunk.water, waterVertices, waterIndices);     // 上传水网格
}

} // namespace ChunkMesher
