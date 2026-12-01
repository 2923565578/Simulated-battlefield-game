#include "game/Game.h"

#include <glad/glad.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <fstream>
#include <vector>

namespace {

const BlockId kHotbar[] = {
    BlockId::Grass,
    BlockId::Dirt,
    BlockId::Stone,
    BlockId::Sand,
    BlockId::Wood,
    BlockId::Leaves,
    BlockId::Planks,
    BlockId::Cobble,
    BlockId::Glass,
    BlockId::Farmland,
};

constexpr int kHotbarCount = static_cast<int>(sizeof(kHotbar) / sizeof(kHotbar[0]));

constexpr float kFogStart = 72.0f;
constexpr float kFogEnd = 190.0f;

// War weapons: 0 sword, 1 bow, 2 pistol, 3 AK-47, 4 sniper.
struct GunStats {
    const char* name;
    float damage;
    float cooldown;
    float range;
    float recoil;
};

constexpr GunStats kGuns[] = {
    {"Pistol", 34.0f, 0.32f, 55.0f, 0.8f},
    {"AK-47", 25.0f, 0.12f, 90.0f, 1.1f},
    {"Sniper", 110.0f, 1.15f, 200.0f, 3.2f},
};

constexpr int kMagSize[3] = {12, 30, 5};
constexpr int kReserveSize[3] = {48, 90, 10};
constexpr float kReloadTime[3] = {1.1f, 1.6f, 2.2f};

const char* warWeaponName(int weapon) {
    switch (weapon) {
        case 0: return "Sword";
        case 1: return "Bow";
        case 2: return kGuns[0].name;
        case 3: return kGuns[1].name;
        case 4: return kGuns[2].name;
        default: return "Sword";
    }
}

const char* blockDisplayName(BlockId id) {
    switch (id) {
        case BlockId::Grass: return "Grass";
        case BlockId::Dirt: return "Dirt";
        case BlockId::Stone: return "Stone";
        case BlockId::Sand: return "Sand";
        case BlockId::Wood: return "Log";
        case BlockId::Leaves: return "Leaves";
        case BlockId::Water: return "Water";
        case BlockId::Planks: return "Planks";
        case BlockId::Cobble: return "Cobblestone";
        case BlockId::Glass: return "Glass";
        case BlockId::Farmland: return "Farmland";
        default: return "Air";
    }
}

glm::vec4 withAlpha(const glm::vec4& color, float alpha) {
    return glm::vec4(color.r, color.g, color.b, alpha);
}

VillagerJob nextJob(VillagerJob job) {
    switch (job) {
        case VillagerJob::Idle: return VillagerJob::Lumberjack;
        case VillagerJob::Lumberjack: return VillagerJob::Farmer;
        case VillagerJob::Farmer: return VillagerJob::Builder;
        case VillagerJob::Builder: return VillagerJob::Guard;
        case VillagerJob::Guard: return VillagerJob::Idle;
    }
    return VillagerJob::Idle;
}

const char* entityKindName(EntityKind kind) {
    switch (kind) {
        case EntityKind::Villager: return "Villager";
        case EntityKind::Deer: return "Deer";
        case EntityKind::Boar: return "Boar";
        case EntityKind::Wolf: return "Wolf";
        case EntityKind::Bear: return "Bear";
        case EntityKind::Soldier: return "Soldier";
    }
    return "Beast";
}

} // namespace

int Game::run() {
    if (!init()) {
        std::printf("[Game] initialization failed: %s\n", m_error.c_str());
        return 1;
    }

    double lastTime = glfwGetTime();

    while (!m_window.shouldClose()) {
        m_window.poll();

        const double now = glfwGetTime();
        float dt = static_cast<float>(now - lastTime);
        lastTime = now;
        if (dt <= 0.0f) dt = 1.0f / 60.0f;
        dt = std::min(dt, 0.1f);

        handleInput(dt);
        update(dt);
        render();

        m_window.swapBuffers();
    }

    shutdown();
    return 0;
}

int Game::runScreenshot(const std::string& path, float hourOverride, int weaponTier,
                        bool combatDemo, bool war) {
    if (!init()) {
        std::printf("[Game] initialization failed: %s\n", m_error.c_str());
        return 1;
    }

    if (hourOverride >= 0.0f) m_time.setHour(hourOverride);
    m_survival.weaponTier = std::clamp(weaponTier, 0, 2);
    m_welcomeTimer = 0.0f;

    if (war) {
        startWar();

        // The weapon tier argument selects the war weapon for screenshots.
        // Tier 5 opens the backpack instead.
        const bool showBackpack = weaponTier >= 5;
        m_warWeapon = std::clamp(showBackpack ? 2 : weaponTier, 0, 4);
        m_bowDraw = (m_warWeapon == 1) ? 1.0f : 0.0f;
        m_scoped = (!showBackpack && m_warWeapon == 4);
        if (showBackpack) m_showInventory = true;

        // Stand on the western wall so the whole arena is in view.
        const int gx = static_cast<int>(std::floor(m_warCenter.x));
        const int gz = static_cast<int>(std::floor(m_warCenter.z));
        const int ground = std::max(0, m_world.surfaceHeight(gx, gz));

        m_player.flying = false;
        m_player.position = glm::vec3(m_warCenter.x - 23.5f,
                                      static_cast<float>(ground) + 6.05f,
                                      m_warCenter.z + 12.0f);
        m_player.velocity = glm::vec3(0.0f);
        m_player.yaw = glm::degrees(std::atan2(-12.0f, 24.0f));
        m_player.pitch = -14.0f;

        // Let the squads close in before the screenshot.
        for (int i = 0; i < 60 * 6; ++i) update(1.0f / 60.0f);
        render();
    }

    if (combatDemo) {
        glm::vec3 forward = m_player.forward();
        forward.y = 0.0f;
        forward = (glm::length(forward) > 0.01f) ? glm::normalize(forward)
                                                 : glm::vec3(0.0f, 0.0f, -1.0f);

        for (Entity& entity : m_entities.entities()) {
            if (entity.kind != EntityKind::Bear) continue;
            entity.position = m_player.position + forward * 6.0f;
            entity.yaw = std::atan2(m_player.position.x - entity.position.x,
                                    m_player.position.z - entity.position.z);
            entity.windup = 1.2f;
            break;
        }

        addDamageNumber(m_player.eye() + m_player.forward() * 4.0f, 34.0f,
                        glm::vec4(1.0f, 0.76f, 0.30f, 1.0f), true);
    }

    for (int i = 0; i < 20; ++i) {
        update(1.0f / 60.0f);
        render();
    }
    glFinish();

    const int width = m_window.width();
    const int height = m_window.height();
    std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    const int rowSize = (width * 3 + 3) & ~3;
    const int dataSize = rowSize * height;
    std::vector<unsigned char> file(static_cast<std::size_t>(54 + dataSize), 0);

    auto write16 = [&](std::size_t offset, std::uint16_t value) {
        file[offset] = static_cast<unsigned char>(value & 0xFF);
        file[offset + 1] = static_cast<unsigned char>((value >> 8) & 0xFF);
    };
    auto write32 = [&](std::size_t offset, std::uint32_t value) {
        file[offset] = static_cast<unsigned char>(value & 0xFF);
        file[offset + 1] = static_cast<unsigned char>((value >> 8) & 0xFF);
        file[offset + 2] = static_cast<unsigned char>((value >> 16) & 0xFF);
        file[offset + 3] = static_cast<unsigned char>((value >> 24) & 0xFF);
    };

    file[0] = 'B';
    file[1] = 'M';
    write32(2, static_cast<std::uint32_t>(54 + dataSize));
    write32(10, 54);
    write32(14, 40);
    write32(18, static_cast<std::uint32_t>(width));
    write32(22, static_cast<std::uint32_t>(height));
    write16(26, 1);
    write16(28, 24);
    write32(34, static_cast<std::uint32_t>(dataSize));

    for (int y = 0; y < height; ++y) {
        unsigned char* row = file.data() + 54 + static_cast<std::size_t>(y) * rowSize;
        const unsigned char* source = pixels.data() + static_cast<std::size_t>(y) * width * 3;
        for (int x = 0; x < width; ++x) {
            row[x * 3 + 0] = source[x * 3 + 2];
            row[x * 3 + 1] = source[x * 3 + 1];
            row[x * 3 + 2] = source[x * 3 + 0];
        }
    }

    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size()));
    out.close();

    std::printf("[Game] screenshot written to %s\n", path.c_str());

    shutdown();
    return 0;
}

int Game::runSimulation(float seconds, float startHour, bool war) {
    if (!init()) {
        std::printf("[Game] initialization failed: %s\n", m_error.c_str());
        return 1;
    }

    if (startHour >= 0.0f) m_time.setHour(startHour);
    m_welcomeTimer = 0.0f;
    m_paused = false;

    if (war) {
        startWar();
    }

    const float dt = 1.0f / 30.0f;
    float elapsed = 0.0f;
    float reportTimer = 0.0f;

    while (elapsed < seconds) {
        update(dt);
        elapsed += dt;
        reportTimer += dt;

        if (!war && m_survival.dead) {
            std::printf("[Sim] player died at t=%.0fs hour=%.1f (auto-respawn)\n",
                        elapsed, m_time.hour());
            m_survival.respawn();
            spawnPlayerAtVillage();
        }

        if (reportTimer >= 10.0f) {
            reportTimer = 0.0f;

            if (war) {
                std::printf("[WarSim] t=%.0fs  blue=%d red=%d  alive %d v %d  clock=%.0fs  "
                            "over=%d winner=%d  hp=%.0f\n",
                            elapsed, m_entities.teamKills(1), m_entities.teamKills(2),
                            m_entities.teamAlive(1), m_entities.teamAlive(2),
                            m_entities.battleTimeLeft(), m_entities.battleActive() ? 0 : 1,
                            m_warWinner, m_survival.health);
                continue;
            }

            int lumberjacks = 0;
            int builders = 0;
            int working = 0;
            for (const Entity& entity : m_entities.entities()) {
                if (!entity.alive || entity.kind != EntityKind::Villager) continue;
                if (entity.job == VillagerJob::Lumberjack) ++lumberjacks;
                if (entity.job == VillagerJob::Builder) ++builders;
                if (entity.hasWork) ++working;
            }

            std::printf("[Sim] t=%.0fs hour=%.1f  villagers=%d pop=%d wood=%d food=%d "
                        "beasts=%d wolves=%d working=%d hp=%.0f\n",
                        elapsed, m_time.hour(), m_entities.villagerCount(),
                        m_settlement.population, m_settlement.wood, m_settlement.food,
                        m_entities.animalCount(), m_entities.hostileCount(), working,
                        m_survival.health);
            (void)lumberjacks;
            (void)builders;
        }
    }

    if (war) {
        std::printf("[WarSim] final: blue %d - %d red, winner=%d, soldiers left %d v %d\n",
                    m_entities.teamKills(1), m_entities.teamKills(2), m_warWinner,
                    m_entities.teamAlive(1), m_entities.teamAlive(2));
        shutdown();
        return 0;
    }

    std::printf("[Sim] final: wood=%d food=%d capacity=%d\n",
                m_settlement.wood, m_settlement.food, m_settlement.capacity);

    for (const Entity& entity : m_entities.entities()) {
        if (!entity.alive || entity.kind != EntityKind::Villager) continue;
        std::printf("[Sim] villager %-10s pos=(%.1f, %.1f, %.1f) work=%d step=%d\n",
                    villagerJobName(entity.job), entity.position.x, entity.position.y,
                    entity.position.z, entity.hasWork ? 1 : 0, entity.workStep);
    }

    shutdown();
    return 0;
}

