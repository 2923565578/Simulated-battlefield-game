#include "engine/TextureAtlas.h"

#include <glad/glad.h>

#include "world/Block.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace {

constexpr int TEX_SIZE = 16; // 每张小贴图是 16×16 像素

// 核心：一个哈希函数，把整数搅成看起来随机的数（用来生成噪声颜色）
inline std::uint32_t hashU(std::uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

// 核心：根据坐标和种子，得到一个 0~1 之间的随机小数
inline float hash01(int x, int y, int seed) {
    const std::uint32_t h = hashU(static_cast<std::uint32_t>(x) +
                                  hashU(static_cast<std::uint32_t>(y) * 0x9e3779b9U +
                                        static_cast<std::uint32_t>(seed)));
    return static_cast<float>(h & 0xFFFFFFU) / 16777215.0f;
}

// 核心：把一个 RGBA 颜色写入图集指定层、指定位置的像素
inline void putPixel(std::vector<unsigned char>& data, int layer, int x, int y,
                     float r, float g, float b, float a = 1.0f) {
    const std::size_t index = (static_cast<std::size_t>(layer) * TEX_SIZE * TEX_SIZE +
                               static_cast<std::size_t>(y) * TEX_SIZE + x) * 4; // 算出该像素在数组里的位置
    data[index + 0] = static_cast<unsigned char>(std::clamp(r, 0.0f, 1.0f) * 255.0f); // 红
    data[index + 1] = static_cast<unsigned char>(std::clamp(g, 0.0f, 1.0f) * 255.0f); // 绿
    data[index + 2] = static_cast<unsigned char>(std::clamp(b, 0.0f, 1.0f) * 255.0f); // 蓝
    data[index + 3] = static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f); // 透明度
}

// 核心：生成草地方块顶面贴图（绿色带随机深浅）
void generateGrassTop(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, 11) - 0.5f) * 0.16f; // 随机明暗
            float r = 0.32f + n;
            float g = 0.56f + n * 1.4f;
            float b = 0.21f + n * 0.6f;
            if (hash01(x, y, 12) < 0.07f) { // 少量深一点的草点
                r *= 0.82f;
                g *= 0.85f;
                b *= 0.82f;
            }
            putPixel(data, layer, x, y, r, g, b);
        }
    }
}

// 核心：生成草地方块侧面贴图（上面一条草绿，下面是泥土棕）
void generateGrassSide(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            int edge = 11 + (hash01(x, 0, 21) < 0.55f ? 0 : 1); // 草边高低随机
            if (hash01(x, 0, 22) < 0.22f) edge += 1;

            if (y >= edge) { // 下边：泥土色
                float n = (hash01(x, y, 23) - 0.5f) * 0.15f;
                putPixel(data, layer, x, y, 0.30f + n, 0.52f + n * 1.3f, 0.19f + n * 0.5f);
            } else { // 上边：草绿色
                float n = (hash01(x, y, 24) - 0.5f) * 0.14f;
                putPixel(data, layer, x, y, 0.46f + n, 0.33f + n, 0.22f + n * 0.8f);
            }
        }
    }
}

// 核心：通用噪声贴图（给基础颜色加随机深浅），泥土、沙地等都用它
void generateNoise(std::vector<unsigned char>& data, int layer, float r, float g, float b,
                   float amplitude, int seed) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, seed) - 0.5f) * amplitude; // 随机明暗幅度
            putPixel(data, layer, x, y, r + n, g + n, b + n);
        }
    }
}

// 核心：生成石头贴图（灰白，少量深色斑点）
void generateStone(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, 31) - 0.5f) * 0.14f;
            float v = 0.52f + n;
            if (hash01(x, y, 32) < 0.06f) v *= 0.78f; // 少量斑点压暗
            putPixel(data, layer, x, y, v, v, v + 0.02f);
        }
    }
}

// 核心：生成木头侧面贴图（竖直木纹条纹）
void generateLogSide(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float stripe = (x % 4 == 0) ? 0.78f : 1.0f; // 每 4 列一条竖纹
            float n = (hash01(x, y, 41) - 0.5f) * 0.08f;
            putPixel(data, layer, x, y,
                     0.42f * stripe + n,
                     0.30f * stripe + n,
                     0.18f * stripe + n * 0.7f);
        }
    }
}

