#include "sim/SaveGame.h"

#include "player/Player.h"
#include "sim/Entity.h"
#include "sim/GameTime.h"
#include "sim/Settlement.h"
#include "sim/Survival.h"
#include "world/VillageGen.h"
#include "world/World.h"

#include <cstdint>
#include <cstring>
#include <fstream>
#include <vector>

namespace {

constexpr char kMagic[4] = {'V', 'X', 'L', 'S'};
constexpr std::uint32_t kVersion = 3;

class Writer {
public:
    void u8(std::uint8_t value) { m_data.push_back(value); }
    void u32(std::uint32_t value) { bytes(&value, sizeof(value)); }
    void i32(std::int32_t value) { bytes(&value, sizeof(value)); }
    void f32(float value) { bytes(&value, sizeof(value)); }
    void flag(bool value) { u8(value ? 1 : 0); }
    void vec3(const glm::vec3& value) { f32(value.x); f32(value.y); f32(value.z); }
    void ivec3(const glm::ivec3& value) { i32(value.x); i32(value.y); i32(value.z); }

    const std::vector<unsigned char>& data() const { return m_data; }

private:
    void bytes(const void* pointer, std::size_t count) {
        const auto* first = static_cast<const unsigned char*>(pointer);
        m_data.insert(m_data.end(), first, first + count);
    }

    std::vector<unsigned char> m_data;
};

class Reader {
public:
    explicit Reader(const std::vector<unsigned char>& data) : m_data(data) {}

    bool ok() const { return m_ok; }

    std::uint8_t u8() {
        std::uint8_t value = 0;
        pod(value);
        return value;
    }
    std::uint32_t u32() {
        std::uint32_t value = 0;
        pod(value);
        return value;
    }
    std::int32_t i32() {
        std::int32_t value = 0;
        pod(value);
        return value;
    }
    float f32() {
        float value = 0.0f;
        pod(value);
        return value;
    }
    bool flag() { return u8() != 0; }
    glm::vec3 vec3() {
        const float x = f32();
        const float y = f32();
        const float z = f32();
        return glm::vec3(x, y, z);
    }
    glm::ivec3 ivec3() {
        const int x = i32();
        const int y = i32();
        const int z = i32();
        return glm::ivec3(x, y, z);
    }

private:
    template <typename T>
    void pod(T& value) {
        if (!m_ok || m_offset + sizeof(T) > m_data.size()) {
            m_ok = false;
            return;
        }
        std::memcpy(&value, m_data.data() + m_offset, sizeof(T));
        m_offset += sizeof(T);
    }

    const std::vector<unsigned char>& m_data;
    std::size_t m_offset = 0;
    bool m_ok = true;
};

void writeLayout(Writer& writer, const VillageLayout& layout) {
    writer.flag(layout.valid);
    writer.vec3(layout.center);
    writer.i32(layout.groundY);

    writer.u32(static_cast<std::uint32_t>(layout.houses.size()));
    for (const glm::vec3& house : layout.houses) writer.vec3(house);

    writer.u32(static_cast<std::uint32_t>(layout.farms.size()));
    for (const glm::ivec3& farm : layout.farms) writer.ivec3(farm);

    writer.u32(static_cast<std::uint32_t>(layout.trees.size()));
    for (const glm::ivec3& tree : layout.trees) writer.ivec3(tree);

    writer.u32(static_cast<std::uint32_t>(layout.buildSites.size()));
    for (const glm::ivec3& site : layout.buildSites) writer.ivec3(site);
}

bool readLayout(Reader& reader, VillageLayout& layout) {
    layout.valid = reader.flag();
    layout.center = reader.vec3();
    layout.groundY = reader.i32();

    const std::uint32_t houseCount = reader.u32();
    if (houseCount > 4096) return false;
    layout.houses.clear();
    layout.houses.reserve(houseCount);
    for (std::uint32_t i = 0; i < houseCount; ++i) layout.houses.push_back(reader.vec3());

    const std::uint32_t farmCount = reader.u32();
    if (farmCount > 100000) return false;
    layout.farms.clear();
    layout.farms.reserve(farmCount);
    for (std::uint32_t i = 0; i < farmCount; ++i) layout.farms.push_back(reader.ivec3());

    const std::uint32_t treeCount = reader.u32();
    if (treeCount > 100000) return false;
    layout.trees.clear();
    layout.trees.reserve(treeCount);
    for (std::uint32_t i = 0; i < treeCount; ++i) layout.trees.push_back(reader.ivec3());

    const std::uint32_t siteCount = reader.u32();
    if (siteCount > 100000) return false;
    layout.buildSites.clear();
    layout.buildSites.reserve(siteCount);
    for (std::uint32_t i = 0; i < siteCount; ++i) layout.buildSites.push_back(reader.ivec3());

    return reader.ok();
}

void writeEntity(Writer& writer, const Entity& entity) {
    writer.i32(entity.id);
    writer.u8(static_cast<std::uint8_t>(entity.kind));
    writer.u8(static_cast<std::uint8_t>(entity.job));

    writer.vec3(entity.position);
    writer.f32(entity.yaw);
    writer.f32(entity.health);
    writer.f32(entity.maxHealth);
    writer.f32(entity.hunger);
    writer.f32(entity.energy);

    writer.vec3(entity.home);
    writer.vec3(entity.target);
    writer.flag(entity.hasTarget);

    writer.f32(entity.actionTimer);
    writer.f32(entity.attackCooldown);
    writer.f32(entity.hurtFlash);
    writer.f32(entity.stateTimer);
    writer.f32(entity.lifetime);

    writer.i32(entity.variant);
    writer.i32(entity.rank);
    writer.flag(entity.sleeping);
    writer.flag(entity.hostile);
    writer.flag(entity.alive);

    writer.flag(entity.hasWork);
    writer.ivec3(entity.workBlock);
    writer.i32(entity.workStep);
    writer.i32(entity.workIndex);
}

Entity readEntity(Reader& reader) {
    Entity entity;
    entity.id = reader.i32();
    entity.kind = static_cast<EntityKind>(reader.u8());
    entity.job = static_cast<VillagerJob>(reader.u8());

    entity.position = reader.vec3();
    entity.yaw = reader.f32();
    entity.health = reader.f32();
    entity.maxHealth = reader.f32();
    entity.hunger = reader.f32();
    entity.energy = reader.f32();

    entity.home = reader.vec3();
    entity.target = reader.vec3();
    entity.hasTarget = reader.flag();

    entity.actionTimer = reader.f32();
    entity.attackCooldown = reader.f32();
    entity.hurtFlash = reader.f32();
    entity.stateTimer = reader.f32();
    entity.lifetime = reader.f32();

    entity.variant = reader.i32();
    entity.rank = reader.i32();
    entity.sleeping = reader.flag();
    entity.hostile = reader.flag();
    entity.alive = reader.flag();

    entity.hasWork = reader.flag();
    entity.workBlock = reader.ivec3();
    entity.workStep = reader.i32();
    entity.workIndex = reader.i32();
    return entity;
}

} // namespace