int Game::runSaveTest() {
    if (!init()) {
        std::printf("[Game] initialization failed: %s\n", m_error.c_str());
        return 1;
    }

    m_time.setHour(9.0f);
    m_welcomeTimer = 0.0f;
    m_paused = false;

    const float dt = 1.0f / 30.0f;
    for (int i = 0; i < 30 * 40; ++i) update(dt);

    const std::size_t editsBefore = m_world.edits().size();
    const int woodBefore = m_settlement.wood;
    const int foodBefore = m_settlement.food;
    const int villagersBefore = m_entities.villagerCount();
    const int capacityBefore = m_settlement.capacity;
    const std::size_t entitiesBefore = m_entities.entities().size();
    const glm::vec3 playerBefore = m_player.position;
    const int dayBefore = m_time.day();
    const float hourBefore = m_time.hour();

    const glm::ivec3 samples[] = {
        {120, 33, 152}, {120, 30, 152}, {120, 34, 158}, {134, 34, 152},
        {120, 34, 140}, {126, 36, 152}, {113, 34, 152}, {140, 34, 166},
    };
    constexpr int kSampleCount = static_cast<int>(sizeof(samples) / sizeof(samples[0]));
    std::uint8_t blockBefore[kSampleCount];
    for (int i = 0; i < kSampleCount; ++i) {
        blockBefore[i] = m_world.getBlock(samples[i].x, samples[i].y, samples[i].z);
    }

    if (!savegame::save("savetest.bin", m_world, m_village, m_settlement, m_survival,
                        m_player, m_time, m_entities)) {
        shutdown();
        return 1;
    }

    // Make the live state obviously different so a stale load cannot pass.
    m_world.setBlock(120, 34, 158, 0);
    m_settlement.wood = 0;
    m_settlement.food = 0;
    m_survival.wood = 0;
    m_player.position = glm::vec3(1.0f, 40.0f, 1.0f);
    m_time.setHour(23.0f);

    if (!savegame::load("savetest.bin", m_world, m_village, m_settlement, m_survival,
                        m_player, m_time, m_entities)) {
        shutdown();
        return 1;
    }

    bool ok = true;
    int blockMismatch = 0;
    for (int i = 0; i < kSampleCount; ++i) {
        const std::uint8_t value = m_world.getBlock(samples[i].x, samples[i].y, samples[i].z);
        if (value != blockBefore[i]) {
            ++blockMismatch;
            ok = false;
        }
    }

    const std::size_t editsAfter = m_world.edits().size();
    const bool editsOk = editsAfter == editsBefore;
    const bool woodOk = m_settlement.wood == woodBefore;
    const bool foodOk = m_settlement.food == foodBefore;
    const bool capacityOk = m_settlement.capacity == capacityBefore;
    const bool villagersOk = m_entities.villagerCount() == villagersBefore;
    const bool entitiesOk = m_entities.entities().size() == entitiesBefore;
    const float playerDelta = glm::distance(m_player.position, playerBefore);
    const bool playerOk = playerDelta <= 0.01f;
    const bool dayOk = m_time.day() == dayBefore;
    const bool hourOk = std::abs(m_time.hour() - hourBefore) <= 0.001f;

    ok = editsOk && woodOk && foodOk && capacityOk && villagersOk && entitiesOk &&
         playerOk && dayOk && hourOk && blockMismatch == 0;

    std::printf("[SaveTest] checks: edits=%d wood=%d food=%d capacity=%d villagers=%d "
                "entities=%d player=%.3f day=%d hour=%d blocks=%d\n",
                editsOk ? 1 : 0, woodOk ? 1 : 0, foodOk ? 1 : 0, capacityOk ? 1 : 0,
                villagersOk ? 1 : 0, entitiesOk ? 1 : 0, playerDelta, dayOk ? 1 : 0,
                hourOk ? 1 : 0, blockMismatch);

    std::printf("[SaveTest] edits %zu -> %zu | wood %d -> %d | food %d -> %d | "
                "villagers %d -> %d | entities %zu -> %zu | block mismatches %d\n",
                editsBefore, m_world.edits().size(), woodBefore, m_settlement.wood,
                foodBefore, m_settlement.food, villagersBefore, m_entities.villagerCount(),
                entitiesBefore, m_entities.entities().size(), blockMismatch);
    std::printf("[SaveTest] RESULT: %s\n", ok ? "PASS" : "FAIL");

    shutdown();
    return ok ? 0 : 1;
}

