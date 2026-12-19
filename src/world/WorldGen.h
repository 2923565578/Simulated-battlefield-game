#pragma once

#include <cstdint>

class World;

// 一句话：程序化地形生成模块，负责填地形和种树
namespace worldgen {

void generateTerrain(World& world, std::uint32_t seed); // 生成地形（土石水）
void decorate(World& world, std::uint32_t seed);       // 在地表种树等装饰

} // namespace worldgen
