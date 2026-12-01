#pragma once

#include <cstdint>

class World;

namespace worldgen {

void generateTerrain(World& world, std::uint32_t seed);
void decorate(World& world, std::uint32_t seed);

} // namespace worldgen