bool Game::init() {
    std::printf("[Game] build: war 2026-11-16 (save v3)\n");
    if (!m_window.init(1280, 720, "Voxel Life - War Build")) {
        m_error = "failed to create the window";
        return false;
    }

    glEnable(GL_MULTISAMPLE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    if (!m_renderer.init(m_error)) return false;
    if (!m_hud.init(m_renderer.atlasTexture(), m_error)) return false;
    if (!m_entityRenderer.init(m_error)) return false;

    glClearColor(0.06f, 0.09f, 0.14f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    m_window.swapBuffers();

    m_world.generate(20261110u);
    m_village = village::build(m_world, 20261110u);
    m_world.remeshAll();
    m_world.beginEditTracking();

    spawnPlayerAtVillage();
    m_entities.setup(m_world, m_village);

    m_settlement.population = m_entities.villagerCount();
    m_survival.wood = 8;
    m_survival.stone = 4;
    m_survival.meat = 3;

    std::printf("\n=== Voxel Life (Milestone 2) ===\n");
    std::printf("WASD move | SPACE jump | CTRL sprint\n");
    std::printf("F fly | LMB mine/attack | RMB place\n");
    std::printf("E eat meat | G recruit villager near plaza\n");
    std::printf("C weapon | X armor | T deposit | J villager job | K guard upgrade\n");
    std::printf("F5 save | F9 load | N +3 hours | B war mode (5v5)\n");
    std::printf("R respawn | F3 debug | H help | ESC pause\n\n");

    return true;
}

void Game::spawnPlayerAtVillage() {
    glm::vec3 spawn = m_village.valid
                          ? m_village.center + glm::vec3(7.0f, 0.0f, 13.0f)
                          : m_world.findSpawn();

    const int h = m_world.surfaceHeight(static_cast<int>(std::floor(spawn.x)),
                                        static_cast<int>(std::floor(spawn.z)));
    if (h > 0) spawn.y = static_cast<float>(h) + 1.02f;

    m_player.position = spawn;
    m_player.velocity = glm::vec3(0.0f);
    m_player.pitch = -6.0f;
    m_player.flying = false;
    m_player.onGround = false;

    const glm::vec3 lookAt = m_village.valid ? m_village.center : spawn + glm::vec3(0.0f, 0.0f, 1.0f);
    const float dx = lookAt.x - spawn.x;
    const float dz = lookAt.z - spawn.z;
    if (std::abs(dx) + std::abs(dz) > 0.01f) {
        m_player.yaw = glm::degrees(std::atan2(dz, dx));
    }
}

void Game::saveGame() {
    const bool ok = savegame::save("voxel_life_save.bin", m_world, m_village, m_settlement,
                                   m_survival, m_player, m_time, m_entities);
    if (ok) {
        addToast("Game saved", glm::vec4(0.70f, 1.0f, 0.78f, 1.0f));
    } else {
        addToast("Save failed - check the console", glm::vec4(1.0f, 0.62f, 0.45f, 1.0f));
    }
}

void Game::loadGame() {
    if (!savegame::load("voxel_life_save.bin", m_world, m_village, m_settlement,
                        m_survival, m_player, m_time, m_entities)) {
        addToast("No save yet - press F5 to save", glm::vec4(1.0f, 0.82f, 0.52f, 1.0f));
        return;
    }

    m_toasts.clear();
    m_damageNumbers.clear();
    m_breakCooldown = 0.0f;
    m_attackCooldown = 0.0f;
    addToast("Game loaded", glm::vec4(0.74f, 0.94f, 1.0f, 1.0f));
}

void Game::buildWarArena() {
    const int cx = static_cast<int>(std::floor(m_warCenter.x));
    const int cz = static_cast<int>(std::floor(m_warCenter.z));
    int ground = m_world.surfaceHeight(cx, cz);
    if (ground <= 0) ground = SEA_LEVEL + 8;

    constexpr int kHalf = 24;
    const std::uint8_t sand = static_cast<std::uint8_t>(BlockId::Sand);
    const std::uint8_t dirt = static_cast<std::uint8_t>(BlockId::Dirt);
    const std::uint8_t cobble = static_cast<std::uint8_t>(BlockId::Cobble);
    const std::uint8_t planks = static_cast<std::uint8_t>(BlockId::Planks);

    // Level a square plaza so the squads fight on even ground.
    for (int dz = -kHalf; dz <= kHalf; ++dz) {
        for (int dx = -kHalf; dx <= kHalf; ++dx) {
            const int x = cx + dx;
            const int z = cz + dz;
            if (x < 1 || z < 1 || x >= WORLD_W - 1 || z >= WORLD_D - 1) continue;

            for (int y = ground + 1; y <= ground + 22; ++y) {
                m_world.setBlockNoDirty(x, y, z, 0);
            }
            for (int y = ground - 3; y < ground; ++y) {
                m_world.setBlockNoDirty(x, y, z, dirt);
            }
            m_world.setBlockNoDirty(x, ground, z, sand);
        }
    }

    // Perimeter wall with alternating battlements.
    for (int dz = -kHalf; dz <= kHalf; ++dz) {
        for (int dx = -kHalf; dx <= kHalf; ++dx) {
            if (std::abs(dx) != kHalf && std::abs(dz) != kHalf) continue;
            const int x = cx + dx;
            const int z = cz + dz;
            for (int y = ground + 1; y <= ground + 4; ++y) {
                m_world.setBlockNoDirty(x, y, z, cobble);
            }
            if (((dx + dz) & 1) == 0) {
                m_world.setBlockNoDirty(x, ground + 5, z, cobble);
            }
        }
    }

    // Cover: mirrored pillars keep both halves of the field fair.
    struct Cover {
        int x;
        int z;
        int height;
    };
    const Cover covers[] = {
        {-10, -10, 3}, {10, -10, 3}, {-10, 10, 3}, {10, 10, 3},
        {-16, 0, 2},   {16, 0, 2},   {0, -15, 2},  {0, 15, 2},
        {-6, 0, 1},    {6, 0, 1},    {0, -7, 1},   {0, 7, 1},
    };
    for (const Cover& cover : covers) {
        const int x = cx + cover.x;
        const int z = cz + cover.z;
        for (int y = ground + 1; y <= ground + cover.height; ++y) {
            m_world.setBlockNoDirty(x, y, z, cobble);
        }
    }

    // Mark each team's spawn pad with planks.
    for (int dz = -4; dz <= 4; ++dz) {
        for (int dx = -2; dx <= 2; ++dx) {
            m_world.setBlockNoDirty(cx - 16 + dx, ground, cz + dz, planks);
            m_world.setBlockNoDirty(cx + 16 + dx, ground, cz + dz, planks);
        }
    }

    m_world.remeshAll();
    std::printf("[War] arena built at (%d, %d) floor y=%d\n", cx, cz, ground);
}

void Game::startWar() {
    if (!m_village.valid) {
        addToast("The village has not been built yet", glm::vec4(1.0f, 0.7f, 0.5f, 1.0f));
        return;
    }

    m_warCenter = m_village.center + glm::vec3(72.0f, 0.0f, 0.0f);
    m_warCenter.x = std::clamp(m_warCenter.x, 28.0f, static_cast<float>(WORLD_W - 28));
    m_warCenter.z = std::clamp(m_warCenter.z, 28.0f, static_cast<float>(WORLD_D - 28));
    m_warCenter.y = m_village.center.y;

    buildWarArena();

    m_warMode = true;
    m_warOver = false;
    m_warWinner = 0;
    m_warWeapon = 0;
    m_bowDraw = 0.0f;
    m_warRespawnTimer = 4.0f;
    m_warDeathCredited = false;
    m_paused = false;
    m_welcomeTimer = 0.0f;
    m_damageNumbers.clear();
    m_shells.clear();
    resetAmmo();

    m_survival.respawn();
    m_entities.beginBattle(m_world, m_warCenter);
    spawnPlayerAtWar();

    addToast("WAR MODE - 5 vs 5, first to 15 kills",
             glm::vec4(1.0f, 0.90f, 0.58f, 1.0f));
    addToast("Q switches sword / bow. LMB attacks.", glm::vec4(0.86f, 0.94f, 1.0f, 1.0f));
}

void Game::stopWar() {
    m_warMode = false;
    m_warOver = false;
    m_warWinner = 0;
    m_warWeapon = 0;
    m_bowDraw = 0.0f;
    m_warRespawnTimer = 4.0f;
    m_warDeathCredited = false;
    m_entities.endBattle();
    m_survival.respawn();
    m_survival.hurtFlash = 0.0f;
    m_shells.clear();
    m_reloadTimer = 0.0f;
    m_reloadGun = -1;
    spawnPlayerAtVillage();
    addToast("Left the war - back in the village",
             glm::vec4(0.86f, 0.94f, 1.0f, 1.0f));
}

void Game::restartWar() {
    m_warOver = false;
    m_warWinner = 0;
    m_warWeapon = 0;
    m_bowDraw = 0.0f;
    m_warRespawnTimer = 4.0f;
    m_warDeathCredited = false;
    m_survival.respawn();
    m_damageNumbers.clear();
    m_shells.clear();
    resetAmmo();
    m_entities.restartBattle(m_world);
    spawnPlayerAtWar();
    addToast("Rematch - first to 15 kills", glm::vec4(1.0f, 0.90f, 0.58f, 1.0f));
}

void Game::spawnPlayerAtWar() {
    glm::vec3 spawn = m_entities.playerSpawn() + glm::vec3(-2.0f, 0.0f, -5.0f);

    const int h = m_world.surfaceHeight(static_cast<int>(std::floor(spawn.x)),
                                        static_cast<int>(std::floor(spawn.z)));
    if (h > 0) spawn.y = static_cast<float>(h) + 1.05f;

    m_player.position = spawn;
    m_player.velocity = glm::vec3(0.0f);
    m_player.flying = false;
    m_player.onGround = false;
    m_player.pitch = -4.0f;
    m_player.yaw = 0.0f; // face the red squad, which is to the east (+x)
}

void Game::handleWarInput(float deltaSeconds) {
    m_attackCooldown = std::max(0.0f, m_attackCooldown - deltaSeconds);

    if (m_window.keyPressed(GLFW_KEY_Q)) {
        m_warWeapon = (m_warWeapon + 1) % 5;
        m_bowDraw = 0.0f;

        char message[96];
        if (m_warWeapon == 0) {
            std::snprintf(message, sizeof(message), "Sword - 26 damage");
        } else if (m_warWeapon == 1) {
            std::snprintf(message, sizeof(message), "Bow - hold LMB to draw");
        } else {
            const GunStats& gun = kGuns[m_warWeapon - 2];
            std::snprintf(message, sizeof(message), "%s - LMB to fire", gun.name);
        }
        addToast(message, glm::vec4(0.86f, 0.94f, 1.0f, 1.0f));
    }

    if (m_warOver) {
        if (m_window.keyPressed(GLFW_KEY_R)) restartWar();
        return;
    }

    if (m_survival.dead) return;

    if (m_window.keyPressed(GLFW_KEY_R)) reloadWeapon();

    m_scoped = (m_warWeapon == 4) && m_window.mouseDown(GLFW_MOUSE_BUTTON_RIGHT);

    if (m_warWeapon == 0) {
        m_bowDraw = 0.0f;
        if (m_window.mouseDown(GLFW_MOUSE_BUTTON_LEFT) && m_attackCooldown <= 0.0f) {
            int index = -1;
            float distance = 0.0f;
            m_attackCooldown = 0.5f;
            m_swingTime = 0.24f;

            if (m_entities.raycast(m_player.eye(), m_player.forward(), 3.4f, index,
                                   distance)) {
                const Entity& target = m_entities.entities()[static_cast<std::size_t>(index)];
                if (target.kind == EntityKind::Soldier && target.team == 2) {
                    const float damage = 26.0f;
                    m_entities.damageEntity(index, damage, m_player.eye(), m_survival,
                                            true, 1);
                    addDamageNumber(target.position + glm::vec3(0.0f, 1.75f, 0.0f),
                                    damage, glm::vec4(1.0f, 0.94f, 0.80f, 1.0f), false);
                    m_hitMarker = 0.18f;
                }
            }
        }
        return;
    }

    if (m_warWeapon >= 2) {
        // Semi-automatic guns: one click, one instant hit.
        const GunStats& gun = kGuns[m_warWeapon - 2];
        const int gunIndex = m_warWeapon - 2;

        if (m_reloadTimer > 0.0f) return;

        if (m_window.mousePressed(GLFW_MOUSE_BUTTON_LEFT) && m_attackCooldown <= 0.0f &&
            m_mag[gunIndex] > 0) {
            --m_mag[gunIndex];
            spawnShell();

            const RayHit blockHit = m_player.raycast(m_world, gun.range);
            int index = -1;
            float distance = 0.0f;
            const bool hitEntity =
                m_entities.raycast(m_player.eye(), m_player.forward(), gun.range, index,
                                   distance);

            m_attackCooldown = gun.cooldown;
            m_swingTime = 0.12f;

            if (hitEntity && (!blockHit.hit || distance < blockHit.distance)) {
                const Entity& target = m_entities.entities()[static_cast<std::size_t>(index)];
                if (target.kind == EntityKind::Soldier && target.team == 2) {
                    m_entities.damageEntity(index, gun.damage, m_player.eye(), m_survival,
                                            true, 1);
                    addDamageNumber(target.position + glm::vec3(0.0f, 1.75f, 0.0f),
                                    gun.damage, glm::vec4(1.0f, 0.90f, 0.62f, 1.0f),
                                    gun.damage >= 90.0f);
                    m_hitMarker = 0.18f;
                }
            }

            // Recoil kicks the view up and recovers on its own.
            m_recoil = std::min(8.0f, m_recoil + gun.recoil);
            m_shake = std::min(1.4f, m_shake + gun.recoil * 0.12f);

            if (m_mag[gunIndex] == 0) reloadWeapon();
        }
        return;
    }

    // Bow: hold to draw, release to loose the arrow.
    if (m_window.mouseDown(GLFW_MOUSE_BUTTON_LEFT)) {
        m_bowDraw = std::min(1.4f, m_bowDraw + deltaSeconds);
    } else if (m_bowDraw > 0.0f) {
        const float power = std::clamp(m_bowDraw / 1.2f, 0.0f, 1.0f);
        m_bowDraw = 0.0f;

        if (power > 0.12f) {
            glm::vec3 dir = m_player.forward();
            const glm::vec3 origin = m_player.eye() + dir * 0.45f -
                                     glm::vec3(0.0f, 0.15f, 0.0f);
            m_entities.spawnArrow(origin, dir, 26.0f + power * 28.0f,
                                  16.0f + power * 22.0f, 1);
            m_attackCooldown = 0.35f;
            m_swingTime = 0.18f;
        }
    }
}

void Game::shutdown() {
    m_entities = EntitySystem{};
    m_world.shutdown();
    m_entityRenderer.shutdown();
    m_hud.destroy();
    m_renderer.shutdown();
    m_window.shutdown();
}

void Game::addToast(const std::string& text, const glm::vec4& color) {
    Toast toast;
    toast.text = text;
    toast.timer = 3.2f;
    toast.color = color;

    m_toasts.push_back(toast);
    if (m_toasts.size() > 4) m_toasts.erase(m_toasts.begin());
}

void Game::addDamageNumber(const glm::vec3& position, float amount, const glm::vec4& color,
                           bool critical) {
    DamageNumber number;
    number.position = position;
    number.maxLife = critical ? 1.05f : 0.85f;
    number.life = number.maxLife;
    number.color = color;
    number.scale = critical ? 2.1f : 1.7f;

    char buffer[32];
    if (critical) {
        std::snprintf(buffer, sizeof(buffer), "%.0f!", amount);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%.0f", amount);
    }
    number.text = buffer;

    m_damageNumbers.push_back(number);
    if (m_damageNumbers.size() > 24) m_damageNumbers.erase(m_damageNumbers.begin());
}

void Game::handleInput(float deltaSeconds) {
    if (m_window.keyPressed(GLFW_KEY_ESCAPE)) {
        m_window.setCursorCaptured(false);
        m_paused = true;
    }

    if (!m_window.cursorCaptured()) {
        if (m_window.mousePressed(GLFW_MOUSE_BUTTON_LEFT)) {
            m_window.setCursorCaptured(true);
            m_paused = false;
        }
        return;
    }

    if (m_window.keyPressed(GLFW_KEY_F3)) m_showDebug = !m_showDebug;
    if (m_window.keyPressed(GLFW_KEY_H)) m_showHelp = !m_showHelp;
    if (m_window.keyPressed(GLFW_KEY_I)) m_showInventory = !m_showInventory;

    if (m_window.keyPressed(GLFW_KEY_B)) {
        if (m_warMode) {
            stopWar();
        } else {
            startWar();
        }
    }

    if (m_warMode) {
        handleWarInput(deltaSeconds);
        return;
    }

    if (m_window.keyPressed(GLFW_KEY_N)) m_time.advanceHours(3.0f);
    if (m_window.keyPressed(GLFW_KEY_F5)) saveGame();
    if (m_window.keyPressed(GLFW_KEY_F9)) loadGame();

    if (m_survival.dead) {
        if (m_window.keyPressed(GLFW_KEY_R)) {
            m_survival.respawn();
            m_survival.wood /= 2;
            m_survival.stone /= 2;
            m_survival.meat = std::max(0, m_survival.meat - 1);
            spawnPlayerAtVillage();
            addToast("You wake up at the village", glm::vec4(1.0f, 0.86f, 0.45f, 1.0f));
        }
        return;
    }

    if (m_window.keyPressed(GLFW_KEY_R)) {
        spawnPlayerAtVillage();
        addToast("Returned to the village");
    }

    for (int i = 0; i < kHotbarCount; ++i) {
        const int key = (i < 9) ? (GLFW_KEY_1 + i) : GLFW_KEY_0;
        if (m_window.keyPressed(key)) m_selectedBlock = i;
    }

    const int scrollSteps = static_cast<int>(m_window.scroll());
    if (scrollSteps != 0) {
        m_selectedBlock = (m_selectedBlock - scrollSteps) % kHotbarCount;
        if (m_selectedBlock < 0) m_selectedBlock += kHotbarCount;
    }

    if (m_window.keyPressed(GLFW_KEY_E)) {
        if (m_survival.eat()) {
            addToast("Ate some meat  (+32 hunger)", glm::vec4(0.72f, 0.95f, 0.62f, 1.0f));
        } else if (m_survival.meat <= 0) {
            addToast("No meat left - hunt a deer or boar", glm::vec4(0.96f, 0.72f, 0.55f, 1.0f));
        }
    }

    if (m_window.keyPressed(GLFW_KEY_C)) {
        if (m_survival.weaponTier >= 2) {
            addToast("Your spear is already the best weapon",
                     glm::vec4(0.86f, 0.90f, 0.96f, 1.0f));
        } else {
            const int stoneCost = m_survival.weaponCostStone();
            const int hideCost = m_survival.weaponCostHide();

            if (m_survival.craftWeapon()) {
                char message[96];
                std::snprintf(message, sizeof(message), "Crafted %s",
                              m_survival.weaponName());
                addToast(message, glm::vec4(0.76f, 0.94f, 1.0f, 1.0f));
            } else if (m_survival.stone < stoneCost) {
                char message[96];
                std::snprintf(message, sizeof(message), "Need %d stone (have %d)",
                              stoneCost, m_survival.stone);
                addToast(message, glm::vec4(1.0f, 0.80f, 0.52f, 1.0f));
            } else {
                char message[96];
                std::snprintf(message, sizeof(message), "Need %d hide (have %d)",
                              hideCost, m_survival.hide);
                addToast(message, glm::vec4(1.0f, 0.80f, 0.52f, 1.0f));
            }
        }
    }

    if (m_window.keyPressed(GLFW_KEY_X)) {
        if (m_survival.armor >= 3) {
            addToast("Your hide armor is fully reinforced",
                     glm::vec4(0.86f, 0.90f, 0.96f, 1.0f));
        } else if (m_survival.craftArmor()) {
            char message[96];
            std::snprintf(message, sizeof(message), "Crafted hide armor (%d/3)",
                          m_survival.armor);
            addToast(message, glm::vec4(0.82f, 0.96f, 0.82f, 1.0f));
        } else {
            char message[96];
            std::snprintf(message, sizeof(message), "Need %d hide (have %d)",
                          m_survival.armorCostHide(), m_survival.hide);
            addToast(message, glm::vec4(1.0f, 0.80f, 0.52f, 1.0f));
        }
    }

    if (m_window.keyPressed(GLFW_KEY_T)) {
        const int woodGiven = std::min(8, m_survival.wood);
        const int meatGiven = (m_survival.meat >= 2) ? 1 : 0;

        if (woodGiven == 0 && meatGiven == 0) {
            addToast("Nothing to deposit - chop wood or hunt meat",
                     glm::vec4(1.0f, 0.82f, 0.52f, 1.0f));
        } else {
            m_survival.wood -= woodGiven;
            m_survival.meat -= meatGiven;
            m_settlement.wood += woodGiven;
            m_settlement.food += meatGiven * 2;

            char message[96];
            std::snprintf(message, sizeof(message), "Deposited %d wood and %d food",
                          woodGiven, meatGiven * 2);
            addToast(message, glm::vec4(0.72f, 1.0f, 0.80f, 1.0f));
        }
    }

    if (m_window.keyPressed(GLFW_KEY_J)) {
        int index = -1;
        float distance = 0.0f;
        if (m_entities.raycast(m_player.eye(), m_player.forward(), 5.0f, index, distance)) {
            Entity& entity = m_entities.entities()[static_cast<std::size_t>(index)];
            if (entity.kind == EntityKind::Villager) {
                entity.job = nextJob(entity.job);
                entity.hasWork = false;
                entity.workStep = 0;
                entity.sleeping = false;

                if (entity.job == VillagerJob::Guard) {
                    entity.maxHealth = 90.0f + static_cast<float>(entity.rank) * 20.0f;
                    entity.health = entity.maxHealth;
                } else {
                    entity.maxHealth = 55.0f;
                    entity.health = std::min(entity.health, 55.0f);
                }

                char message[96];
                std::snprintf(message, sizeof(message), "Villager is now a %s",
                              villagerJobName(entity.job));
                addToast(message, glm::vec4(0.74f, 0.92f, 1.0f, 1.0f));
            } else {
                addToast("Only villagers can take a job", glm::vec4(1.0f, 0.78f, 0.5f, 1.0f));
            }
        } else {
            addToast("Look at a villager to change their job",
                     glm::vec4(1.0f, 0.78f, 0.5f, 1.0f));
        }
    }

    if (m_window.keyPressed(GLFW_KEY_K)) {
        int index = -1;
        float distance = 0.0f;
        if (!m_entities.raycast(m_player.eye(), m_player.forward(), 5.0f, index, distance)) {
            addToast("Look at a guard to upgrade them", glm::vec4(1.0f, 0.80f, 0.52f, 1.0f));
        } else {
            Entity& entity = m_entities.entities()[static_cast<std::size_t>(index)];
            if (entity.kind != EntityKind::Villager || entity.job != VillagerJob::Guard) {
                addToast("Only guards can be upgraded", glm::vec4(1.0f, 0.80f, 0.52f, 1.0f));
            } else if (entity.rank >= 2) {
                addToast("This guard is already elite", glm::vec4(0.86f, 0.90f, 0.96f, 1.0f));
            } else {
                const int stoneCost = 10 + entity.rank * 8;
                const int hideCost = 2 + entity.rank * 2;

                if (m_survival.stone < stoneCost) {
                    char message[96];
                    std::snprintf(message, sizeof(message), "Need %d stone (have %d)",
                                  stoneCost, m_survival.stone);
                    addToast(message, glm::vec4(1.0f, 0.80f, 0.52f, 1.0f));
                } else if (m_survival.hide < hideCost) {
                    char message[96];
                    std::snprintf(message, sizeof(message), "Need %d hide (have %d)",
                                  hideCost, m_survival.hide);
                    addToast(message, glm::vec4(1.0f, 0.80f, 0.52f, 1.0f));
                } else {
                    m_survival.stone -= stoneCost;
                    m_survival.hide -= hideCost;
                    entity.rank += 1;
                    entity.maxHealth += 20.0f;
                    entity.health = entity.maxHealth;

                    char message[96];
                    std::snprintf(message, sizeof(message),
                                  "Guard promoted to Lv %d (+20 HP, +7 dmg)", entity.rank + 1);
                    addToast(message, glm::vec4(0.82f, 0.96f, 1.0f, 1.0f));
                }
            }
        }
    }

    if (m_window.keyPressed(GLFW_KEY_G)) {
        const float distance = glm::length(glm::vec2(m_player.position.x - m_village.center.x,
                                                     m_player.position.z - m_village.center.z));
        if (!m_village.valid || distance > 12.0f) {
            addToast("Stand near the village plaza to recruit", glm::vec4(1.0f, 0.8f, 0.5f, 1.0f));
        } else if (m_entities.recruit(m_world, m_settlement)) {
            addToast("A new villager joins the settlement", glm::vec4(0.7f, 1.0f, 0.7f, 1.0f));
        } else if (m_settlement.population >= m_settlement.capacity) {
            addToast("No free homes - let the builder work", glm::vec4(1.0f, 0.78f, 0.42f, 1.0f));
        } else {
            addToast("Need 8 wood and 4 food in the village store",
                     glm::vec4(1.0f, 0.78f, 0.42f, 1.0f));
        }
    }

    m_breakCooldown -= deltaSeconds;
    m_attackCooldown -= deltaSeconds;

    const RayHit hit = m_player.raycast(m_world, 6.0f);

    if (m_window.mousePressed(GLFW_MOUSE_BUTTON_LEFT) && m_attackCooldown <= 0.0f) {
        int entityIndex = -1;
        float entityDistance = 0.0f;
        const bool entityHit = m_entities.raycast(m_player.eye(), m_player.forward(),
                                                  m_survival.attackReach(), entityIndex,
                                                  entityDistance);

        if (entityHit && (!hit.hit || entityDistance < hit.distance)) {
            const Entity& target = m_entities.entities()[static_cast<std::size_t>(entityIndex)];

            // Hitting a beast from behind deals extra damage.
            glm::vec3 toPlayer(m_player.position.x - target.position.x, 0.0f,
                               m_player.position.z - target.position.z);
            float facingDot = 0.0f;
            const float length = glm::length(toPlayer);
            if (length > 0.001f) {
                toPlayer /= length;
                const glm::vec3 facing(std::sin(target.yaw), 0.0f, std::cos(target.yaw));
                facingDot = glm::dot(facing, toPlayer);
            }

            const float damage = m_survival.attackDamage() * (facingDot < -0.3f ? 1.5f : 1.0f);
            const bool backstab = facingDot < -0.3f;
            m_entities.damageEntity(entityIndex, damage, m_player.eye(), m_survival, true);
            addDamageNumber(target.position + glm::vec3(0.0f, 1.5f, 0.0f), damage,
                            backstab ? glm::vec4(1.0f, 0.76f, 0.30f, 1.0f)
                                     : glm::vec4(1.0f, 0.95f, 0.86f, 1.0f),
                            backstab);
            m_attackCooldown = 0.42f;
            m_hitMarker = 0.18f;
            m_swingTime = 0.24f;
            return;
        }
    }

    if (m_window.mouseDown(GLFW_MOUSE_BUTTON_LEFT) && m_breakCooldown <= 0.0f && hit.hit) {
        const BlockId broken = static_cast<BlockId>(m_world.getBlock(hit.block.x, hit.block.y,
                                                                     hit.block.z));

        if (broken == BlockId::Wood) {
            m_survival.addWood(1);
        } else if (broken == BlockId::Stone || broken == BlockId::Cobble) {
            m_survival.addStone(1);
        } else if (broken == BlockId::Leaves) {
            if (m_survival.meat >= 0) m_survival.addWood(0);
        }

        m_world.setBlock(hit.block.x, hit.block.y, hit.block.z, 0);
        m_breakCooldown = 0.18f;
        m_swingTime = 0.16f;
    }

    if (m_window.mousePressed(GLFW_MOUSE_BUTTON_RIGHT) && hit.hit) {
        const glm::ivec3 target = hit.block + hit.normal;
        if (!m_player.intersectsBlock(target)) {
            m_world.setBlock(target.x, target.y, target.z,
                             static_cast<std::uint8_t>(kHotbar[m_selectedBlock]));
        }
    }
}

void Game::resetAmmo() {
    for (int i = 0; i < 3; ++i) {
        m_mag[i] = kMagSize[i];
        m_reserveAmmo[i] = kReserveSize[i];
    }
    m_reloadGun = -1;
    m_reloadTimer = 0.0f;
}

void Game::reloadWeapon() {
    if (m_warWeapon < 2) return;

    const int gun = m_warWeapon - 2;
    if (m_reloadTimer > 0.0f) return;
    if (m_mag[gun] >= kMagSize[gun] || m_reserveAmmo[gun] <= 0) return;

    m_reloadGun = gun;
    m_reloadTimer = kReloadTime[gun];
}

void Game::spawnShell() {
    const glm::vec3 forward = m_player.forward();
    glm::vec3 right = glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f));
    right = (glm::length(right) > 0.01f) ? glm::normalize(right) : glm::vec3(1.0f, 0.0f, 0.0f);
    const float jitter = std::sin(m_elapsed * 91.7f);

    Shell shell;
    shell.position = m_player.eye() + right * 0.24f + forward * 0.34f -
                     glm::vec3(0.0f, 0.08f, 0.0f);
    shell.velocity = right * (1.5f + 0.5f * jitter) + glm::vec3(0.0f, 1.3f, 0.0f) -
                     forward * 0.35f;
    shell.life = 2.4f;

    if (m_shells.size() >= 64) m_shells.erase(m_shells.begin());
    m_shells.push_back(shell);
}

