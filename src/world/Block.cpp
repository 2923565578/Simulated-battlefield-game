#include "world/Block.h"

namespace {

// 核心：每种方块的固定属性表（顺序要和 BlockId 一一对应）
const BlockDef kBlocks[] = {
    {"Air",     false, false, 0, 0, 0},                                              // 空气
    {"Grass",   true,  true,  (int)Tex::GrassTop,  (int)Tex::GrassSide,  (int)Tex::Dirt},  // 草
    {"Dirt",    true,  true,  (int)Tex::Dirt,      (int)Tex::Dirt,       (int)Tex::Dirt},  // 泥土
    {"Stone",   true,  true,  (int)Tex::Stone,     (int)Tex::Stone,      (int)Tex::Stone}, // 石头
    {"Sand",    true,  true,  (int)Tex::Sand,      (int)Tex::Sand,       (int)Tex::Sand},  // 沙子
    {"Wood",    true,  true,  (int)Tex::LogTop,    (int)Tex::LogSide,    (int)Tex::LogTop},// 木头
    {"Leaves",  true,  true,  (int)Tex::Leaves,    (int)Tex::Leaves,      (int)Tex::Leaves},// 树叶
    {"Water",   false, false, (int)Tex::Water,     (int)Tex::Water,      (int)Tex::Water}, // 水
    {"Planks",  true,  true,  (int)Tex::Planks,     (int)Tex::Planks,     (int)Tex::Planks},// 木板
    {"Cobble",  true,  true,  (int)Tex::Cobble,    (int)Tex::Cobble,     (int)Tex::Cobble},// 鹅卵石
    {"Glass",   true,  true,  (int)Tex::Glass,     (int)Tex::Glass,      (int)Tex::Glass}, // 玻璃
    {"Farmland",true,  true,  (int)Tex::Farmland,  (int)Tex::Farmland,   (int)Tex::Farmland},// 农田
};

const BlockDef kUnknown = {"Unknown", false, false, 0, 0, 0}; // 查不到时的默认方块

} // namespace

// 核心：按编号查属性表，越界就返回默认方块
const BlockDef& blockDef(BlockId id) {
    const int index = static_cast<int>(id);
    if (index < 0 || index >= static_cast<int>(BlockId::Count)) return kUnknown;
    return kBlocks[index];
}
