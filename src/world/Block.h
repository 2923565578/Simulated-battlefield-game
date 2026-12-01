#pragma once

#include <cstdint>

enum class BlockId : std::uint8_t {
    Air = 0,
    Grass,
    Dirt,
    Stone,
    Sand,
    Wood,
    Leaves,
    Water,
    Planks,
    Cobble,
    Glass,
    Farmland,
    Count
};

// Texture array layers. The order here is the order used when the atlas is
// generated, so the two files must stay in sync.
enum class Tex : int {
    GrassTop = 0,
    GrassSide,
    Dirt,
    Stone,
    Sand,
    LogSide,
    LogTop,
    Leaves,
    Water,
    Planks,
    Cobble,
    Glass,
    FurBrown,
    FurDark,
    FurWhite,
    Skin,
    Pants,
    ShirtBlue,
    ShirtGreen,
    ShirtRed,
    Bone,
    Meat,
    Farmland,
    Count
};

struct BlockDef {
    const char* name;
    bool solid;
    bool opaque;
    int texTop;
    int texSide;
    int texBottom;
};

const BlockDef& blockDef(BlockId id);

inline bool isSolid(BlockId id) { return blockDef(id).solid; }
inline bool isOpaque(BlockId id) { return blockDef(id).opaque; }
inline bool isWater(BlockId id) { return id == BlockId::Water; }