void Game::update(float deltaSeconds) {
    if (!m_paused) {
        m_elapsed += deltaSeconds;
        m_time.update(deltaSeconds);
        m_welcomeTimer = std::max(0.0f, m_welcomeTimer - deltaSeconds);

        const bool nightNow = (m_time.hour() >= 20.0f || m_time.hour() < 6.0f);
        if (m_wasNight && !nightNow && !m_warMode) {
            char message[128];
            std::snprintf(message, sizeof(message), "Dawn breaks - %d villagers safe, %d wolves left",
                          m_entities.villagerCount(), m_entities.hostileCount());
            addToast(message, glm::vec4(0.82f, 0.96f, 1.0f, 1.0f));
        }
        m_wasNight = nightNow;

        const bool sprinting = m_window.keyDown(GLFW_KEY_LEFT_CONTROL) && !m_player.flying;
        const bool playerAlive = !m_survival.dead;

        if (playerAlive) {
            if (m_warMode) m_player.flying = false;
            m_player.update(deltaSeconds, m_world, m_window);
            if (!m_warMode) m_survival.update(deltaSeconds, sprinting);
        }

        // Soldiers keep fighting whether or not the player is still standing.
        m_entities.update(deltaSeconds, m_world, m_time, m_settlement, m_survival,
                          m_player.position, playerAlive);

        if (m_warMode) {
            if (!m_survival.dead) {
                m_warDeathCredited = false;
                m_warRespawnTimer = 4.0f;
            }

            if (!m_entities.battleActive() && !m_warOver) {
                m_warOver = true;
                m_warWinner = m_entities.battleWinner();

                char message[128];
                const char* result = (m_warWinner == 1) ? "BLUE TEAM WINS"
                                    : (m_warWinner == 2) ? "RED TEAM WINS"
                                                         : "DRAW";
                std::snprintf(message, sizeof(message), "%s   blue %d - %d red",
                              result, m_entities.teamKills(1), m_entities.teamKills(2));
                addToast(message, (m_warWinner == 1) ? glm::vec4(0.62f, 0.82f, 1.0f, 1.0f)
                                                    : (m_warWinner == 2)
                                                          ? glm::vec4(1.0f, 0.66f, 0.60f, 1.0f)
                                                          : glm::vec4(0.94f, 0.94f, 0.94f, 1.0f));
            }

            if (m_entities.battleActive() && m_survival.dead) {
                if (!m_warDeathCredited) {
                    m_warDeathCredited = true;
                    m_entities.creditKill(2);
                }

                m_warRespawnTimer -= deltaSeconds;
                if (m_warRespawnTimer <= 0.0f) {
                    m_survival.respawn();
                    resetAmmo();
                    spawnPlayerAtWar();
                    m_warRespawnTimer = 4.0f;
                    addToast("Back on the field", glm::vec4(0.74f, 0.94f, 1.0f, 1.0f));
                }
            }
        }

        const float taken = m_survival.consumeDamage();
        if (taken > 0.01f) {
            m_shake = std::min(1.4f, m_shake + taken * 0.05f);
            addDamageNumber(m_player.eye() + m_player.forward() * 2.4f +
                                glm::vec3(0.0f, 0.30f, 0.0f),
                            taken, glm::vec4(1.0f, 0.44f, 0.40f, 1.0f), taken >= 14.0f);

            if (m_survival.knockback > 0.0f) {
                glm::vec3 push = m_player.forward();
                push.y = 0.0f;
                if (glm::length(push) > 0.01f) {
                    push = glm::normalize(push);
                    m_player.velocity -= push * m_survival.knockback;
                    m_player.velocity.y = std::max(m_player.velocity.y, 1.4f);
                }
                m_survival.knockback = 0.0f;
            }
        }

        m_shake = std::max(0.0f, m_shake - deltaSeconds * 2.2f);
        m_recoil = std::max(0.0f, m_recoil - deltaSeconds * 18.0f);

        if (m_reloadTimer > 0.0f) {
            m_reloadTimer -= deltaSeconds;
            if (m_reloadTimer <= 0.0f) {
                if (m_reloadGun >= 0) {
                    const int need = kMagSize[m_reloadGun] - m_mag[m_reloadGun];
                    const int take = std::min(need, m_reserveAmmo[m_reloadGun]);
                    m_mag[m_reloadGun] += take;
                    m_reserveAmmo[m_reloadGun] -= take;
                }
                m_reloadGun = -1;
                m_reloadTimer = 0.0f;
            }
        }

        // Spent cartridges tumble, bounce off the ground and fade out.
        for (Shell& shell : m_shells) {
            shell.life -= deltaSeconds;
            shell.velocity.y -= 18.0f * deltaSeconds;
            shell.position += shell.velocity * deltaSeconds;

            const int bx = static_cast<int>(std::floor(shell.position.x));
            const int by = static_cast<int>(std::floor(shell.position.y));
            const int bz = static_cast<int>(std::floor(shell.position.z));
            if (m_world.isSolidBlock(bx, by, bz)) {
                shell.position.y = static_cast<float>(by + 1) + 0.03f;
                shell.velocity.y = std::abs(shell.velocity.y) * 0.35f;
                shell.velocity.x *= 0.5f;
                shell.velocity.z *= 0.5f;
                if (std::abs(shell.velocity.y) < 0.5f) {
                    shell.life = std::min(shell.life, 0.7f);
                }
            }
        }
        m_shells.erase(std::remove_if(m_shells.begin(), m_shells.end(),
                                      [](const Shell& shell) { return shell.life <= 0.0f; }),
                       m_shells.end());
        m_hitMarker = std::max(0.0f, m_hitMarker - deltaSeconds);
        m_swingTime = std::max(0.0f, m_swingTime - deltaSeconds);

        for (DamageNumber& number : m_damageNumbers) {
            number.life -= deltaSeconds;
            number.position.y += deltaSeconds * 1.1f;
        }
        m_damageNumbers.erase(std::remove_if(m_damageNumbers.begin(), m_damageNumbers.end(),
                                             [](const DamageNumber& number) {
                                                 return number.life <= 0.0f;
                                             }),
                              m_damageNumbers.end());

        if (m_survival.dead) {
            m_welcomeTimer = 0.0f;
        }

        for (Toast& toast : m_toasts) toast.timer -= deltaSeconds;
        m_toasts.erase(std::remove_if(m_toasts.begin(), m_toasts.end(),
                                      [](const Toast& toast) { return toast.timer <= 0.0f; }),
                       m_toasts.end());

        const float instantFps = 1.0f / std::max(deltaSeconds, 0.0001f);
        m_fps = (m_fps <= 0.0f) ? instantFps : (m_fps * 0.92f + instantFps * 0.08f);
    }

    m_world.update(m_player.position, 2);
}

