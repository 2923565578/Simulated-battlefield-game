#include "world/Block.h"

namespace {

const BlockDef kBlocks[] = {
    {"Air",     false, false, 0, 0, 0},
    {"Grass",   true,  true,  (int)Tex::GrassTop,  (int)Tex::GrassSide,  (int)Tex::Dirt},
    {"Dirt",    true,  true,  (int)Tex::Dirt,      (int)Tex::Dirt,       (int)Tex::Dirt},
    {"Stone",   true,  true,  (int)Tex::Stone,     (int)Tex::Stone,      (int)Tex::Stone},
    {"Sand",    true,  true,  (int)Tex::Sand,      (int)Tex::Sand,       (int)Tex::Sand},
    {"Wood",    true,  true,  (int)Tex::LogTop,    (int)Tex::LogSide,    (int)Tex::LogTop},
    {"Leaves",  true,  true,  (int)Tex::Leaves,    (int)Tex::Leaves,     (int)Tex::Leaves},
    {"Water",   false, false, (int)Tex::Water,     (int)Tex::Water,      (int)Tex::Water},
    {"Planks",  true,  true,  (int)Tex::Planks,    (int)Tex::Planks,     (int)Tex::Planks},
    {"Cobble",  true,  true,  (int)Tex::Cobble,    (int)Tex::Cobble,     (int)Tex::Cobble},
    {"Glass",   true,  true,  (int)Tex::Glass,     (int)Tex::Glass,      (int)Tex::Glass},
    {"Farmland",true,  true,  (int)Tex::Farmland,  (int)Tex::Farmland,   (int)Tex::Farmland},
};

const BlockDef kUnknown = {"Unknown", false, false, 0, 0, 0};

} // namespace

const BlockDef& blockDef(BlockId id) {
    const int index = static_cast<int>(id);
    if (index < 0 || index >= static_cast<int>(BlockId::Count)) return kUnknown;
    return kBlocks[index];
}
