#include "game/Game.h"

#include <glad/glad.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <vector>

namespace {

constexpr float kFogStart = 72.0f;
constexpr float kFogEnd = 190.0f;

// 枪的属性：名字、伤害、冷却、射程、后坐力
struct GunStats {
    const char* name;
    float damage;
    float cooldown;
    float range;
    float recoil;
};

// 三把枪：手枪、AK-47、狙击
constexpr GunStats kGuns[] = {
    {"Pistol", 34.0f, 0.32f, 55.0f, 0.8f},
    {"AK-47", 25.0f, 0.12f, 90.0f, 1.1f},
    {"Sniper", 110.0f, 1.15f, 200.0f, 3.2f},
};

constexpr int kMagSize[3] = {12, 30, 5};   // 弹匣容量
constexpr int kReserveSize[3] = {48, 90, 10}; // 备弹初始
constexpr float kReloadTime[3] = {1.1f, 1.6f, 2.2f}; // 各枪换弹时间

// 按武器编号返回名字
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

// 保持颜色 RGB，只改透明度
glm::vec4 withAlpha(const glm::vec4& color, float alpha) {
    return glm::vec4(color.r, color.g, color.b, alpha);
}

} // namespace

// 核心：初始化 → 循环（读输入、更新、渲染、换缓冲）→ 退出清理
int Game::run() {
    if (!init()) {
        std::printf("[Game] initialization failed: %s\n", m_error.c_str());
        return 1;
    }

    setvbuf(stdout, nullptr, _IONBF, 0); // 关闭 stdout 缓冲，日志立刻输出

    double lastTime = glfwGetTime();

    while (!m_window.shouldClose()) {
        m_window.poll(); // 读输入事件

        const double now = glfwGetTime();
        float dt = static_cast<float>(now - lastTime); // 距上一帧秒数
        lastTime = now;
        if (dt <= 0.0f) dt = 1.0f / 60.0f;
        dt = std::min(dt, 0.1f); // 限制最大步长，避免卡顿跳变

        handleInput(dt);
        update(dt);
        render();

        m_window.swapBuffers(); // 显示新画面
    }

    shutdown();
    return 0;
}