void Game::render() {
    const int width = m_window.width();
    const int height = m_window.height();

    glViewport(0, 0, width, height);

    const glm::vec3 horizon = m_time.horizonColor();
    glClearColor(horizon.r, horizon.g, horizon.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    const float fov = glm::radians(m_scoped ? 22.0f : 72.0f);
    const glm::mat4 projection = glm::perspective(fov, aspect, 0.08f, 320.0f);
    glm::mat4 view = m_player.view();
    if (m_recoil > 0.01f) {
        view = glm::rotate(view, glm::radians(m_recoil), glm::vec3(1.0f, 0.0f, 0.0f));
    }
    if (m_shake > 0.001f) {
        const float amount = m_shake * 0.075f;
        view = glm::translate(view, glm::vec3(std::sin(m_elapsed * 93.0f) * amount,
                                              std::cos(m_elapsed * 71.0f) * amount, 0.0f));
    }
    const glm::mat4 viewProjection = projection * view;

    m_frustum.update(viewProjection);

    const glm::vec3 forward = m_player.forward();
    const glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f)));
    const glm::vec3 up = glm::normalize(glm::cross(right, forward));

    m_renderer.setTime(m_elapsed);
    m_renderer.drawSky(m_player.eye(), forward, right, up,
                       std::tan(fov * 0.5f), aspect, m_time);
    m_renderer.drawWorld(m_world, m_player.eye(), viewProjection, m_time, m_frustum);

    m_entityRenderer.begin();
    m_entities.render(m_entityRenderer, m_player.eye());

    for (const Shell& shell : m_shells) {
        m_entityRenderer.addBox(glm::translate(glm::mat4(1.0f), shell.position),
                                glm::vec3(0.05f, 0.05f, 0.05f),
                                static_cast<int>(Tex::Bone),
                                glm::vec3(0.94f, 0.78f, 0.32f));
    }

    m_entityRenderer.flush(viewProjection, m_player.eye(), m_time.sunDirection(),
                           m_time.sunColor(), m_time.ambientColor(), m_time.horizonColor(),
                           kFogStart, kFogEnd);

    const RayHit hit = m_player.raycast(m_world, 6.0f);
    if (hit.hit && !m_survival.dead) m_renderer.drawHighlight(hit.block, viewProjection);

    // First-person tool. Depth is cleared so it always sits in front of the world.
    if (!m_survival.dead && !m_scoped) {
        glClear(GL_DEPTH_BUFFER_BIT);
        m_entityRenderer.begin();
        drawViewmodel(view);
        glDisable(GL_DEPTH_TEST);
        m_entityRenderer.flush(viewProjection, m_player.eye(), m_time.sunDirection(),
                               glm::max(m_time.sunColor(), glm::vec3(0.30f)),
                               glm::max(m_time.ambientColor(), glm::vec3(0.58f)),
                               m_time.horizonColor(), 300.0f, 400.0f);
        glEnable(GL_DEPTH_TEST);
    }

    m_viewProjection = viewProjection;
    drawHud();
}

