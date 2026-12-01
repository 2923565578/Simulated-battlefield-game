#include "engine/TextureAtlas.h"

#include <glad/glad.h>

#include "world/Block.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace {

constexpr int TEX_SIZE = 16;

inline std::uint32_t hashU(std::uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

inline float hash01(int x, int y, int seed) {
    const std::uint32_t h = hashU(static_cast<std::uint32_t>(x) +
                                  hashU(static_cast<std::uint32_t>(y) * 0x9e3779b9U +
                                        static_cast<std::uint32_t>(seed)));
    return static_cast<float>(h & 0xFFFFFFU) / 16777215.0f;
}

inline void putPixel(std::vector<unsigned char>& data, int layer, int x, int y,
                     float r, float g, float b, float a = 1.0f) {
    const std::size_t index = (static_cast<std::size_t>(layer) * TEX_SIZE * TEX_SIZE +
                               static_cast<std::size_t>(y) * TEX_SIZE + x) * 4;
    data[index + 0] = static_cast<unsigned char>(std::clamp(r, 0.0f, 1.0f) * 255.0f);
    data[index + 1] = static_cast<unsigned char>(std::clamp(g, 0.0f, 1.0f) * 255.0f);
    data[index + 2] = static_cast<unsigned char>(std::clamp(b, 0.0f, 1.0f) * 255.0f);
    data[index + 3] = static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f);
}

void generateGrassTop(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, 11) - 0.5f) * 0.16f;
            float r = 0.32f + n;
            float g = 0.56f + n * 1.4f;
            float b = 0.21f + n * 0.6f;
            if (hash01(x, y, 12) < 0.07f) {
                r *= 0.82f;
                g *= 0.85f;
                b *= 0.82f;
            }
            putPixel(data, layer, x, y, r, g, b);
        }
    }
}

void generateGrassSide(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            int edge = 11 + (hash01(x, 0, 21) < 0.55f ? 0 : 1);
            if (hash01(x, 0, 22) < 0.22f) edge += 1;

            if (y >= edge) {
                float n = (hash01(x, y, 23) - 0.5f) * 0.15f;
                putPixel(data, layer, x, y, 0.30f + n, 0.52f + n * 1.3f, 0.19f + n * 0.5f);
            } else {
                float n = (hash01(x, y, 24) - 0.5f) * 0.14f;
                putPixel(data, layer, x, y, 0.46f + n, 0.33f + n, 0.22f + n * 0.8f);
            }
        }
    }
}

void generateNoise(std::vector<unsigned char>& data, int layer, float r, float g, float b,
                   float amplitude, int seed) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, seed) - 0.5f) * amplitude;
            putPixel(data, layer, x, y, r + n, g + n, b + n);
        }
    }
}

void generateStone(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, 31) - 0.5f) * 0.14f;
            float v = 0.52f + n;
            if (hash01(x, y, 32) < 0.06f) v *= 0.78f;
            putPixel(data, layer, x, y, v, v, v + 0.02f);
        }
    }
}

void generateLogSide(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float stripe = (x % 4 == 0) ? 0.78f : 1.0f;
            float n = (hash01(x, y, 41) - 0.5f) * 0.08f;
            putPixel(data, layer, x, y,
                     0.42f * stripe + n,
                     0.30f * stripe + n,
                     0.18f * stripe + n * 0.7f);
        }
    }
}

void generateLogTop(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            const float dx = static_cast<float>(x) - 7.5f;
            const float dy = static_cast<float>(y) - 7.5f;
            const float d = std::sqrt(dx * dx + dy * dy);
            const float n = (hash01(x, y, 51) - 0.5f) * 0.06f;
            if (d > 6.6f) {
                putPixel(data, layer, x, y, 0.38f + n, 0.27f + n, 0.16f + n * 0.7f);
            } else {
                const float ring = 0.5f + 0.5f * std::sin(d * 2.3f);
                putPixel(data, layer, x, y,
                         0.36f + 0.20f * ring + n,
                         0.25f + 0.16f * ring + n,
                         0.14f + 0.11f * ring + n * 0.7f);
            }
        }
    }
}

void generateLeaves(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, 61) - 0.5f) * 0.20f;
            float r = 0.19f + n * 0.7f;
            float g = 0.43f + n * 1.3f;
            float b = 0.15f + n * 0.5f;
            if (hash01(x, y, 62) < 0.12f) {
                r *= 0.72f;
                g *= 0.72f;
                b *= 0.72f;
            }
            putPixel(data, layer, x, y, r, g, b);
        }
    }
}

