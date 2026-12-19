#pragma once

class World;
class Chunk;

// 一句话：区块网格化模块，把方块数据变成 GPU 能画的三角形
namespace ChunkMesher {

void build(World& world, Chunk& chunk); // 为指定区块生成网格

} // namespace ChunkMesher