void Game::drawViewmodel(const glm::mat4& view) {
    const glm::mat4 camera = glm::inverse(view);
    constexpr float kSwingDuration = 0.24f;

    const float progress = (m_swingTime > 0.0f)
                               ? 1.0f - std::clamp(m_swingTime / kSwingDuration, 0.0f, 1.0f)
                               : 1.0f;
    const float swing = (m_swingTime > 0.0f) ? std::sin(progress * 3.14159265f) : 0.0f;
    const float bob = std::sin(m_elapsed * 2.2f) * 0.010f;

    glm::mat4 root = glm::translate(camera, glm::vec3(0.40f - swing * 0.05f,
                                                     -0.34f + bob - swing * 0.07f,
                                                     -1.00f + swing * 0.07f));
    root = glm::rotate(root, glm::radians(-swing * 72.0f), glm::vec3(1.0f, 0.0f, 0.0f));
    root = glm::rotate(root, glm::radians(10.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    root = glm::scale(root, glm::vec3(0.90f));

    const glm::vec3 tint(1.0f);
    const int skin = static_cast<int>(Tex::Skin);
    const int wood = static_cast<int>(Tex::LogSide);
    const int stone = static_cast<int>(Tex::Stone);

    // Hand gripping the tool.
    m_entityRenderer.addBox(glm::translate(root, glm::vec3(0.0f, -0.01f, 0.02f)),
                            glm::vec3(0.15f, 0.15f, 0.22f), skin, tint);

    if (m_warMode) {
        const int bone = static_cast<int>(Tex::Bone);

        // Pull the war weapons slightly down and to the right so they cover
        // less of the crosshair.
        root = glm::translate(root, glm::vec3(0.06f, -0.05f, 0.0f));
        root = glm::scale(root, glm::vec3(0.82f));

        if (m_warWeapon == 0) {
            // Short sword: wooden grip, stone guard and blade.
            m_entityRenderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.02f, -0.13f)),
                                    glm::vec3(0.07f, 0.07f, 0.26f), wood, tint);
            m_entityRenderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.02f, -0.02f)),
                                    glm::vec3(0.10f, 0.10f, 0.06f), stone, tint);
            m_entityRenderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.02f, -0.28f)),
                                    glm::vec3(0.22f, 0.055f, 0.055f), stone, tint);
            m_entityRenderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.045f, -0.60f)),
                                    glm::vec3(0.07f, 0.03f, 0.58f), stone,
                                    glm::vec3(1.10f));
            m_entityRenderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.045f, -0.92f)),
                                    glm::vec3(0.05f, 0.028f, 0.10f), stone,
                                    glm::vec3(1.18f));
        } else if (m_warWeapon == 1) {
            // Bow: two limbs, a string that pulls back while drawing, and an arrow.
            const float draw = std::clamp(m_bowDraw / 1.2f, 0.0f, 1.0f);

            // Turn the bow so its profile faces the camera.
            const glm::mat4 bowRoot =
                glm::rotate(root, glm::radians(70.0f), glm::vec3(0.0f, 1.0f, 0.0f));

            m_entityRenderer.addBox(glm::translate(bowRoot, glm::vec3(0.0f, 0.02f, -0.54f)),
                                    glm::vec3(0.075f, 0.24f, 0.075f), wood, tint);

            const glm::mat4 upper = glm::translate(bowRoot, glm::vec3(0.0f, 0.15f, -0.54f));
            m_entityRenderer.addBox(
                upper * glm::rotate(glm::mat4(1.0f), glm::radians(-15.0f),
                                    glm::vec3(1.0f, 0.0f, 0.0f)) *
                    glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.17f, 0.0f)),
                glm::vec3(0.06f, 0.40f, 0.06f), wood, tint);

            const glm::mat4 lower = glm::translate(bowRoot, glm::vec3(0.0f, -0.11f, -0.54f));
            m_entityRenderer.addBox(
                lower * glm::rotate(glm::mat4(1.0f), glm::radians(15.0f),
                                    glm::vec3(1.0f, 0.0f, 0.0f)) *
                    glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.17f, 0.0f)),
                glm::vec3(0.06f, 0.40f, 0.06f), wood, tint);

            m_entityRenderer.addBox(
                glm::translate(bowRoot, glm::vec3(0.0f, 0.02f, -0.55f + draw * 0.15f)),
                glm::vec3(0.016f, 0.66f, 0.016f), bone, tint);

            if (draw > 0.02f || m_attackCooldown > 0.0f) {
                m_entityRenderer.addBox(
                    glm::translate(root, glm::vec3(0.0f, 0.02f, -0.86f)),
                    glm::vec3(0.03f, 0.03f, 0.60f), wood, tint);
                m_entityRenderer.addBox(
                    glm::translate(root, glm::vec3(0.0f, 0.02f, -1.16f)),
                    glm::vec3(0.05f, 0.05f, 0.09f), stone, tint);
            }
        } else {
            // Guns: pistol, assault rifle and sniper.
            const int gun = m_warWeapon - 2;
            const glm::vec3 metal(0.66f);

            if (gun == 0) {
                m_entityRenderer.addBox(
                    glm::translate(root, glm::vec3(0.0f, -0.10f, -0.40f)),
                    glm::vec3(0.10f, 0.24f, 0.12f), wood, tint);
                m_entityRenderer.addBox(
                    glm::translate(root, glm::vec3(0.0f, 0.03f, -0.58f)),
                    glm::vec3(0.09f, 0.10f, 0.34f), stone, metal);
                m_entityRenderer.addBox(
                    glm::translate(root, glm::vec3(0.0f, 0.03f, -0.77f)),
                    glm::vec3(0.05f, 0.05f, 0.10f), stone, metal);
            } else if (gun == 1) {
                m_entityRenderer.addBox(
                    glm::translate(root, glm::vec3(0.0f, -0.09f, -0.42f)),
                    glm::vec3(0.09f, 0.22f, 0.12f), wood, tint);
                m_entityRenderer.addBox(
                    glm::translate(root, glm::vec3(0.0f, 0.00f, -0.62f)),
                    glm::vec3(0.10f, 0.12f, 0.50f), stone, metal);
                m_entityRenderer.addBox(
                    glm::translate(root, glm::vec3(0.0f, -0.14f, -0.55f)),
                    glm::vec3(0.08f, 0.18f, 0.10f), wood, tint);
                m_entityRenderer.addBox(
                    glm::translate(root, glm::vec3(0.0f, 0.02f, -0.97f)),
                    glm::vec3(0.045f, 0.045f, 0.26f), stone, metal);
                m_entityRenderer.addBox(
                    glm::translate(root, glm::vec3(0.0f, -0.02f, -0.22f)),
                    glm::vec3(0.08f, 0.10f, 0.24f), wood, tint);
            } else {
                m_entityRenderer.addBox(
                    glm::translate(root, glm::vec3(0.0f, -0.08f, -0.42f)),
                    glm::vec3(0.09f, 0.20f, 0.12f), wood, tint);
                m_entityRenderer.addBox(
                    glm::translate(root, glm::vec3(0.0f, 0.00f, -0.66f)),
                    glm::vec3(0.10f, 0.11f, 0.55f), stone, metal);
                m_entityRenderer.addBox(
                    glm::translate(root, glm::vec3(0.0f, 0.02f, -1.15f)),
                    glm::vec3(0.045f, 0.045f, 0.50f), stone, metal);
                m_entityRenderer.addBox(
                    glm::translate(root, glm::vec3(0.0f, 0.14f, -0.62f)),
                    glm::vec3(0.07f, 0.07f, 0.34f), stone, glm::vec3(0.52f));
                m_entityRenderer.addBox(
                    glm::translate(root, glm::vec3(0.0f, 0.14f, -0.45f)),
                    glm::vec3(0.09f, 0.09f, 0.06f), stone, glm::vec3(0.52f));
            }
        }
        return;
    }

    switch (m_survival.weaponTier) {
        case 0: {
            m_entityRenderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.02f, -0.16f)),
                                    glm::vec3(0.15f, 0.16f, 0.20f), skin, tint);
            m_entityRenderer.addBox(glm::translate(root, glm::vec3(0.0f, -0.06f, -0.25f)),
                                    glm::vec3(0.13f, 0.08f, 0.06f), skin,
                                    glm::vec3(0.94f));
            break;
        }
        case 1: {
            m_entityRenderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.05f, -0.20f)),
                                    glm::vec3(0.05f, 0.05f, 0.62f), wood, tint);
            m_entityRenderer.addBox(glm::translate(root, glm::vec3(0.06f, 0.05f, -0.47f)),
                                    glm::vec3(0.24f, 0.13f, 0.06f), stone, tint);
            m_entityRenderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.05f, -0.41f)),
                                    glm::vec3(0.075f, 0.075f, 0.06f), stone,
                                    glm::vec3(0.78f));
            break;
        }
        default: {
            m_entityRenderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.06f, -0.34f)),
                                    glm::vec3(0.05f, 0.05f, 1.02f), wood, tint);
            m_entityRenderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.06f, -0.89f)),
                                    glm::vec3(0.065f, 0.065f, 0.22f), stone, tint);
            m_entityRenderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.06f, -0.73f)),
                                    glm::vec3(0.075f, 0.075f, 0.07f), stone,
                                    glm::vec3(0.80f));
            break;
        }
    }
}

void Game::drawCrosshair(float width, float height) {
    const bool hitting = m_hitMarker > 0.0f;
    const glm::vec4 color = hitting ? glm::vec4(1.0f, 0.42f, 0.38f, 0.98f)
                                    : glm::vec4(1.0f, 1.0f, 1.0f, 0.85f);
    const float arm = hitting ? 13.0f : 10.0f;
    m_hud.rect(width * 0.5f - arm, height * 0.5f - 1.0f, arm * 2.0f, 2.0f, color);
    m_hud.rect(width * 0.5f - 1.0f, height * 0.5f - arm, 2.0f, arm * 2.0f, color);
}

void Game::drawEntityInfo(float width, float height) {
    int index = -1;
    float distance = 0.0f;
    if (!m_entities.raycast(m_player.eye(), m_player.forward(), 6.0f, index, distance)) return;
    if (index < 0 || index >= static_cast<int>(m_entities.entities().size())) return;

    const Entity& entity = m_entities.entities()[static_cast<std::size_t>(index)];
    if (!entity.alive) return;

    char label[128];
    if (entity.kind == EntityKind::Villager) {
        if (entity.job == VillagerJob::Guard && entity.rank > 0) {
            std::snprintf(label, sizeof(label), "Villager - Guard Lv %d", entity.rank + 1);
        } else {
            std::snprintf(label, sizeof(label), "Villager - %s", villagerJobName(entity.job));
        }
    } else if (entity.kind == EntityKind::Soldier) {
        std::snprintf(label, sizeof(label), "%s %s",
                      (entity.team == 2) ? "Red" : "Blue",
                      (entity.role == 1) ? "Archer" : "Swordsman");
    } else {
        std::snprintf(label, sizeof(label), "%s", entityKindName(entity.kind));
    }

    glm::vec4 color(0.92f, 0.96f, 1.0f, 0.95f);
    if (entity.kind == EntityKind::Soldier) {
        color = (entity.team == 2) ? glm::vec4(1.0f, 0.66f, 0.62f, 1.0f)
                                   : glm::vec4(0.64f, 0.84f, 1.0f, 1.0f);
    } else if (entity.hostile) {
        color = glm::vec4(1.0f, 0.70f, 0.64f, 1.0f);
    } else if (entity.kind != EntityKind::Villager) {
        color = glm::vec4(0.82f, 0.96f, 0.78f, 1.0f);
    }

    char health[64];
    std::snprintf(health, sizeof(health), "HP %d / %d", static_cast<int>(std::ceil(entity.health)),
                  static_cast<int>(std::ceil(entity.maxHealth)));

    const float labelWidth = m_hud.textWidth(label, 1.4f);
    m_hud.text((width - labelWidth) * 0.5f, height * 0.5f + 16.0f, 1.4f, color, label);

    const float healthWidth = m_hud.textWidth(health, 1.15f);
    m_hud.text((width - healthWidth) * 0.5f, height * 0.5f + 34.0f, 1.15f,
               glm::vec4(0.86f, 0.90f, 0.94f, 0.92f), health);

    const char* hint = (entity.kind == EntityKind::Villager)
                           ? ((entity.job == VillagerJob::Guard) ? "J  job    K  upgrade"
                                                                 : "J  change job")
                           : ((entity.kind == EntityKind::Soldier) ? "LMB  strike"
                                                                   : "LMB  attack");
    const float hintWidth = m_hud.textWidth(hint, 1.05f);
    m_hud.text((width - hintWidth) * 0.5f, height * 0.5f + 50.0f, 1.05f,
               glm::vec4(0.74f, 0.82f, 0.88f, 0.85f), hint);
}

void Game::drawDamageNumbers(float width, float height) {
    for (const DamageNumber& number : m_damageNumbers) {
        const glm::vec4 clip = m_viewProjection * glm::vec4(number.position, 1.0f);
        if (clip.w <= 0.01f) continue;

        const glm::vec3 ndc = glm::vec3(clip) / clip.w;
        if (std::abs(ndc.x) > 1.0f || std::abs(ndc.y) > 1.0f) continue;

        const float x = (ndc.x * 0.5f + 0.5f) * width;
        const float y = (1.0f - (ndc.y * 0.5f + 0.5f)) * height;
        const float fade = std::clamp(number.life / number.maxLife, 0.0f, 1.0f);
        const float scale = number.scale * (0.78f + 0.22f * fade);
        glm::vec4 color = number.color;
        color.a *= fade;

        const float textWidth = m_hud.textWidth(number.text, scale);
        m_hud.text(x - textWidth * 0.5f, y, scale, color, number.text);
    }
}

void Game::drawStatusBars(float width, float height) {
    const float x = 20.0f;
    const float y = height - 118.0f;
    const float barWidth = 210.0f;
    const float barHeight = 16.0f;

    auto bar = [&](float offsetY, float fraction, const glm::vec4& fill, const std::string& label) {
        m_hud.rect(x, y + offsetY, barWidth, barHeight, glm::vec4(0.0f, 0.0f, 0.0f, 0.52f));
        m_hud.rect(x + 2.0f, y + offsetY + 2.0f, (barWidth - 4.0f) * std::clamp(fraction, 0.0f, 1.0f),
                   barHeight - 4.0f, fill);
        m_hud.text(x + 8.0f, y + offsetY + 2.0f, 1.2f, glm::vec4(1.0f), label);
    };

    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "HP %d", static_cast<int>(std::ceil(m_survival.health)));
    bar(0.0f, m_survival.health / Survival::MAX_HEALTH,
        glm::vec4(0.82f, 0.24f, 0.26f, 0.92f), buffer);

    std::snprintf(buffer, sizeof(buffer), "Food %d", static_cast<int>(std::ceil(m_survival.hunger)));
    bar(22.0f, m_survival.hunger / 100.0f,
        glm::vec4(0.88f, 0.62f, 0.22f, 0.92f), buffer);

    // Resources.
    const float iconY = y - 30.0f;
    const float iconSize = 20.0f;

    m_hud.icon(x, iconY, iconSize, static_cast<int>(Tex::LogSide), glm::vec4(1.0f));
    std::snprintf(buffer, sizeof(buffer), "%d", m_survival.wood);
    m_hud.text(x + iconSize + 4.0f, iconY + 3.0f, 1.2f, glm::vec4(1.0f), buffer);

    m_hud.icon(x + 62.0f, iconY, iconSize, static_cast<int>(Tex::Stone), glm::vec4(1.0f));
    std::snprintf(buffer, sizeof(buffer), "%d", m_survival.stone);
    m_hud.text(x + 62.0f + iconSize + 4.0f, iconY + 3.0f, 1.2f, glm::vec4(1.0f), buffer);

    m_hud.icon(x + 124.0f, iconY, iconSize, static_cast<int>(Tex::Meat), glm::vec4(1.0f));
    std::snprintf(buffer, sizeof(buffer), "%d", m_survival.meat);
    m_hud.text(x + 124.0f + iconSize + 4.0f, iconY + 3.0f, 1.2f, glm::vec4(1.0f), buffer);

    m_hud.icon(x + 186.0f, iconY, iconSize, static_cast<int>(Tex::FurBrown), glm::vec4(1.0f));
    std::snprintf(buffer, sizeof(buffer), "%d", m_survival.hide);
    m_hud.text(x + 186.0f + iconSize + 4.0f, iconY + 3.0f, 1.2f, glm::vec4(1.0f), buffer);

    std::snprintf(buffer, sizeof(buffer), "%s   Armor %d/3",
                  m_survival.weaponName(), m_survival.armor);
    m_hud.text(x, y - 52.0f, 1.2f, glm::vec4(0.84f, 0.92f, 1.0f, 0.95f), buffer);

    (void)width;
}