namespace savegame {

bool save(const std::string& path, const World& world, const VillageLayout& layout,
          const Settlement& settlement, const Survival& survival, const Player& player,
          const GameTime& time, const EntitySystem& entities) {
    Writer writer;
    writer.u8(static_cast<std::uint8_t>(kMagic[0]));
    writer.u8(static_cast<std::uint8_t>(kMagic[1]));
    writer.u8(static_cast<std::uint8_t>(kMagic[2]));
    writer.u8(static_cast<std::uint8_t>(kMagic[3]));
    writer.u32(kVersion);
    writer.u32(world.seed());

    // Block edits applied after generation.
    writer.u32(static_cast<std::uint32_t>(world.edits().size()));
    for (const BlockEdit& edit : world.edits()) {
        writer.i32(edit.x);
        writer.i32(edit.y);
        writer.i32(edit.z);
        writer.u8(edit.id);
    }

    writer.i32(time.day());
    writer.f32(time.hour());

    writer.vec3(player.position);
    writer.vec3(player.velocity);
    writer.f32(player.yaw);
    writer.f32(player.pitch);
    writer.flag(player.flying);

    writer.f32(survival.health);
    writer.f32(survival.hunger);
    writer.f32(survival.stamina);
    writer.i32(survival.wood);
    writer.i32(survival.stone);
    writer.i32(survival.meat);
    writer.i32(survival.hide);
    writer.i32(survival.weaponTier);
    writer.i32(survival.armor);
    writer.flag(survival.dead);

    writer.i32(settlement.wood);
    writer.i32(settlement.food);
    writer.i32(settlement.population);
    writer.i32(settlement.capacity);

    writeLayout(writer, layout);

    writer.vec3(layout.center);
    writer.u32(static_cast<std::uint32_t>(entities.treeOwners().size()));
    for (int owner : entities.treeOwners()) writer.i32(owner);

    writer.u32(static_cast<std::uint32_t>(entities.buildSites().size()));
    for (const glm::ivec3& site : entities.buildSites()) writer.ivec3(site);

    writer.u32(static_cast<std::uint32_t>(entities.homes().size()));
    for (const glm::vec3& home : entities.homes()) writer.vec3(home);

    writer.u32(entities.rngState());
    writer.i32(entities.nextId());
    writer.f32(entities.wolfTimer());

    writer.u32(static_cast<std::uint32_t>(entities.entities().size()));
    for (const Entity& entity : entities.entities()) writeEntity(writer, entity);

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        std::printf("[Save] cannot open %s for writing\n", path.c_str());
        return false;
    }

    const auto& data = writer.data();
    out.write(reinterpret_cast<const char*>(data.data()),
              static_cast<std::streamsize>(data.size()));
    out.close();

    std::printf("[Save] wrote %s (%zu bytes, %zu block edits)\n", path.c_str(), data.size(),
                world.edits().size());
    return true;
}