// 核心：生成木头顶面贴图（中心往外的年轮圆环）
void generateLogTop(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            const float dx = static_cast<float>(x) - 7.5f; // 到中心的横向距离
            const float dy = static_cast<float>(y) - 7.5f;
            const float d = std::sqrt(dx * dx + dy * dy); // 到中心的半径
            const float n = (hash01(x, y, 51) - 0.5f) * 0.06f;
            if (d > 6.6f) { // 外圈：树皮色
                putPixel(data, layer, x, y, 0.38f + n, 0.27f + n, 0.16f + n * 0.7f);
            } else { // 内圈：年轮环
                const float ring = 0.5f + 0.5f * std::sin(d * 2.3f);
                putPixel(data, layer, x, y,
                         0.36f + 0.20f * ring + n,
                         0.25f + 0.16f * ring + n,
                         0.14f + 0.11f * ring + n * 0.7f);
            }
        }
    }
}

// 核心：生成树叶贴图（深绿带斑点）
void generateLeaves(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, 61) - 0.5f) * 0.20f;
            float r = 0.19f + n * 0.7f;
            float g = 0.43f + n * 1.3f;
            float b = 0.15f + n * 0.5f;
            if (hash01(x, y, 62) < 0.12f) { // 少量暗叶
                r *= 0.72f;
                g *= 0.72f;
                b *= 0.72f;
            }
            putPixel(data, layer, x, y, r, g, b);
        }
    }
}

// 核心：生成水面贴图（蓝色带波浪明暗）
void generateWater(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            const float wave = 0.035f * std::sin(y * 0.9f + x * 0.45f); // 正弦波浪
            const float n = (hash01(x, y, 71) - 0.5f) * 0.04f;
            putPixel(data, layer, x, y, 0.10f + wave, 0.33f + wave, 0.58f + wave + n);
        }
    }
}

// 核心：生成木板贴图（横向木纹拼缝）
void generatePlanks(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float shade = 1.0f;
            if (y % 5 == 0) shade *= 0.72f; // 每 5 行一条板缝
            const int seam = (y / 5) * 5 + 3;
            if (x == seam % TEX_SIZE) shade *= 0.76f;
            const float n = (hash01(x, y, 81) - 0.5f) * 0.06f;
            putPixel(data, layer, x, y,
                     0.62f * shade + n,
                     0.46f * shade + n,
                     0.28f * shade + n * 0.8f);
        }
    }
}

// 核心：生成鹅卵石贴图（分成小方格，格子间有缝隙）
void generateCobble(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            const int cellX = x / 4; // 4×4 一个石子
            const int cellY = y / 4;
            const float v = 0.42f + hash01(cellX, cellY, 91) * 0.22f;
            float shade = 1.0f;
            if (x % 4 == 0 || y % 4 == 0) shade = 0.68f; // 缝隙压暗
            const float n = (hash01(x, y, 92) - 0.5f) * 0.08f;
            putPixel(data, layer, x, y, v * shade + n, v * shade + n, (v + 0.02f) * shade + n);
        }
    }
}

// 核心：生成玻璃贴图（浅蓝、边缘亮、带高光）
void generateGlass(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            const float n = (hash01(x, y, 101) - 0.5f) * 0.04f;
            float r = 0.70f + n;
            float g = 0.84f + n;
            float b = 0.92f + n;
            if (x == 0 || y == 0 || x == TEX_SIZE - 1 || y == TEX_SIZE - 1) { // 边框亮
                r = 0.92f;
                g = 0.97f;
                b = 1.0f;
            } else if ((x + y) % 16 < 2) { // 一道高光
                r += 0.12f;
                g += 0.10f;
                b += 0.06f;
            }
            putPixel(data, layer, x, y, r, g, b);
        }
    }
}

// 核心：通用毛发贴图（加一条一条竖向纹理）
void generateFur(std::vector<unsigned char>& data, int layer, float r, float g, float b, float amplitude, int seed) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, seed) - 0.5f) * amplitude;
            float streak = (hash01(x / 2, y, seed + 1) - 0.5f) * amplitude * 0.55f; // 毛流
            putPixel(data, layer, x, y, r + n + streak, g + n + streak, b + n + streak);
        }
    }
}

// 核心：通用布料贴图（棋盘式明暗交错，像织布）
void generateCloth(std::vector<unsigned char>& data, int layer, float r, float g, float b, int seed) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, seed) - 0.5f) * 0.09f;
            float weave = ((x + y) % 2 == 0) ? 0.02f : -0.02f; // 交错织纹
            putPixel(data, layer, x, y, r + n + weave, g + n + weave, b + n + weave);
        }
    }
}

// 核心：生成骨头贴图（偏白的浅色）
void generateBone(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, 141) - 0.5f) * 0.08f;
            float v = 0.88f + n;
            putPixel(data, layer, x, y, v, v * 0.98f, v * 0.90f);
        }
    }
}