void Game::drawInfoPanel() {
    char buffer[192];

    m_hud.rect(12.0f, 12.0f, 360.0f, 116.0f, glm::vec4(0.0f, 0.0f, 0.0f, 0.40f));
    m_hud.text(24.0f, 18.0f, 2.0f, glm::vec4(1.0f, 1.0f, 0.82f, 1.0f), "Voxel Life");
    m_hud.text(24.0f, 44.0f, 1.6f, glm::vec4(0.90f, 0.95f, 1.0f, 1.0f), m_time.clockText());

    std::snprintf(buffer, sizeof(buffer), "XYZ  %.1f  %.1f  %.1f%s",
                  m_player.position.x, m_player.position.y, m_player.position.z,
                  m_player.flying ? "  [FLY]" : "");
    m_hud.text(24.0f, 68.0f, 1.45f, glm::vec4(0.82f, 0.90f, 0.98f, 1.0f), buffer);

    std::snprintf(buffer, sizeof(buffer), "Seed %u   FPS %.0f",
                  m_world.seed(), m_fps);
    m_hud.text(24.0f, 90.0f, 1.3f, glm::vec4(0.70f, 0.78f, 0.88f, 1.0f), buffer);
    m_hud.text(258.0f, 91.0f, 1.05f, glm::vec4(0.62f, 0.72f, 0.84f, 0.92f),
               "war build 11-16");

    if (m_showDebug) {
        std::snprintf(buffer, sizeof(buffer), "entities %d",
                      static_cast<int>(m_entities.entities().size()));
        m_hud.text(24.0f, 108.0f, 1.2f, glm::vec4(0.66f, 0.74f, 0.84f, 1.0f), buffer);
    }
}

void Game::drawVillagePanel() {
    char buffer[192];

    m_hud.rect(12.0f, 136.0f, 360.0f, 92.0f, glm::vec4(0.02f, 0.05f, 0.03f, 0.42f));
    m_hud.text(24.0f, 142.0f, 1.55f, glm::vec4(0.78f, 1.0f, 0.78f, 1.0f), "Village");

    std::snprintf(buffer, sizeof(buffer), "%d villagers   %d capacity   %d beasts",
                  m_entities.villagerCount(), m_settlement.capacity,
                  m_entities.animalCount() - m_entities.hostileCount());    m_hud.text(24.0f, 166.0f, 1.3f, glm::vec4(0.86f, 0.94f, 0.86f, 1.0f), buffer);

    std::snprintf(buffer, sizeof(buffer), "store: %d wood   %d food",
                  m_settlement.wood, m_settlement.food);
    m_hud.text(24.0f, 186.0f, 1.3f, glm::vec4(0.86f, 0.92f, 0.82f, 1.0f), buffer);

    m_hud.text(24.0f, 204.0f, 1.15f, glm::vec4(0.72f, 0.80f, 0.72f, 1.0f),
               "G recruit   T deposit   J job");
}

void Game::drawHotbar(float width, float height) {
    constexpr float slot = 46.0f;
    constexpr float gap = 4.0f;
    const float totalWidth = kHotbarCount * slot + (kHotbarCount - 1) * gap;
    const float x0 = (width - totalWidth) * 0.5f;
    const float y0 = height - slot - 16.0f;

    for (int i = 0; i < kHotbarCount; ++i) {
        const float x = x0 + static_cast<float>(i) * (slot + gap);
        m_hud.rect(x, y0, slot, slot, glm::vec4(0.0f, 0.0f, 0.0f, 0.42f));

        if (i == m_selectedBlock) {
            const glm::vec4 border(1.0f, 0.90f, 0.42f, 0.95f);
            m_hud.rect(x - 2.0f, y0 - 2.0f, slot + 4.0f, 3.0f, border);
            m_hud.rect(x - 2.0f, y0 + slot - 1.0f, slot + 4.0f, 3.0f, border);
            m_hud.rect(x - 2.0f, y0 - 2.0f, 3.0f, slot + 4.0f, border);
            m_hud.rect(x + slot - 1.0f, y0 - 2.0f, 3.0f, slot + 4.0f, border);
        }

        const int layer = blockDef(kHotbar[i]).texTop;
        m_hud.icon(x + 7.0f, y0 + 7.0f, slot - 14.0f, layer, glm::vec4(1.0f));
    }

    const char* name = blockDisplayName(kHotbar[m_selectedBlock]);
    const float textWidth = m_hud.textWidth(name, 1.9f);
    m_hud.text((width - textWidth) * 0.5f, y0 - 26.0f, 1.9f,
               glm::vec4(1.0f, 1.0f, 1.0f, 0.95f), name);
}

void Game::drawToasts(float width, float height) {
    (void)height;
    float y = 28.0f;

    for (const Toast& toast : m_toasts) {
        const float alpha = std::clamp(toast.timer / 0.6f, 0.0f, 1.0f);
        const float textWidth = m_hud.textWidth(toast.text, 1.5f);
        const float x = (width - textWidth) * 0.5f;

        m_hud.rect(x - 10.0f, y - 4.0f, textWidth + 20.0f, 24.0f,
                   glm::vec4(0.0f, 0.0f, 0.0f, 0.44f * alpha));
        m_hud.text(x, y, 1.5f, withAlpha(toast.color, alpha), toast.text);
        y += 30.0f;
    }
}

void Game::drawDeathOverlay(float width, float height) {
    m_hud.rect(0.0f, 0.0f, width, height, glm::vec4(0.28f, 0.02f, 0.02f, 0.68f));

    auto centeredText = [&](float y, float scale, const glm::vec4& color, const std::string& value) {
        const float textWidth = m_hud.textWidth(value, scale);
        m_hud.text((width - textWidth) * 0.5f, y, scale, color, value);
    };

    centeredText(height * 0.38f, 5.0f, glm::vec4(1.0f, 0.88f, 0.86f, 1.0f), "YOU DIED");
    centeredText(height * 0.50f, 1.9f, glm::vec4(1.0f, 0.94f, 0.90f, 1.0f),
                 "Press R to return to the village");
    centeredText(height * 0.56f, 1.5f, glm::vec4(0.92f, 0.86f, 0.80f, 1.0f),
                 "You will drop half of your wood and stone");
}

void Game::drawWarHud(float width, float height) {
    char buffer[160];

    // Scoreboard across the top.
    const float panelW = 440.0f;
    const float panelX = (width - panelW) * 0.5f;
    m_hud.rect(panelX, 10.0f, panelW, 74.0f, glm::vec4(0.03f, 0.05f, 0.09f, 0.58f));

    std::snprintf(buffer, sizeof(buffer), "BLUE  %d", m_entities.teamKills(1));
    m_hud.text(panelX + 18.0f, 18.0f, 2.1f, glm::vec4(0.56f, 0.78f, 1.0f, 1.0f), buffer);

    std::snprintf(buffer, sizeof(buffer), "%d  RED", m_entities.teamKills(2));
    const float redWidth = m_hud.textWidth(buffer, 2.1f);
    m_hud.text(panelX + panelW - 18.0f - redWidth, 18.0f, 2.1f,
               glm::vec4(1.0f, 0.60f, 0.56f, 1.0f), buffer);

    {
        const char* versus = "vs";
        const float versusWidth = m_hud.textWidth(versus, 1.6f);
        m_hud.text(panelX + (panelW - versusWidth) * 0.5f, 23.0f, 1.6f,
                   glm::vec4(0.86f, 0.88f, 0.92f, 0.80f), versus);
    }

    const int totalSeconds = std::max(0, static_cast<int>(std::ceil(m_entities.battleTimeLeft())));
    const int blueAlive = m_entities.teamAlive(1) + (m_survival.dead ? 0 : 1);
    std::snprintf(buffer, sizeof(buffer), "%d:%02d    alive %d v %d    first to 15",
                  totalSeconds / 60, totalSeconds % 60, blueAlive,
                  m_entities.teamAlive(2));
    m_hud.text(panelX + 18.0f, 48.0f, 1.3f, glm::vec4(0.82f, 0.88f, 0.96f, 0.95f), buffer);

    // Player health and stamina.
    const float barX = 20.0f;
    const float barY = height - 82.0f;
    const float barWidth = 230.0f;
    const float barHeight = 16.0f;

    auto bar = [&](float offsetY, float fraction, const glm::vec4& fill,
                   const std::string& label) {
        m_hud.rect(barX, barY + offsetY, barWidth, barHeight,
                   glm::vec4(0.0f, 0.0f, 0.0f, 0.52f));
        m_hud.rect(barX + 2.0f, barY + offsetY + 2.0f,
                   (barWidth - 4.0f) * std::clamp(fraction, 0.0f, 1.0f),
                   barHeight - 4.0f, fill);
        m_hud.text(barX + 8.0f, barY + offsetY + 2.0f, 1.2f, glm::vec4(1.0f), label);
    };

    std::snprintf(buffer, sizeof(buffer), "HP %d", static_cast<int>(std::ceil(m_survival.health)));
    bar(0.0f, m_survival.health / Survival::MAX_HEALTH,
        glm::vec4(0.82f, 0.24f, 0.26f, 0.92f), buffer);

    std::snprintf(buffer, sizeof(buffer), "STA %d", static_cast<int>(std::ceil(m_survival.stamina)));
    bar(22.0f, m_survival.stamina / 100.0f, glm::vec4(0.28f, 0.62f, 0.86f, 0.92f), buffer);

    // Weapon hint under the crosshair.
    auto centered = [&](float y, float scale, const glm::vec4& color, const std::string& value) {
        const float textWidth = m_hud.textWidth(value, scale);
        m_hud.text((width - textWidth) * 0.5f, y, scale, color, value);
    };

    char weaponBuffer[128];
    if (m_warWeapon == 0) {
        std::snprintf(weaponBuffer, sizeof(weaponBuffer), "Sword  -  LMB slash  -  Q: next");
    } else if (m_warWeapon == 1) {
        std::snprintf(weaponBuffer, sizeof(weaponBuffer),
                      "Bow  -  hold LMB to draw  -  Q: next");
    } else {
        const GunStats& gun = kGuns[m_warWeapon - 2];
        const int gunIndex = m_warWeapon - 2;
        std::snprintf(weaponBuffer, sizeof(weaponBuffer),
                      "%s  %d / %d  -  LMB fire  -  R reload  -  Q: next", gun.name,
                      m_mag[gunIndex], m_reserveAmmo[gunIndex]);
    }
    centered(height - 46.0f, 1.5f, glm::vec4(0.94f, 0.96f, 1.0f, 0.95f), weaponBuffer);

    if (m_reloadTimer > 0.0f && m_reloadGun >= 0) {
        const float total = kReloadTime[m_reloadGun];
        const float progress = std::clamp(1.0f - m_reloadTimer / total, 0.0f, 1.0f);
        const float meterW = 220.0f;
        const float meterX = (width - meterW) * 0.5f;
        m_hud.rect(meterX, height - 30.0f, meterW, 8.0f,
                   glm::vec4(0.0f, 0.0f, 0.0f, 0.55f));
        m_hud.rect(meterX + 1.0f, height - 29.0f, (meterW - 2.0f) * progress, 6.0f,
                   glm::vec4(0.94f, 0.94f, 0.90f, 0.95f));
        centered(height - 62.0f, 1.2f, glm::vec4(0.96f, 0.92f, 0.72f, 1.0f), "Reloading...");
    }

    if (m_warWeapon == 1 && m_bowDraw > 0.0f) {
        const float draw = std::clamp(m_bowDraw / 1.2f, 0.0f, 1.0f);
        const float meterW = 220.0f;
        const float meterX = (width - meterW) * 0.5f;
        m_hud.rect(meterX, height - 30.0f, meterW, 8.0f,
                   glm::vec4(0.0f, 0.0f, 0.0f, 0.55f));
        m_hud.rect(meterX + 1.0f, height - 29.0f, (meterW - 2.0f) * draw, 6.0f,
                   glm::vec4(0.96f, 0.86f, 0.42f, 0.95f));
    }
}

