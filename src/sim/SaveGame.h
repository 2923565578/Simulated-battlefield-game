#pragma once

#include <string>

class World;
class Player;
class GameTime;
class EntitySystem;
struct VillageLayout;
struct Settlement;
struct Survival;

// Binary save file: world seed + list of block edits + simulation state.
namespace savegame {

bool save(const std::string& path, const World& world, const VillageLayout& layout,
          const Settlement& settlement, const Survival& survival, const Player& player,
          const GameTime& time, const EntitySystem& entities);

bool load(const std::string& path, World& world, VillageLayout& layout,
          Settlement& settlement, Survival& survival, Player& player,
          GameTime& time, EntitySystem& entities);

} // namespace savegame