bool load(const std::string& path, World& world, VillageLayout& layout,
          Settlement& settlement, Survival& survival, Player& player,
          GameTime& time, EntitySystem& entities) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        std::printf("[Save] no save file at %s\n", path.c_str());
        return false;
    }

    const std::vector<unsigned char> file((std::istreambuf_iterator<char>(in)),
                                          std::istreambuf_iterator<char>());
    in.close();

    Reader reader(file);
    if (reader.u8() != static_cast<std::uint8_t>(kMagic[0]) ||
        reader.u8() != static_cast<std::uint8_t>(kMagic[1]) ||
        reader.u8() != static_cast<std::uint8_t>(kMagic[2]) ||
        reader.u8() != static_cast<std::uint8_t>(kMagic[3])) {
        std::printf("[Save] %s is not a Voxel Life save\n", path.c_str());
        return false;
    }

    if (reader.u32() != kVersion) {
        std::printf("[Save] unsupported save version\n");
        return false;
    }

    const std::uint32_t seed = reader.u32();

    const std::uint32_t editCount = reader.u32();
    if (editCount > 4000000) {
        std::printf("[Save] corrupt edit table\n");
        return false;
    }

    std::vector<BlockEdit> edits;
    edits.reserve(editCount);
    for (std::uint32_t i = 0; i < editCount && reader.ok(); ++i) {
        BlockEdit edit;
        edit.x = reader.i32();
        edit.y = reader.i32();
        edit.z = reader.i32();
        edit.id = reader.u8();
        edits.push_back(edit);
    }

    const int day = reader.i32();
    const float hour = reader.f32();

    Player savedPlayer;
    savedPlayer.position = reader.vec3();
    savedPlayer.velocity = reader.vec3();
    savedPlayer.yaw = reader.f32();
    savedPlayer.pitch = reader.f32();
    savedPlayer.flying = reader.flag();
    savedPlayer.onGround = false;

    Survival savedSurvival;
    savedSurvival.health = reader.f32();
    savedSurvival.hunger = reader.f32();
    savedSurvival.stamina = reader.f32();
    savedSurvival.wood = reader.i32();
    savedSurvival.stone = reader.i32();
    savedSurvival.meat = reader.i32();
    savedSurvival.hide = reader.i32();
    savedSurvival.weaponTier = reader.i32();
    savedSurvival.armor = reader.i32();
    savedSurvival.dead = reader.flag();

    Settlement savedSettlement;
    savedSettlement.wood = reader.i32();
    savedSettlement.food = reader.i32();
    savedSettlement.population = reader.i32();
    savedSettlement.capacity = reader.i32();

    VillageLayout savedLayout;
    if (!readLayout(reader, savedLayout)) {
        std::printf("[Save] corrupt village layout\n");
        return false;
    }

    const glm::vec3 entityCenter = reader.vec3();
    (void)entityCenter;

    const std::uint32_t ownerCount = reader.u32();
    if (ownerCount > 100000) return false;
    std::vector<int> owners;
    owners.reserve(ownerCount);
    for (std::uint32_t i = 0; i < ownerCount && reader.ok(); ++i) owners.push_back(reader.i32());

    const std::uint32_t siteCount = reader.u32();
    if (siteCount > 100000) return false;
    std::vector<glm::ivec3> sites;
    sites.reserve(siteCount);
    for (std::uint32_t i = 0; i < siteCount && reader.ok(); ++i) sites.push_back(reader.ivec3());

    const std::uint32_t homeCount = reader.u32();
    if (homeCount > 100000) return false;
    std::vector<glm::vec3> homes;
    homes.reserve(homeCount);
    for (std::uint32_t i = 0; i < homeCount && reader.ok(); ++i) homes.push_back(reader.vec3());

    const std::uint32_t rng = reader.u32();
    const int nextId = reader.i32();
    const float wolfTimer = reader.f32();

    const std::uint32_t entityCount = reader.u32();
    if (entityCount > 100000) return false;
    std::vector<Entity> savedEntities;
    savedEntities.reserve(entityCount);
    for (std::uint32_t i = 0; i < entityCount && reader.ok(); ++i) {
        savedEntities.push_back(readEntity(reader));
    }

    if (!reader.ok()) {
        std::printf("[Save] unexpected end of save file\n");
        return false;
    }

    // Rebuild the deterministic world, then re-apply the recorded edits.
    world.shutdown();
    world.generate(seed);
    village::build(world, seed);

    for (const BlockEdit& edit : edits) {
        world.setBlockNoDirty(edit.x, edit.y, edit.z, edit.id);
    }
    world.remeshAll();
    world.restoreEdits(std::move(edits));

    layout = std::move(savedLayout);
    settlement = savedSettlement;
    survival = savedSurvival;
    player = savedPlayer;
    player.onGround = false;
    time.restoreTime(day, hour);

    entities.restore(layout, std::move(savedEntities), std::move(owners), std::move(sites),
                     std::move(homes), rng, nextId, wolfTimer);

    std::printf("[Save] loaded %s (day %d, %02d:%02d, %d villagers)\n", path.c_str(),
                day, static_cast<int>(hour), static_cast<int>((hour - static_cast<int>(hour)) * 60.0f),
                entities.villagerCount());
    return true;
}

} // namespace savegame