void Game::drawWarDeathOverlay(float width, float height) {
    m_hud.rect(0.0f, 0.0f, width, height, glm::vec4(0.28f, 0.02f, 0.02f, 0.58f));

    auto centered = [&](float y, float scale, const glm::vec4& color, const std::string& value) {
        const float textWidth = m_hud.textWidth(value, scale);
        m_hud.text((width - textWidth) * 0.5f, y, scale, color, value);
    };

    centered(height * 0.38f, 4.6f, glm::vec4(1.0f, 0.86f, 0.84f, 1.0f), "DOWN");
    char buffer[96];
    std::snprintf(buffer, sizeof(buffer), "Respawning in %.1fs",
                  std::max(0.0f, m_warRespawnTimer));
    centered(height * 0.50f, 1.9f, glm::vec4(1.0f, 0.94f, 0.90f, 1.0f), buffer);
}

void Game::drawWarResult(float width, float height) {
    m_hud.rect(0.0f, 0.0f, width, height, glm::vec4(0.0f, 0.0f, 0.0f, 0.62f));

    auto centered = [&](float y, float scale, const glm::vec4& color, const std::string& value) {
        const float textWidth = m_hud.textWidth(value, scale);
        m_hud.text((width - textWidth) * 0.5f, y, scale, color, value);
    };

    const char* title = "DRAW";
    glm::vec4 color(0.94f, 0.94f, 0.94f, 1.0f);
    if (m_warWinner == 1) {
        title = "VICTORY";
        color = glm::vec4(0.60f, 0.84f, 1.0f, 1.0f);
    } else if (m_warWinner == 2) {
        title = "DEFEAT";
        color = glm::vec4(1.0f, 0.58f, 0.54f, 1.0f);
    }

    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "Blue %d  -  %d Red", m_entities.teamKills(1),
                  m_entities.teamKills(2));

    centered(height * 0.32f, 5.2f, color, title);
    centered(height * 0.46f, 2.1f, glm::vec4(0.94f, 0.96f, 1.0f, 1.0f), buffer);
    centered(height * 0.56f, 1.6f, glm::vec4(0.86f, 0.90f, 0.96f, 0.95f),
             "R  rematch        B  leave war mode");
}

void Game::drawInventory(float width, float height) {
    constexpr float panelW = 540.0f;
    constexpr float panelH = 330.0f;
    const float x = (width - panelW) * 0.5f;
    const float y = (height - panelH) * 0.5f;

    m_hud.rect(0.0f, 0.0f, width, height, glm::vec4(0.0f, 0.0f, 0.0f, 0.35f));
    m_hud.rect(x, y, panelW, panelH, glm::vec4(0.04f, 0.06f, 0.10f, 0.94f));
    m_hud.rect(x, y, panelW, 34.0f, glm::vec4(0.10f, 0.16f, 0.24f, 0.96f));

    m_hud.text(x + 16.0f, y + 9.0f, 1.7f, glm::vec4(1.0f, 0.94f, 0.74f, 1.0f), "Backpack");
    m_hud.text(x + panelW - 96.0f, y + 11.0f, 1.2f, glm::vec4(0.72f, 0.80f, 0.92f, 1.0f),
               "I  close");

    struct Slot {
        int texture;
        int count;
        const char* label;
    };
    const Slot slots[] = {
        {static_cast<int>(Tex::LogSide), m_survival.wood, "Wood"},
        {static_cast<int>(Tex::Stone), m_survival.stone, "Stone"},
        {static_cast<int>(Tex::Meat), m_survival.meat, "Meat"},
        {static_cast<int>(Tex::FurBrown), m_survival.hide, "Hide"},
    };

    constexpr float cell = 118.0f;
    constexpr float gap = 12.0f;
    const float startX = x + (panelW - (cell * 4.0f + gap * 3.0f)) * 0.5f;
    const float top = y + 50.0f;

    char buffer[128];
    for (int i = 0; i < 4; ++i) {
        const float sx = startX + static_cast<float>(i) * (cell + gap);
        m_hud.rect(sx, top, cell, 78.0f, glm::vec4(0.0f, 0.0f, 0.0f, 0.45f));
        m_hud.icon(sx + 8.0f, top + 8.0f, 40.0f, slots[i].texture, glm::vec4(1.0f));
        std::snprintf(buffer, sizeof(buffer), "x %d", slots[i].count);
        m_hud.text(sx + 54.0f, top + 12.0f, 1.7f, glm::vec4(1.0f), buffer);
        m_hud.text(sx + 8.0f, top + 54.0f, 1.2f, glm::vec4(0.82f, 0.88f, 0.96f, 1.0f),
                   slots[i].label);
    }

    float ty = top + 96.0f;
    std::snprintf(buffer, sizeof(buffer), "Weapon: %s    Armor %d/3",
                  m_survival.weaponName(), m_survival.armor);
    m_hud.text(x + 20.0f, ty, 1.4f, glm::vec4(0.90f, 0.94f, 1.0f, 1.0f), buffer);
    ty += 28.0f;

    if (m_warMode) {
        std::snprintf(buffer, sizeof(buffer), "Equipped in war: %s", warWeaponName(m_warWeapon));
        m_hud.text(x + 20.0f, ty, 1.35f, glm::vec4(1.0f, 0.90f, 0.66f, 1.0f), buffer);
        ty += 26.0f;

        for (int g = 0; g < 3; ++g) {
            std::snprintf(buffer, sizeof(buffer), "%s    %d / %d", kGuns[g].name,
                          m_mag[g], m_reserveAmmo[g]);
            m_hud.text(x + 20.0f, ty, 1.25f, glm::vec4(0.82f, 0.90f, 0.98f, 1.0f), buffer);
            ty += 22.0f;
        }
    } else {
        m_hud.text(x + 20.0f, ty, 1.25f, glm::vec4(0.82f, 0.90f, 0.98f, 1.0f),
                   "Press B to carry these into the war arena");
    }
}

void Game::drawHud() {
    const int width = m_window.width();
    const int height = m_window.height();
    const float widthF = static_cast<float>(width);
    const float heightF = static_cast<float>(height);

    m_hud.begin(width, height);

    const glm::ivec3 eyeBlock(static_cast<int>(std::floor(m_player.eye().x)),
                              static_cast<int>(std::floor(m_player.eye().y)),
                              static_cast<int>(std::floor(m_player.eye().z)));
    if (m_world.isWaterBlock(eyeBlock.x, eyeBlock.y, eyeBlock.z)) {
        m_hud.rect(0.0f, 0.0f, widthF, heightF, glm::vec4(0.05f, 0.22f, 0.42f, 0.34f));
    }

    if (m_survival.hurtFlash > 0.0f) {
        m_hud.rect(0.0f, 0.0f, widthF, heightF,
                   glm::vec4(0.62f, 0.04f, 0.04f, std::min(0.42f, m_survival.hurtFlash * 0.5f)));
    }

    if (m_scoped) {
        const float cx = widthF * 0.5f;
        const float cy = heightF * 0.5f;
        const float radius = std::min(widthF, heightF) * 0.34f;
        const glm::vec4 black(0.0f, 0.0f, 0.0f, 0.94f);

        m_hud.rect(0.0f, 0.0f, widthF, cy - radius, black);
        m_hud.rect(0.0f, cy + radius, widthF, heightF - (cy + radius), black);
        m_hud.rect(0.0f, cy - radius, cx - radius, radius * 2.0f, black);
        m_hud.rect(cx + radius, cy - radius, widthF - (cx + radius), radius * 2.0f, black);

        const glm::vec4 reticle(0.04f, 0.05f, 0.04f, 0.95f);
        m_hud.rect(cx - radius + 10.0f, cy - 1.0f, radius - 38.0f, 2.0f, reticle);
        m_hud.rect(cx + 28.0f, cy - 1.0f, radius - 38.0f, 2.0f, reticle);
        m_hud.rect(cx - 1.0f, cy - radius + 10.0f, 2.0f, radius - 38.0f, reticle);
        m_hud.rect(cx - 1.0f, cy + 28.0f, 2.0f, radius - 38.0f, reticle);
        m_hud.rect(cx - 3.0f, cy - 3.0f, 6.0f, 6.0f, reticle);
    } else {
        drawCrosshair(widthF, heightF);
    }

    drawDamageNumbers(widthF, heightF);
    if (!m_survival.dead && !m_paused && !m_scoped) drawEntityInfo(widthF, heightF);
    drawInfoPanel();

    if (m_warMode) {
        drawWarHud(widthF, heightF);
    } else {
        drawVillagePanel();
        drawStatusBars(widthF, heightF);
        drawHotbar(widthF, heightF);
    }

    drawToasts(widthF, heightF);

    if (m_showHelp && (!m_survival.dead || m_warMode)) {
        const float panelX = widthF - 292.0f;
        m_hud.rect(panelX, 12.0f, 280.0f, 316.0f, glm::vec4(0.0f, 0.0f, 0.0f, 0.36f));
        const glm::vec4 color(0.86f, 0.91f, 0.98f, 1.0f);
        const float tx = panelX + 14.0f;
        float ty = 20.0f;

        if (m_warMode) {
            m_hud.text(tx, ty, 1.45f, glm::vec4(1.0f, 0.90f, 0.60f, 1.0f), "WAR MODE"); ty += 22.0f;
            m_hud.text(tx, ty, 1.3f, color, "LMB   attack / draw / fire"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "Q     cycle weapon (5)"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "RMB   scope (sniper)"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "R     rematch (after battle)"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "B     leave war mode"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "WASD move   SPACE jump"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "CTRL  sprint   F3 debug"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "I     backpack"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "ESC   pause");
        } else {
            m_hud.text(tx, ty, 1.3f, color, "LMB   mine / attack"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "RMB   place block"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "E     eat meat"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "C     upgrade weapon"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "X     craft hide armor"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "T     deposit to village"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "G     recruit villager"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "J     change villager job"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "K     upgrade guard"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "N     skip 3 hours"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "B     start war mode"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "F5 save   F9 load"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "F     fly   SPACE jump"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "R     respawn"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "I     backpack   F3 debug   H help"); ty += 20.0f;
            m_hud.text(tx, ty, 1.3f, color, "ESC pause");
        }
    }

    if (m_welcomeTimer > 0.0f) {
        const float alpha = std::clamp(m_welcomeTimer / 1.4f, 0.0f, 1.0f);
        auto centeredText = [&](float y, float scale, const glm::vec4& color, const std::string& value) {
            const float textWidth = m_hud.textWidth(value, scale);
            m_hud.text((widthF - textWidth) * 0.5f, y, scale, color, value);
        };

        centeredText(heightF * 0.22f, 4.0f, glm::vec4(1.0f, 1.0f, 0.90f, alpha), "Voxel Life");
        centeredText(heightF * 0.22f + 44.0f, 1.9f, glm::vec4(0.90f, 0.95f, 1.0f, alpha),
                     "Protect the village. Grow the settlement.");
    }

    if (m_paused && !m_survival.dead) {
        m_hud.rect(0.0f, 0.0f, widthF, heightF, glm::vec4(0.0f, 0.0f, 0.0f, 0.55f));
        auto centeredText = [&](float y, float scale, const glm::vec4& color, const std::string& value) {
            const float textWidth = m_hud.textWidth(value, scale);
            m_hud.text((widthF - textWidth) * 0.5f, y, scale, color, value);
        };

        centeredText(heightF * 0.42f, 4.0f, glm::vec4(1.0f), "PAUSED");
        centeredText(heightF * 0.52f, 1.8f, glm::vec4(0.85f, 0.90f, 1.0f, 1.0f), "Click to resume");
    }

    if (m_warMode) {
        if (m_survival.dead && !m_warOver) drawWarDeathOverlay(widthF, heightF);
        if (m_warOver) drawWarResult(widthF, heightF);
    } else if (m_survival.dead) {
        drawDeathOverlay(widthF, heightF);
    }

    if (m_showInventory) drawInventory(widthF, heightF);

    m_hud.end();
}
