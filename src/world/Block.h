#pragma once

#include <cstdint>

// 一句话：列出游戏里有哪些方块类型（编号）
enum class BlockId : std::uint8_t {
    Air = 0, // 空气（空）
    Grass,   // 草方块
    Dirt,    // 泥土
    Stone,   // 石头
    Sand,    // 沙子
    Wood,    // 木头
    Leaves,  // 树叶
    Water,   // 水
    Planks,  // 木板
    Cobble,  // 鹅卵石
    Glass,   // 玻璃
    Farmland,// 农田
    Count    // 方块种类总数（不算真实方块）
};

// 贴图数组里每一层对应哪种贴图；顺序要和图集生成代码保持一致
enum class Tex : int {
    GrassTop = 0, // 草顶
    GrassSide,    // 草侧面
    Dirt,         // 泥土
    Stone,        // 石头
    Sand,         // 沙子
    LogSide,      // 木头侧面
    LogTop,       // 木头顶面
    Leaves,       // 树叶
    Water,        // 水
    Planks,       // 木板
    Cobble,       // 鹅卵石
    Glass,        // 玻璃
    FurBrown,     // 棕色毛发
    FurDark,      // 深色毛发
    FurWhite,     // 白色毛发
    Skin,         // 皮肤
    Pants,        // 裤子
    ShirtBlue,    // 蓝衣服
    ShirtGreen,   // 绿衣服
    ShirtRed,     // 红衣服
    Bone,         // 骨头
    Meat,         // 肉
    Farmland,     // 农田
    Count         // 贴图种类总数
};

// 一个方块的说明：名字、是否实心、是否不透明、上/侧/下贴图编号
struct BlockDef {
    const char* name; // 方块名字
    bool solid;       // 是否实心（能碰撞/站人）
    bool opaque;      // 是否不透明（挡住相邻面）
    int texTop;       // 顶面贴图
    int texSide;      // 侧面贴图
    int texBottom;    // 底面贴图
};

const BlockDef& blockDef(BlockId id); // 按编号取方块说明

inline bool isSolid(BlockId id) { return blockDef(id).solid; }   // 是否实心
inline bool isOpaque(BlockId id) { return blockDef(id).opaque; } // 是否不透明
inline bool isWater(BlockId id) { return id == BlockId::Water; }  // 是否是水