void generateWater(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            const float wave = 0.035f * std::sin(y * 0.9f + x * 0.45f);
            const float n = (hash01(x, y, 71) - 0.5f) * 0.04f;
            putPixel(data, layer, x, y, 0.10f + wave, 0.33f + wave, 0.58f + wave + n);
        }
    }
}

void generatePlanks(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float shade = 1.0f;
            if (y % 5 == 0) shade *= 0.72f;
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

void generateCobble(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            const int cellX = x / 4;
            const int cellY = y / 4;
            const float v = 0.42f + hash01(cellX, cellY, 91) * 0.22f;
            float shade = 1.0f;
            if (x % 4 == 0 || y % 4 == 0) shade = 0.68f;
            const float n = (hash01(x, y, 92) - 0.5f) * 0.08f;
            putPixel(data, layer, x, y, v * shade + n, v * shade + n, (v + 0.02f) * shade + n);
        }
    }
}

void generateGlass(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            const float n = (hash01(x, y, 101) - 0.5f) * 0.04f;
            float r = 0.70f + n;
            float g = 0.84f + n;
            float b = 0.92f + n;
            if (x == 0 || y == 0 || x == TEX_SIZE - 1 || y == TEX_SIZE - 1) {
                r = 0.92f;
                g = 0.97f;
                b = 1.0f;
            } else if ((x + y) % 16 < 2) {
                r += 0.12f;
                g += 0.10f;
                b += 0.06f;
            }
            putPixel(data, layer, x, y, r, g, b);
        }
    }
}

void generateFur(std::vector<unsigned char>& data, int layer, float r, float g, float b, float amplitude, int seed) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, seed) - 0.5f) * amplitude;
            float streak = (hash01(x / 2, y, seed + 1) - 0.5f) * amplitude * 0.55f;
            putPixel(data, layer, x, y, r + n + streak, g + n + streak, b + n + streak);
        }
    }
}

void generateCloth(std::vector<unsigned char>& data, int layer, float r, float g, float b, int seed) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, seed) - 0.5f) * 0.09f;
            float weave = ((x + y) % 2 == 0) ? 0.02f : -0.02f;
            putPixel(data, layer, x, y, r + n + weave, g + n + weave, b + n + weave);
        }
    }
}

void generateBone(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, 141) - 0.5f) * 0.08f;
            float v = 0.88f + n;
            putPixel(data, layer, x, y, v, v * 0.98f, v * 0.90f);
        }
    }
}

void generateMeat(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            float n = (hash01(x, y, 151) - 0.5f) * 0.14f;
            float fat = hash01(x / 3, y / 3, 152) < 0.30f ? 0.22f : 0.0f;
            putPixel(data, layer, x, y, 0.62f + n + fat, 0.24f + n * 0.7f + fat * 0.9f, 0.22f + n * 0.6f + fat * 0.8f);
        }
    }
}

void generateFarmland(std::vector<unsigned char>& data, int layer) {
    for (int y = 0; y < TEX_SIZE; ++y) {
        for (int x = 0; x < TEX_SIZE; ++x) {
            const bool furrow = (y % 4 == 0);
            const float n = (hash01(x, y, 161) - 0.5f) * 0.12f;
            const float v = furrow ? 0.30f : 0.44f;
            putPixel(data, layer, x, y, v + n, v * 0.72f + n, v * 0.48f + n * 0.8f);
        }
    }
}

} // namespace

bool BlockAtlas::create() {
    const int layers = static_cast<int>(Tex::Count);
    std::vector<unsigned char> data(static_cast<std::size_t>(TEX_SIZE) * TEX_SIZE * layers * 4, 0);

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

    glGenTextures(1, &m_texture);
    glBindTexture(GL_TEXTURE_2D_ARRAY, m_texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, TEX_SIZE, TEX_SIZE, layers,
                 0, GL_RGBA, GL_UNSIGNED_BYTE, data.data());

    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, 4);
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);

    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    return true;
}

void BlockAtlas::destroy() {
    if (m_texture != 0) {
        glDeleteTextures(1, &m_texture);
        m_texture = 0;
    }
}

void BlockAtlas::bind(int unit) const {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D_ARRAY, m_texture);
}
