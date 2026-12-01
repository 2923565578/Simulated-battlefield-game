#pragma once

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

class World;
class GameTime;
class EntityRenderer;
struct VillageLayout;
struct Settlement;
struct Survival;

enum class EntityKind : std::uint8_t {
    Villager,
    Deer,
    Boar,
    Wolf,
    Bear,
    Soldier,
};

enum class VillagerJob : std::uint8_t {
    Idle,
    Lumberjack,
    Farmer,
    Builder,
    Guard,
};

const char* villagerJobName(VillagerJob job);

// An arrow in flight during a war battle.
struct Arrow {
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    float life = 0.0f;
    float damage = 0.0f;
    int team = 0;
};

struct Entity {
    int id = 0;
    EntityKind kind = EntityKind::Villager;
    VillagerJob job = VillagerJob::Idle;

    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    float speed = 0.0f;
    float animPhase = 0.0f;
    float attackAnim = 0.0f;

    float health = 20.0f;
    float maxHealth = 20.0f;

    float hunger = 90.0f;
    float energy = 100.0f;

    glm::vec3 home{0.0f};
    glm::vec3 target{0.0f};
    bool hasTarget = false;

    float actionTimer = 0.0f;
    float attackCooldown = 0.0f;
    float hurtFlash = 0.0f;
    float stateTimer = 0.0f;
    float lifetime = 0.0f;
    float windup = 0.0f; // charging a heavy attack (bears)

    int variant = 0;
    int rank = 0; // guard upgrade level (0-2)
    int team = 0; // soldiers: 1 blue, 2 red
    int role = 0; // soldiers: 0 melee, 1 archer
    float respawnTimer = 0.0f;
    glm::vec3 spawnPos{0.0f};
    bool sleeping = false;
    bool hostile = false;
    bool alive = true;

    bool hasWork = false;
    glm::ivec3 workBlock{0};
    int workStep = 0;
    int workIndex = 0;
};

class EntitySystem {
public:
    void setup(World& world, const VillageLayout& layout);

    void update(float deltaSeconds, World& world, const GameTime& time,
                Settlement& settlement, Survival& survival,
                const glm::vec3& playerPos, bool playerAlive);

    void render(EntityRenderer& renderer, const glm::vec3& cameraPos) const;

    bool raycast(const glm::vec3& origin, const glm::vec3& direction,
                 float maxDistance, int& entityIndex, float& hitDistance) const;

    void damageEntity(int index, float amount, const glm::vec3& from,
                      Survival& survival, bool byPlayer, int sourceTeam = 0);

    // War mode: two squads of four AI soldiers plus the player on blue.
    void beginBattle(World& world, const glm::vec3& center);
    void endBattle();
    void restartBattle(World& world);
    bool battleActive() const { return m_battleActive; }
    int battleWinner() const { return m_battleWinner; }
    int teamKills(int team) const;
    int teamAlive(int team) const;
    float battleTimeLeft() const { return m_battleTimer; }
    glm::vec3 playerSpawn() const { return m_blueSpawn; }
    glm::vec3 enemySpawn() const { return m_redSpawn; }

    void spawnArrow(const glm::vec3& origin, const glm::vec3& direction, float speed,
                    float damage, int team);
    const std::vector<Arrow>& arrows() const { return m_arrows; }

    void creditKill(int team);

    bool recruit(World& world, Settlement& settlement);

    void restore(const VillageLayout& layout, std::vector<Entity> entities,
                 std::vector<int> treeOwners, std::vector<glm::ivec3> buildSites,
                 std::vector<glm::vec3> homes, std::uint32_t rng, int nextId,
                 float wolfTimer);

    const std::vector<int>& treeOwners() const { return m_treeOwners; }
    const std::vector<glm::ivec3>& buildSites() const { return m_buildSites; }
    const std::vector<glm::vec3>& homes() const { return m_homes; }
    std::uint32_t rngState() const { return m_rng; }
    int nextId() const { return m_nextId; }
    float wolfTimer() const { return m_wolfTimer; }

    int villagerCount() const;
    int animalCount() const;
    int hostileCount() const;

    std::vector<Entity>& entities() { return m_entities; }
    const std::vector<Entity>& entities() const { return m_entities; }

private:
    std::vector<Entity> m_entities;
    std::vector<glm::ivec3> m_trees;
    std::vector<int> m_treeOwners;
    std::vector<glm::ivec3> m_buildSites;
    std::vector<glm::ivec3> m_farms;
    std::vector<glm::vec3> m_homes;

    glm::vec3 m_center{0.0f};
    std::uint32_t m_rng = 0x9e3779b9U;
    int m_nextId = 1;
    float m_wolfTimer = 20.0f;
    float m_animalTimer = 60.0f;

    float rand01();
    float randRange(float minValue, float maxValue);

    float groundHeight(const World& world, float x, float z) const;
    float terrainHeight(const World& world, float x, float z) const;
    bool walkable(const World& world, float x, float z, float currentGround) const;

    bool moveToward(Entity& entity, const glm::vec3& target, float speed,
                    float deltaSeconds, World& world);
    void wander(Entity& entity, World& world, float radius, float speed,
                float deltaSeconds);

    void updateVillager(Entity& entity, int index, float deltaSeconds, World& world,
                        const GameTime& time, Settlement& settlement,
                        Survival& survival, const glm::vec3& playerPos, bool playerAlive);
    void updateAnimal(Entity& entity, int index, float deltaSeconds, World& world,
                      const GameTime& time, Settlement& settlement,
                      Survival& survival, const glm::vec3& playerPos, bool playerAlive);
    void updateSoldier(Entity& entity, int index, float deltaSeconds, World& world,
                       Survival& survival, const glm::vec3& playerPos, bool playerAlive);
    void updateArrows(float deltaSeconds, World& world, Survival& survival,
                      const glm::vec3& playerPos, bool playerAlive);

    int findNearestHostile(const glm::vec3& position, float radius) const;
    int findEntityAtRay(const glm::vec3& origin, const glm::vec3& direction,
                        float maxDistance, float& hitDistance) const;

    Entity makeVillager(World& world, const glm::vec3& position, VillagerJob job);
    Entity makeAnimal(World& world, EntityKind kind, const glm::vec3& position);
    Entity makeSoldier(World& world, const glm::vec3& position, int team, int role);

    glm::vec3 findAnimalSpot(World& world, float minRadius, float maxRadius);
    glm::vec3 findWolfSpot(World& world);

    std::vector<Arrow> m_arrows;
    glm::vec3 m_blueSpawn{0.0f};
    glm::vec3 m_redSpawn{0.0f};
    bool m_battleActive = false;
    int m_battleWinner = 0; // 0 none, 1 blue, 2 red
    int m_blueKills = 0;
    int m_redKills = 0;
    float m_battleTimer = 0.0f;
};
