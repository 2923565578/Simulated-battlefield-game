#pragma once

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

class World;

// Description of the village that was stamped into the terrain. The entity
// simulation uses this to find homes, farms, trees and building plots.
struct VillageLayout {
    bool valid = false;
    glm::vec3 center{0.0f};
    int groundY = 0;

    std::vector<glm::vec3> houses;      // stand point in front of each door
    std::vector<glm::ivec3> farms;      // farmland block positions
    std::vector<glm::ivec3> trees;      // trunk bases
    std::vector<glm::ivec3> buildSites; // empty plots waiting for a hut
};

namespace village {

VillageLayout build(World& world, std::uint32_t seed);

} // namespace village