// 核心：生成肉贴图（红粉色带白色脂肪块）
void generateMeat(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, 151) - 0.5f) * 0.14f;
            float fat = hash01(x / 3, y / 3, 152) < 0.30f ? 0.22f : 0.0f; // 脂肪点
            putPixel(data, layer, x, y, 0.62f + n + fat, 0.24f + n * 0.7f + fat * 0.9f, 0.22f + n * 0.6f + fat * 0.8f);
        }
    }
}

// 核心：生成农田贴图（泥土带一条条垄沟）
void generateFarmland(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            const bool furrow = (y % 4 == 0); // 垄沟行
            const float n = (hash01(x, y, 161) - 0.5f) * 0.12f;
            const float v = furrow ? 0.30f : 0.44f;
            putPixel(data, layer, x, y, v + n, v * 0.72f + n, v * 0.48f + n * 0.8f);
        }
    }
}

} // namespace

// 核心：为每种方块/角色生成对应贴图，再整体打包成 GPU 纹理数组
bool BlockAtlas::create() {
    const int layers = static_cast<int>(Tex::Count); // 贴图层数 = 贴图种类数
    std::vector<unsigned char> data(static_cast<std::size_t>(TEX_SIZE) * TEX_SIZE * layers * 4, 0); // 整张图集像素数组

    generateGrassTop(data, static_cast<int>(Tex::GrassTop));
    generateGrassSide(data, static_cast<int>(Tex::GrassSide));
    generateNoise(data, static_cast<int>(Tex::Dirt), 0.46f, 0.33f, 0.22f, 0.14f, 25);
    generateStone(data, static_cast<int>(Tex::Stone));
    generateNoise(data, static_cast<int>(Tex::Sand), 0.85f, 0.79f, 0.55f, 0.10f, 35);
    generateLogSide(data, static_cast<int>(Tex::LogSide));
    generateLogTop(data, static_cast<int>(Tex::LogTop));
    generateLeaves(data, static_cast<int>(Tex::Leaves));
    generateWater(data, static_cast<int>(Tex::Water));
    generatePlanks(data, static_cast<int>(Tex::Planks));
    generateCobble(data, static_cast<int>(Tex::Cobble));
    generateGlass(data, static_cast<int>(Tex::Glass));
    generateFarmland(data, static_cast<int>(Tex::Farmland));

    generateFur(data, static_cast<int>(Tex::FurBrown), 0.48f, 0.33f, 0.19f, 0.16f, 111);
    generateFur(data, static_cast<int>(Tex::FurDark), 0.22f, 0.20f, 0.19f, 0.12f, 112);
    generateFur(data, static_cast<int>(Tex::FurWhite), 0.86f, 0.85f, 0.82f, 0.08f, 113);
    generateCloth(data, static_cast<int>(Tex::Skin), 0.85f, 0.68f, 0.51f, 121);
    generateCloth(data, static_cast<int>(Tex::Pants), 0.24f, 0.26f, 0.36f, 122);
    generateCloth(data, static_cast<int>(Tex::ShirtBlue), 0.26f, 0.42f, 0.66f, 123);
    generateCloth(data, static_cast<int>(Tex::ShirtGreen), 0.32f, 0.50f, 0.30f, 124);
    generateCloth(data, static_cast<int>(Tex::ShirtRed), 0.62f, 0.28f, 0.26f, 125);
    generateBone(data, static_cast<int>(Tex::Bone));
    generateMeat(data, static_cast<int>(Tex::Meat));

    glGenTextures(1, &m_texture); // 新建纹理
    glBindTexture(GL_TEXTURE_2D_ARRAY, m_texture); // 绑定为二维纹理数组（一层一种贴图）
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, TEX_SIZE, TEX_SIZE, layers,
                 0, GL_RGBA, GL_UNSIGNED_BYTE, data.data()); // 把图集数据上传 GPU

    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT); // 横向重复
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT); // 纵向重复
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR); // 缩小过滤
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST); // 放大过滤（保留像素风）
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, 4);
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY); // 生成多级渐远纹理

    glBindTexture(GL_TEXTURE_2D_ARRAY, 0); // 解绑
    return true;
}

void BlockAtlas::destroy() {
    if (m_texture != 0) { // 已创建才删
        glDeleteTextures(1, &m_texture);
        m_texture = 0;
    }
}

void BlockAtlas::bind(int unit) const {
    glActiveTexture(GL_TEXTURE0 + unit); // 选纹理单元
    glBindTexture(GL_TEXTURE_2D_ARRAY, m_texture); // 绑定图集
}