// 核心：建窗口、开 OpenGL 状态、初始化各子系统、生成世界并开战
bool Game::init() {
    std::printf("[Game] war-only build\n");

    if (!m_window.init(1280, 720, "Voxel Life - War Arena")) {
        m_error = "failed to create the window";
        return false;
    }

    glEnable(GL_MULTISAMPLE); // 抗锯齿
    glEnable(GL_DEPTH_TEST);  // 深度测试
    glEnable(GL_CULL_FACE);   // 背面剔除

    if (!m_renderer.init(m_error)) return false;
    if (!m_hud.init(m_renderer.atlasTexture(), m_error)) return false;
    if (!m_entityRenderer.init(m_error)) return false;

    glClearColor(0.06f, 0.09f, 0.14f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    m_window.swapBuffers();

    m_warCenter = glm::vec3(static_cast<float>(WORLD_W / 2), 0.0f,
                            static_cast<float>(WORLD_D / 2));

    m_world.generate(20261218u); // 按种子生成世界
    buildArena();                 // 平整场地
    m_world.remeshAll();          // 全部区块建网格

    startBattle(); // 开战

    std::printf("\n=== Voxel Life - War Arena ===\n");
    std::printf("WASD move | SPACE jump | CTRL sprint\n");
    std::printf("Q cycle weapon | LMB attack / fire | RMB scope (sniper)\n");
    std::printf("R reload | R rematch after battle | F3 debug | H help | ESC pause\n\n");

    return true;
}

void Game::shutdown() {
    m_entities = EntitySystem{};
    m_world.shutdown();
    m_entityRenderer.shutdown();
    m_hud.destroy();
    m_renderer.shutdown();
    m_window.shutdown();
}

// 核心：平整一块广场，四周砌石墙，摆放掩体和两队出生木板
void Game::buildArena() {
    const int cx = static_cast<int>(std::floor(m_warCenter.x));
    const int cz = static_cast<int>(std::floor(m_warCenter.z));
    int ground = m_world.surfaceHeight(cx, cz);
    if (ground <= 0) ground = SEA_LEVEL + 8;

    constexpr int kHalf = 24; // 场地半宽
    const std::uint8_t sand = static_cast<std::uint8_t>(BlockId::Sand);
    const std::uint8_t dirt = static_cast<std::uint8_t>(BlockId::Dirt);
    const std::uint8_t cobble = static_cast<std::uint8_t>(BlockId::Cobble);
    const std::uint8_t planks = static_cast<std::uint8_t>(BlockId::Planks);

    // 把方块垫高削平，两队在平地上打
    for (int dz = -kHalf; dz <= kHalf; ++dz) {
        for (int dx = -kHalf; dx <= kHalf; ++dx) {
            const int x = cx + dx;
            const int z = cz + dz;
            if (x < 1 || z < 1 || x >= WORLD_W - 1 || z >= WORLD_D - 1) continue;

            for (int y = ground + 1; y <= ground + 22; ++y) {
                m_world.setBlockNoDirty(x, y, z, 0); // 清掉上方多余方块
            }
            for (int y = ground - 3; y < ground; ++y) {
                m_world.setBlockNoDirty(x, y, z, dirt); // 下面填泥土
            }
            m_world.setBlockNoDirty(x, ground, z, sand); // 表层沙地
        }
    }

    // 四周围墙，带交错垛口
    for (int dz = -kHalf; dz <= kHalf; ++dz) {
        for (int dx = -kHalf; dx <= kHalf; ++dx) {
            if (std::abs(dx) != kHalf && std::abs(dz) != kHalf) continue;
            const int x = cx + dx;
            const int z = cz + dz;
            for (int y = ground + 1; y <= ground + 4; ++y) {
                m_world.setBlockNoDirty(x, y, z, cobble);
            }
            if (((dx + dz) & 1) == 0) {
                m_world.setBlockNoDirty(x, ground + 5, z, cobble); // 垛口
            }
        }
    }

    // 对称摆放石掩体，保证两边公平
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

    // 两队出生点铺木板标记
    for (int dz = -4; dz <= 4; ++dz) {
        for (int dx = -2; dx <= 2; ++dx) {
            m_world.setBlockNoDirty(cx - 16 + dx, ground, cz + dz, planks);
            m_world.setBlockNoDirty(cx + 16 + dx, ground, cz + dz, planks);
        }
    }

    std::printf("[War] arena built at (%d, %d) floor y=%d\n", cx, cz, ground);
}

// 核心：重置对战状态，回血、开战、放玩家，弹出开场提示
void Game::startBattle() {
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

    addToast("WAR MODE - 5 vs 5, first to 15 kills", glm::vec4(1.0f, 0.90f, 0.58f, 1.0f));
    addToast("Q switches weapon. LMB attacks.", glm::vec4(0.86f, 0.94f, 1.0f, 1.0f));
}

void Game::restartBattle() {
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

// 核心：把玩家放到蓝队出生点，贴地，面向红队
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
    m_player.yaw = 0.0f; // 朝东 (+x) 的红队
}

// 核心：ESC 释放鼠标并暂停；点左键重新锁定；切换调试/帮助开关
void Game::handleInput(float deltaSeconds) {
    if (m_window.keyPressed(GLFW_KEY_ESCAPE)) {
        m_window.setCursorCaptured(false);
        m_paused = true;
    }

    if (!m_window.cursorCaptured()) { // 鼠标未锁定时，点左键回到游戏
        if (m_window.mousePressed(GLFW_MOUSE_BUTTON_LEFT)) {
            m_window.setCursorCaptured(true);
            m_paused = false;
        }
        return;
    }

    if (m_window.keyPressed(GLFW_KEY_F3)) m_showDebug = !m_showDebug;
    if (m_window.keyPressed(GLFW_KEY_H)) m_showHelp = !m_showHelp;

    handleWarInput(deltaSeconds);
}

// 核心：按当前武器处理攻击/开火/拉弓/换弹/切枪
void Game::handleWarInput(float deltaSeconds) {
    m_attackCooldown = std::max(0.0f, m_attackCooldown - deltaSeconds);

    if (m_window.keyPressed(GLFW_KEY_Q)) { // Q 循环切五种武器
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

    if (m_warOver) { // 结束后 R 重开
        if (m_window.keyPressed(GLFW_KEY_R)) restartBattle();
        return;
    }

    if (m_survival.dead) return;

    if (m_window.keyPressed(GLFW_KEY_R)) reloadWeapon();

    m_scoped = (m_warWeapon == 4) && m_window.mouseDown(GLFW_MOUSE_BUTTON_RIGHT); // 狙击右键开镜

    if (m_warWeapon == 0) { // 近战剑：近身挥砍
        m_bowDraw = 0.0f;
        if (m_window.mouseDown(GLFW_MOUSE_BUTTON_LEFT) && m_attackCooldown <= 0.0f) {
            int index = -1;
            float distance = 0.0f;
            m_attackCooldown = 0.5f;
            m_swingTime = 0.24f;

            if (m_entities.raycast(m_player.eye(), m_player.forward(), 3.4f, index,
                                   distance)) { // 短距离射线命中敌人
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

    if (m_warWeapon >= 2) { // 枪械：左键开火
        const GunStats& gun = kGuns[m_warWeapon - 2];
        const int gunIndex = m_warWeapon - 2;

        if (m_reloadTimer > 0.0f) return; // 换弹中不能开火

        if (m_window.mousePressed(GLFW_MOUSE_BUTTON_LEFT) && m_attackCooldown <= 0.0f &&
            m_mag[gunIndex] > 0) {
            --m_mag[gunIndex];
            spawnShell();

            const RayHit blockHit = m_player.raycast(m_world, gun.range); // 先打向方块
            int index = -1;
            float distance = 0.0f;
            const bool hitEntity = // 再打向实体
                m_entities.raycast(m_player.eye(), m_player.forward(), gun.range, index,
                                   distance);

            m_attackCooldown = gun.cooldown;
            m_swingTime = 0.12f;

            // 打到实体且比方块更近，才算命中敌人
            if (hitEntity && (!blockHit.hit || distance < blockHit.distance)) {
                const Entity& target = m_entities.entities()[static_cast<std::size_t>(index)];
                if (target.kind == EntityKind::Soldier && target.team == 2) {
                    m_entities.damageEntity(index, gun.damage, m_player.eye(), m_survival,
                                            true, 1);
                    addDamageNumber(target.position + glm::vec3(0.0f, 1.75f, 0.0f),
                                    gun.damage, glm::vec4(1.0f, 0.90f, 0.62f, 1.0f),
                                    gun.damage >= 90.0f); // 高伤害暴击
                    m_hitMarker = 0.18f;
                }
            }

            m_recoil = std::min(8.0f, m_recoil + gun.recoil); // 后坐力
            m_shake = std::min(1.4f, m_shake + gun.recoil * 0.12f); // 镜头震动

            if (m_mag[gunIndex] == 0) reloadWeapon(); // 打空自动换弹
        }
        return;
    }

    // 弓：按住拉弓，松手放箭，力度决定速度和伤害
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

void Game::resetAmmo() {
    for (int i = 0; i < 3; ++i) {
        m_mag[i] = kMagSize[i];
        m_reserveAmmo[i] = kReserveSize[i];
    }
    m_reloadGun = -1;
    m_reloadTimer = 0.0f;
}

// 核心：非近战武器才换弹；弹匣未满且有备弹，进入换弹计时
void Game::reloadWeapon() {
    if (m_warWeapon < 2) return;

    const int gun = m_warWeapon - 2;
    if (m_reloadTimer > 0.0f) return;
    if (m_mag[gun] >= kMagSize[gun] || m_reserveAmmo[gun] <= 0) return;

    m_reloadGun = gun;
    m_reloadTimer = kReloadTime[gun];
}

// 核心：在枪口附近生成一枚向右后方飞出、带随机抖动的弹壳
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

    if (m_shells.size() >= 64) m_shells.erase(m_shells.begin()); // 上限 64 枚
    m_shells.push_back(shell);
}

// 核心：更新时间/玩家/实体/胜负/死亡复活/伤害击退/换弹/弹壳/数字提示/帧率
void Game::update(float deltaSeconds) {
    if (!m_paused) {
        m_elapsed += deltaSeconds;
        m_time.update(deltaSeconds);
        m_survival.update(deltaSeconds);
        m_welcomeTimer = std::max(0.0f, m_welcomeTimer - deltaSeconds);

        const bool playerAlive = !m_survival.dead;

        if (playerAlive) {
            m_player.update(deltaSeconds, m_world, m_window);
        }

        m_entities.update(deltaSeconds, m_world, m_survival, m_player.position, playerAlive);

        // 实体系统判定战斗结束 → 记下胜方和提示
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
                                : (m_warWinner == 2) ? glm::vec4(1.0f, 0.66f, 0.60f, 1.0f)
                                                     : glm::vec4(0.94f, 0.94f, 0.94f, 1.0f));
        }

        // 玩家死亡：记红队一杀，倒计时后复活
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

        // 取出本帧累计伤害，加震动和伤害数字，施加击退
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

        // 换弹倒计时结束后补满弹匣、扣备弹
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

        // 弹壳受重力滚动，撞方块反弹，超时移除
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

        // 伤害数字上浮并消退
        for (DamageNumber& number : m_damageNumbers) {
            number.life -= deltaSeconds;
            number.position.y += deltaSeconds * 1.1f;
        }
        m_damageNumbers.erase(std::remove_if(m_damageNumbers.begin(), m_damageNumbers.end(),
                                             [](const DamageNumber& number) {
                                                 return number.life <= 0.0f;
                                             }),
                              m_damageNumbers.end());

        // 提示消息计时消退
        for (Toast& toast : m_toasts) toast.timer -= deltaSeconds;
        m_toasts.erase(std::remove_if(m_toasts.begin(), m_toasts.end(),
                                      [](const Toast& toast) { return toast.timer <= 0.0f; }),
                       m_toasts.end());

        const float instantFps = 1.0f / std::max(deltaSeconds, 0.0001f);
        m_fps = (m_fps <= 0.0f) ? instantFps : (m_fps * 0.92f + instantFps * 0.08f); // 平滑帧率
    }

    m_world.update(m_player.position, 2); // 分批重建附近脏区块
}

// 核心：算相机矩阵（含后坐/震动）→ 画天空/世界/实体/弹壳/高亮/武器/界面
void Game::render() {
    const int width = m_window.width();
    const int height = m_window.height();

    glViewport(0, 0, width, height);

    const glm::vec3 horizon = m_time.horizonColor();
    glClearColor(horizon.r, horizon.g, horizon.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    const float fov = glm::radians(m_scoped ? 22.0f : 72.0f); // 开镜视野变窄
    const glm::mat4 projection = glm::perspective(fov, aspect, 0.08f, 320.0f);
    glm::mat4 view = m_player.view();
    if (m_recoil > 0.01f) { // 后坐力把相机向上抬
        view = glm::rotate(view, glm::radians(m_recoil), glm::vec3(1.0f, 0.0f, 0.0f));
    }
    if (m_shake > 0.001f) { // 镜头随机抖动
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

    // 实体和弹壳先攒起来，一次性画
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

    const RayHit hit = m_player.raycast(m_world, 6.0f); // 指向方块的高亮框
    if (hit.hit && !m_survival.dead) m_renderer.drawHighlight(hit.block, viewProjection);

    // 第一人称武器：清掉深度，保证永远在世界前面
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

// 核心：在相机坐标系里拼出当前武器的第一人称模型，带挥动和走路摆动
void Game::drawViewmodel(const glm::mat4& view) {
    const glm::mat4 camera = glm::inverse(view);
    constexpr float kSwingDuration = 0.24f;

    const float progress = (m_swingTime > 0.0f)
                               ? 1.0f - std::clamp(m_swingTime / kSwingDuration, 0.0f, 1.0f)
                               : 1.0f;
    const float swing = (m_swingTime > 0.0f) ? std::sin(progress * 3.14159265f) : 0.0f; // 挥动弧度
    const float bob = std::sin(m_elapsed * 2.2f) * 0.010f; // 走路上下晃动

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
    const int bone = static_cast<int>(Tex::Bone);

    // 握武器的手
    m_entityRenderer.addBox(glm::translate(root, glm::vec3(0.0f, -0.01f, 0.02f)),
                            glm::vec3(0.15f, 0.15f, 0.22f), skin, tint);

    root = glm::translate(root, glm::vec3(0.06f, -0.05f, 0.0f));
    root = glm::scale(root, glm::vec3(0.82f));

    if (m_warWeapon == 0) { // 短剑：木柄、石护手、石刃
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
    } else if (m_warWeapon == 1) { // 弓：上下弓臂、弓弦、搭上的箭
        const float draw = std::clamp(m_bowDraw / 1.2f, 0.0f, 1.0f);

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
            glm::vec3(0.016f, 0.66f, 0.016f), bone, tint); // 弓弦随拉弓后移

        if (draw > 0.02f || m_attackCooldown > 0.0f) { // 搭箭
            m_entityRenderer.addBox(
                glm::translate(root, glm::vec3(0.0f, 0.02f, -0.86f)),
                glm::vec3(0.03f, 0.03f, 0.60f), wood, tint);
            m_entityRenderer.addBox(
                glm::translate(root, glm::vec3(0.0f, 0.02f, -1.16f)),
                glm::vec3(0.05f, 0.05f, 0.09f), stone, tint);
        }
    } else { // 枪械：手枪 / AK / 狙击
        const int gun = m_warWeapon - 2;
        const glm::vec3 metal(0.66f);

        if (gun == 0) { // 手枪
            m_entityRenderer.addBox(
                glm::translate(root, glm::vec3(0.0f, -0.10f, -0.40f)),
                glm::vec3(0.10f, 0.24f, 0.12f), wood, tint);
            m_entityRenderer.addBox(
                glm::translate(root, glm::vec3(0.0f, 0.03f, -0.58f)),
                glm::vec3(0.09f, 0.10f, 0.34f), stone, metal);
            m_entityRenderer.addBox(
                glm::translate(root, glm::vec3(0.0f, 0.03f, -0.77f)),
                glm::vec3(0.05f, 0.05f, 0.10f), stone, metal);
        } else if (gun == 1) { // AK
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
        } else { // 狙击（带瞄准镜）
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
}

// 核心：画屏幕中心准星，命中时变红变大
void Game::drawCrosshair(float width, float height) {
    const bool hitting = m_hitMarker > 0.0f;
    const glm::vec4 color = hitting ? glm::vec4(1.0f, 0.42f, 0.38f, 0.98f)
                                    : glm::vec4(1.0f, 1.0f, 1.0f, 0.85f);
    const float arm = hitting ? 13.0f : 10.0f;
    m_hud.rect(width * 0.5f - arm, height * 0.5f - 1.0f, arm * 2.0f, 2.0f, color);
    m_hud.rect(width * 0.5f - 1.0f, height * 0.5f - arm, 2.0f, arm * 2.0f, color);
}

// 核心：把世界坐标的伤害数字投影到屏幕上，按生命时间淡化
void Game::drawDamageNumbers(float width, float height) {
    for (const DamageNumber& number : m_damageNumbers) {
        const glm::vec4 clip = m_viewProjection * glm::vec4(number.position, 1.0f);
        if (clip.w <= 0.01f) continue;

        const glm::vec3 ndc = glm::vec3(clip) / clip.w; // 除以 w 得归一化坐标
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

// 核心：左上角信息面板：标题、时间、坐标、实体数和帧率
void Game::drawInfoPanel() {
    char buffer[192];

    m_hud.rect(12.0f, 12.0f, 360.0f, 92.0f, glm::vec4(0.0f, 0.0f, 0.0f, 0.40f));
    m_hud.text(24.0f, 18.0f, 2.0f, glm::vec4(1.0f, 1.0f, 0.82f, 1.0f), "War Arena");
    m_hud.text(24.0f, 44.0f, 1.6f, glm::vec4(0.90f, 0.95f, 1.0f, 1.0f), m_time.clockText());

    std::snprintf(buffer, sizeof(buffer), "XYZ  %.1f  %.1f  %.1f",
                  m_player.position.x, m_player.position.y, m_player.position.z);
    m_hud.text(24.0f, 68.0f, 1.45f, glm::vec4(0.82f, 0.90f, 0.98f, 1.0f), buffer);

    if (m_showDebug) {
        std::snprintf(buffer, sizeof(buffer), "entities %d   FPS %.0f",
                      static_cast<int>(m_entities.entities().size()), m_fps);
        m_hud.text(24.0f, 86.0f, 1.2f, glm::vec4(0.66f, 0.74f, 0.84f, 1.0f), buffer);
    }
}

// 核心：顶部比分板、血条、武器/弹药、换弹和拉弓进度条
void Game::drawWarHud(float width, float height) {
    char buffer[160];

    // 顶部比分板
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

    // 玩家血条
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

    // 准星下方的武器提示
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

    // 换弹进度条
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

    // 拉弓力度条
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

// 核心：死亡红屏遮罩，显示 "DOWN" 和复活倒计时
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

// 核心：结算遮罩，显示胜利/失败/平局和比分，提示按 R 重开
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
             "R  rematch");
}

// 核心：自上而下排列当前未消失的提示消息，带背景和淡入淡出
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

// 核心：汇总所有界面层——受击红屏、准星/开镜、数字、面板、比分、提示、帮助、开场、暂停、结算
void Game::drawHud() {
    const int width = m_window.width();
    const int height = m_window.height();
    const float widthF = static_cast<float>(width);
    const float heightF = static_cast<float>(height);

    m_hud.begin(width, height);

    if (m_survival.hurtFlash > 0.0f) { // 受击红屏
        m_hud.rect(0.0f, 0.0f, widthF, heightF,
                   glm::vec4(0.62f, 0.04f, 0.04f, std::min(0.42f, m_survival.hurtFlash * 0.5f)));
    }

    if (m_scoped) { // 狙击开镜：四周黑遮罩 + 十字瞄具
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
    drawInfoPanel();
    drawWarHud(widthF, heightF);
    drawToasts(widthF, heightF);

    if (m_showHelp && !m_survival.dead) { // 右上角帮助面板
        const float panelX = widthF - 292.0f;
        m_hud.rect(panelX, 12.0f, 280.0f, 236.0f, glm::vec4(0.0f, 0.0f, 0.0f, 0.36f));
        const glm::vec4 color(0.86f, 0.91f, 0.98f, 1.0f);
        const float tx = panelX + 14.0f;
        float ty = 20.0f;

        m_hud.text(tx, ty, 1.45f, glm::vec4(1.0f, 0.90f, 0.60f, 1.0f), "WAR MODE"); ty += 22.0f;
        m_hud.text(tx, ty, 1.3f, color, "LMB   attack / draw / fire"); ty += 20.0f;
        m_hud.text(tx, ty, 1.3f, color, "Q     cycle weapon (5)"); ty += 20.0f;
        m_hud.text(tx, ty, 1.3f, color, "RMB   scope (sniper)"); ty += 20.0f;
        m_hud.text(tx, ty, 1.3f, color, "R     reload / rematch"); ty += 20.0f;
        m_hud.text(tx, ty, 1.3f, color, "WASD move   SPACE jump"); ty += 20.0f;
        m_hud.text(tx, ty, 1.3f, color, "CTRL  sprint   F3 debug"); ty += 20.0f;
        m_hud.text(tx, ty, 1.3f, color, "ESC   pause");
    }

    if (m_welcomeTimer > 0.0f) { // 开场标题
        const float alpha = std::clamp(m_welcomeTimer / 1.4f, 0.0f, 1.0f);
        auto centeredText = [&](float y, float scale, const glm::vec4& color, const std::string& value) {
            const float textWidth = m_hud.textWidth(value, scale);
            m_hud.text((widthF - textWidth) * 0.5f, y, scale, color, value);
        };

        centeredText(heightF * 0.22f, 4.0f, glm::vec4(1.0f, 1.0f, 0.90f, alpha), "War Arena");
        centeredText(heightF * 0.22f + 44.0f, 1.9f, glm::vec4(0.90f, 0.95f, 1.0f, alpha),
                     "Blue squad vs red squad, first to 15 kills.");
    }

    if (m_paused && !m_survival.dead) { // 暂停遮罩
        m_hud.rect(0.0f, 0.0f, widthF, heightF, glm::vec4(0.0f, 0.0f, 0.0f, 0.55f));
        auto centeredText = [&](float y, float scale, const glm::vec4& color, const std::string& value) {
            const float textWidth = m_hud.textWidth(value, scale);
            m_hud.text((widthF - textWidth) * 0.5f, y, scale, color, value);
        };

        centeredText(heightF * 0.42f, 4.0f, glm::vec4(1.0f), "PAUSED");
        centeredText(heightF * 0.52f, 1.8f, glm::vec4(0.85f, 0.90f, 1.0f, 1.0f), "Click to resume");
    }

    if (m_survival.dead && !m_warOver) drawWarDeathOverlay(widthF, heightF);
    if (m_warOver) drawWarResult(widthF, heightF);

    m_hud.end();
}

// 核心：加一条提示，最多保留 4 条，新的顶掉最旧的
void Game::addToast(const std::string& text, const glm::vec4& color) {
    Toast toast;
    toast.text = text;
    toast.timer = 3.2f;
    toast.color = color;

    m_toasts.push_back(toast);
    if (m_toasts.size() > 4) m_toasts.erase(m_toasts.begin());
}

// 核心：生成一个伤害数字，暴击更久更大；最多保留 24 个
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
