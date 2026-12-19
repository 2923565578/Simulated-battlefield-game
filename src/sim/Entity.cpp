#include "sim/Entity.h"

#include "render/EntityRenderer.h"
#include "sim/Survival.h"
#include "world/Block.h"
#include "world/World.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

constexpr float kPi = 3.14159265358979323846f;

// 核心：只算两个点在 XZ 平面上的水平距离（不算高度）
inline float xzDistance(const glm::vec3& a, const glm::vec3& b) {
    const float dx = a.x - b.x;
    const float dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}

// 核心：射线与轴对齐包围盒求交（Slab 法），返回是否命中及距离
bool slabRay(const glm::vec3& origin, const glm::vec3& direction,
             const glm::vec3& min, const glm::vec3& max, float& distance) {
    float tMin = 0.0f;
    float tMax = 1.0e9f;

    for (int axis = 0; axis < 3; ++axis) { // 三个轴分别切
        const float dir = direction[axis];
        if (std::abs(dir) < 1.0e-6f) { // 该轴方向上不动，就检查起点是否在盒内
            if (origin[axis] < min[axis] || origin[axis] > max[axis]) return false;
            continue;
        }

        float t1 = (min[axis] - origin[axis]) / dir;
        float t2 = (max[axis] - origin[axis]) / dir;
        if (t1 > t2) std::swap(t1, t2);

        tMin = std::max(tMin, t1); // 取进入最晚的位置
        tMax = std::min(tMax, t2); // 取离开最早的位置
        if (tMin > tMax) return false; // 区间为空，没命中
    }

    distance = tMin;
    return true;
}

// 核心：根据士兵位置算出它的碰撞包围盒（半径、高度）
void entityBounds(const Entity& entity, glm::vec3& min, glm::vec3& max) {
    const float radius = 0.36f; // 水平半径
    const float height = 1.9f; // 身高

    min = glm::vec3(entity.position.x - radius, entity.position.y - 0.05f,
                    entity.position.z - radius);
    max = glm::vec3(entity.position.x + radius, entity.position.y + height,
                    entity.position.z + radius);
}

// 核心：受击时的颜色偏红，闪烁越重红得越多
glm::vec3 hurtTint(const Entity& entity) {
    const float flash = std::clamp(entity.hurtFlash * 2.2f, 0.0f, 1.0f);
    return glm::vec3(1.0f, 1.0f - flash * 0.75f, 1.0f - flash * 0.75f);
}

// 核心：先平移到位置，再按朝向角旋转，得到士兵的根变换矩阵
glm::mat4 rootTransform(const Entity& entity) {
    glm::mat4 matrix = glm::translate(glm::mat4(1.0f), entity.position);
    matrix = glm::rotate(matrix, entity.yaw, glm::vec3(0.0f, 1.0f, 0.0f));
    return matrix;
}

// 核心：用若干小方块拼出一个士兵模型（腿、躯干、头、胳膊、武器）
void addSoldierModel(EntityRenderer& renderer, const Entity& entity) {
    const glm::mat4 root = rootTransform(entity);
    const glm::vec3 tint = hurtTint(entity);
    const int shirt = (entity.team == 2) ? static_cast<int>(Tex::ShirtRed)
                                         : static_cast<int>(Tex::ShirtBlue); // 队服颜色
    const int skin = static_cast<int>(Tex::Skin);
    const int pants = static_cast<int>(Tex::Pants);
    const int stone = static_cast<int>(Tex::Stone);
    const int wood = static_cast<int>(Tex::LogSide);

    const float speedFactor = std::clamp(entity.speed / 4.2f, 0.0f, 1.0f); // 走路速度归一化
    const float swing = std::sin(entity.animPhase) * speedFactor * 34.0f; // 腿/臂摆动角度
    const bool attacking = entity.attackAnim > 0.0f;

    // 两条腿（左右各一，走路前后摆动）
    for (int side = -1; side <= 1; side += 2) {
        const glm::mat4 hip = glm::translate(root, glm::vec3(0.15f * side, 0.72f, 0.0f));
        const glm::mat4 rotation = glm::rotate(glm::mat4(1.0f),
                                               glm::radians(swing * static_cast<float>(side)),
                                               glm::vec3(1, 0, 0));
        renderer.addBox(hip * rotation * glm::translate(glm::mat4(1.0f),
                                                        glm::vec3(0.0f, -0.28f, 0.0f)),
                        glm::vec3(0.22f, 0.56f, 0.24f), pants, tint);
    }

    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.05f, 0.0f)), // 躯干
                    glm::vec3(0.52f, 0.62f, 0.30f), shirt, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.30f, 0.16f)), // 腰带
                    glm::vec3(0.36f, 0.07f, 0.05f), pants, glm::vec3(0.62f));

    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.62f, 0.0f)), // 头
                    glm::vec3(0.36f, 0.36f, 0.36f), skin, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.80f, 0.0f)), // 帽子
                    glm::vec3(0.38f, 0.07f, 0.38f), shirt, tint);

    // 两条胳膊（左右各一，攻击时抬起来）
    for (int side = -1; side <= 1; side += 2) {
        const glm::mat4 shoulder = glm::translate(root, glm::vec3(0.34f * side, 1.30f, 0.0f));
        float angle = swing * static_cast<float>(side) * 0.6f;
        if (attacking) angle = (side > 0) ? -78.0f : -18.0f; // 攻击抬手
        const glm::mat4 rotation = glm::rotate(glm::mat4(1.0f), glm::radians(angle),
                                               glm::vec3(1, 0, 0));
        renderer.addBox(shoulder * rotation * glm::translate(glm::mat4(1.0f),
                                                             glm::vec3(0.0f, -0.28f, 0.0f)),
                        glm::vec3(0.16f, 0.56f, 0.18f), skin, tint);
    }

    const glm::mat4 hand = glm::translate(root, glm::vec3(0.42f, 0.92f, 0.16f));

    if (entity.role == 1) { // 弓手：拿弓
        const glm::mat4 bow = glm::translate(hand, glm::vec3(0.04f, 0.10f, 0.10f));
        renderer.addBox(bow * glm::rotate(glm::mat4(1.0f), glm::radians(18.0f),
                                          glm::vec3(0, 0, 1)),
                        glm::vec3(0.05f, 0.34f, 0.05f), wood, tint);
        renderer.addBox(bow * glm::rotate(glm::mat4(1.0f), glm::radians(-18.0f),
                                          glm::vec3(0, 0, 1)),
                        glm::vec3(0.05f, 0.34f, 0.05f), wood, tint);
    } else { // 近战：拿木柄石锤
        renderer.addBox(glm::translate(hand, glm::vec3(0.0f, 0.06f, 0.06f)),
                        glm::vec3(0.16f, 0.06f, 0.08f), wood, tint);
        renderer.addBox(glm::translate(hand, glm::vec3(0.0f, 0.36f, 0.06f)),
                        glm::vec3(0.07f, 0.54f, 0.07f), stone, tint);
    }
}

} // namespace

// 核心：简易随机数（xorshift），返回 0~1 小数
float EntitySystem::rand01() {
    m_rng ^= m_rng << 13;
    m_rng ^= m_rng >> 17;
    m_rng ^= m_rng << 5;
    return static_cast<float>(m_rng & 0xFFFFFFU) / 16777215.0f;
}

float EntitySystem::randRange(float minValue, float maxValue) {
    return minValue + (maxValue - minValue) * rand01(); // 映射到区间内
}

// 核心：取某 XZ 位置的地表高度（站上去的位置），出界返回很低的值
float EntitySystem::groundHeight(const World& world, float x, float z) const {
    const int ix = static_cast<int>(std::floor(x));
    const int iz = static_cast<int>(std::floor(z));
    if (ix < 0 || iz < 0 || ix >= WORLD_W || iz >= WORLD_D) return -100.0f;

    const int h = world.surfaceHeight(ix, iz);
    if (h < 0) return -100.0f;
    return static_cast<float>(h) + 1.0f;
}

// 核心：判断这块地能不能走（不出界、不跳太高、不掉太深）
bool EntitySystem::walkable(const World& world, float x, float z, float currentGround) const {
    const float g = groundHeight(world, x, z);
    if (g < 0.0f) return false;
    if (g > currentGround + 1.05f) return false; // 台阶太高
    if (g < currentGround - 8.0f) return false;  // 落差太大
    return true;
}

// 核心：朝目标移动，贴地行走；遇阻挡可先沿 X 或 Z 单边蹭过去
bool EntitySystem::moveToward(Entity& entity, const glm::vec3& target, float speed,
                              float deltaSeconds, World& world) {
    glm::vec3 delta(target.x - entity.position.x, 0.0f, target.z - entity.position.z);
    const float distance = glm::length(delta);
    if (distance < 0.20f) { // 已经很近，停下
        entity.speed = 0.0f;
        return true;
    }

    glm::vec3 direction = delta / distance; // 单位方向

    const float stepLength = std::min(distance, speed * deltaSeconds); // 这一帧走多远
    const float nextX = entity.position.x + direction.x * stepLength;
    const float nextZ = entity.position.z + direction.z * stepLength;

    const float currentGround = groundHeight(world, entity.position.x, entity.position.z);
    float gx = nextX;
    float gz = nextZ;

    if (!walkable(world, nextX, nextZ, currentGround)) { // 正前方走不通
        const bool canX = walkable(world, nextX, entity.position.z, currentGround);
        const bool canZ = walkable(world, entity.position.x, nextZ, currentGround);
        if (canX) {
            gz = entity.position.z; // 只沿 X 挪
        } else if (canZ) {
            gx = entity.position.x; // 只沿 Z 挪
        } else {
            entity.speed = 0.0f;
            return false; // 两边都不通，卡住
        }
    }

    entity.position.x = gx;
    entity.position.z = gz;

    const float ground = groundHeight(world, gx, gz); // 贴到地面高度
    if (ground > 0.0f) entity.position.y = ground;

    entity.yaw = std::atan2(direction.x, direction.z); // 朝向移动方向
    entity.speed = speed;
    entity.animPhase += deltaSeconds * speed * 2.6f; // 推进走路动画

    return distance <= 0.25f;
}

// 核心：创建一个士兵，填好队伍、职业、出生点和血量
Entity EntitySystem::makeSoldier(World& world, const glm::vec3& position, int team, int role) {
    (void)world;
    Entity soldier;
    soldier.id = m_nextId++;
    soldier.kind = EntityKind::Soldier;
    soldier.team = team;
    soldier.role = role;
    soldier.position = position;
    soldier.spawnPos = position;
    soldier.health = soldier.maxHealth = 100.0f;
    soldier.yaw = (team == 1) ? 1.5708f : -1.5708f; // 两队面对面
    soldier.variant = team;
    return soldier;
}

// 核心：在中心两侧摆 5v5，第 5 个是弓手，其余近战
void EntitySystem::beginBattle(World& world, const glm::vec3& center) {
    endBattle();

    m_blueSpawn = center + glm::vec3(-16.0f, 0.0f, 0.0f); // 蓝队在左
    m_redSpawn = center + glm::vec3(16.0f, 0.0f, 0.0f);   // 红队在右

    float ground = groundHeight(world, m_blueSpawn.x, m_blueSpawn.z);
    if (ground > 0.0f) m_blueSpawn.y = ground;
    ground = groundHeight(world, m_redSpawn.x, m_redSpawn.z);
    if (ground > 0.0f) m_redSpawn.y = ground;

    for (int team = 1; team <= 2; ++team) {
        const glm::vec3 base = (team == 1) ? m_blueSpawn : m_redSpawn;
        for (int i = 0; i < 5; ++i) { // 每队 5 人，沿 Z 排开
            glm::vec3 position = base + glm::vec3(0.0f, 0.0f, -4.0f + static_cast<float>(i) * 2.0f);
            const float g = groundHeight(world, position.x, position.z);
            if (g > 0.0f) position.y = g;
            m_entities.push_back(makeSoldier(world, position, team, (i == 4) ? 1 : 0));
        }
    }

    m_arrows.clear();
    m_blueKills = 0;
    m_redKills = 0;
    m_battleTimer = 300.0f;
    m_battleWinner = 0;
    m_battleActive = true;

    std::printf("[War] battle started: 5 blue vs 5 red\n");
}

void EntitySystem::endBattle() {
    m_battleActive = false;
    m_battleWinner = 0;
    m_arrows.clear();
    // 删掉所有士兵
    m_entities.erase(std::remove_if(m_entities.begin(), m_entities.end(),
                                    [](const Entity& entity) {
                                        return entity.kind == EntityKind::Soldier;
                                    }),
                     m_entities.end());
}

// 核心：不清空士兵，把所有人拉回出生点、回满血重新开打
void EntitySystem::restartBattle(World& world) {
    (void)world;
    m_arrows.clear();
    m_blueKills = 0;
    m_redKills = 0;
    m_battleTimer = 300.0f;
    m_battleWinner = 0;

    for (Entity& entity : m_entities) {
        if (entity.kind != EntityKind::Soldier) continue;
        entity.alive = true;
        entity.health = entity.maxHealth;
        entity.position = entity.spawnPos;
        entity.hurtFlash = 0.0f;
        entity.attackCooldown = 0.0f;
        entity.attackAnim = 0.0f;
        entity.respawnTimer = 0.0f;
    }

    m_battleActive = true;
    std::printf("[War] battle restarted\n");
}

int EntitySystem::teamKills(int team) const {
    return (team == 1) ? m_blueKills : m_redKills;
}

void EntitySystem::creditKill(int team) {
    if (team == 1) ++m_blueKills;
    else if (team == 2) ++m_redKills;
}

int EntitySystem::teamAlive(int team) const {
    int count = 0;
    for (const Entity& entity : m_entities) {
        if (entity.alive && entity.kind == EntityKind::Soldier && entity.team == team) ++count;
    }
    return count;
}

// 核心：按方向和速度生成一支箭，归一化方向
void EntitySystem::spawnArrow(const glm::vec3& origin, const glm::vec3& direction, float speed,
                              float damage, int team) {
    glm::vec3 dir = direction;
    const float length = glm::length(dir);
    if (length < 0.001f) return;
    dir /= length;

    Arrow arrow;
    arrow.position = origin;
    arrow.velocity = dir * speed;
    arrow.life = 4.0f;   // 最多飞 4 秒
    arrow.damage = damage;
    arrow.team = team;
    m_arrows.push_back(arrow);
}

// 核心：箭受重力下坠，撞方块消失，打中敌方士兵或玩家则扣血并消失
void EntitySystem::updateArrows(float deltaSeconds, World& world, Survival& survival,
                                const glm::vec3& playerPos, bool playerAlive) {
    for (int i = static_cast<int>(m_arrows.size()) - 1; i >= 0; --i) {
        Arrow& arrow = m_arrows[i];
        arrow.life -= deltaSeconds;
        arrow.velocity.y -= 12.0f * deltaSeconds; // 重力下坠

        const glm::vec3 next = arrow.position + arrow.velocity * deltaSeconds; // 下一帧位置
        bool remove = arrow.life <= 0.0f;

        if (!remove) { // 撞实心方块就消失
            const int bx = static_cast<int>(std::floor(next.x));
            const int by = static_cast<int>(std::floor(next.y));
            const int bz = static_cast<int>(std::floor(next.z));
            if (world.isSolidBlock(bx, by, bz)) remove = true;
        }

        if (!remove) { // 打中敌方士兵
            for (int e = 0; e < static_cast<int>(m_entities.size()); ++e) {
                const Entity& target = m_entities[static_cast<std::size_t>(e)];
                if (!target.alive || target.kind != EntityKind::Soldier) continue;
                if (target.team == arrow.team) continue; // 不打自己人

                const glm::vec3 center = target.position + glm::vec3(0.0f, 1.1f, 0.0f);
                if (glm::distance(next, center) < 0.9f) {
                    damageEntity(e, arrow.damage, arrow.position, survival, false, arrow.team);
                    remove = true;
                    break;
                }
            }
        }

        if (!remove && arrow.team == 2 && playerAlive) { // 红队箭打中玩家
            const glm::vec3 center = playerPos + glm::vec3(0.0f, 0.9f, 0.0f);
            if (glm::distance(next, center) < 0.85f) {
                survival.damage(arrow.damage);
                survival.knockback = 1.2f;
                remove = true;
            }
        }

        if (remove) {
            m_arrows.erase(m_arrows.begin() + i); // 移除这支箭
        } else {
            arrow.position = next;
        }
    }
}

// 核心：单个士兵 AI——找最近敌人（或玩家），近战贴身挥砍，弓手保持距离射箭
void EntitySystem::updateSoldier(Entity& entity, int index, float deltaSeconds, World& world,
                                 Survival& survival, const glm::vec3& playerPos,
                                 bool playerAlive) {
    if (!m_battleActive) return;

    // 找最近的敌方士兵
    int target = -1;
    float targetDistance = 60.0f;
    for (int i = 0; i < static_cast<int>(m_entities.size()); ++i) {
        if (i == index) continue;
        const Entity& other = m_entities[static_cast<std::size_t>(i)];
        if (!other.alive || other.kind != EntityKind::Soldier) continue;
        if (other.team == entity.team) continue;

        const float distance = xzDistance(entity.position, other.position);
        if (distance < targetDistance) {
            targetDistance = distance;
            target = i;
        }
    }

    const bool playerIsEnemy = (entity.team == 2) && playerAlive; // 红队视玩家为敌人
    const float playerDistance = playerIsEnemy ? xzDistance(entity.position, playerPos) : 1.0e9f;
    const bool chasePlayer = playerIsEnemy && playerDistance < targetDistance; // 玩家更近就追玩家

    glm::vec3 aimTarget;
    float distance = 100.0f;
    if (chasePlayer) {
        aimTarget = playerPos + glm::vec3(0.0f, 1.4f, 0.0f);
        distance = playerDistance;
    } else if (target >= 0) {
        aimTarget = m_entities[static_cast<std::size_t>(target)].position + glm::vec3(0.0f, 1.2f, 0.0f);
        distance = targetDistance;
    } else {
        aimTarget = (entity.team == 1) ? m_redSpawn : m_blueSpawn; // 没敌人就压向对方出生点
    }

    entity.yaw = std::atan2(aimTarget.x - entity.position.x, aimTarget.z - entity.position.z); // 对准目标

    if (entity.role == 1) { // 弓手行为
        if (distance < 7.0f) { // 太近就后退
            glm::vec3 away = entity.position - aimTarget;
            away.y = 0.0f;
            if (glm::length(away) > 0.01f) {
                moveToward(entity, entity.position + glm::normalize(away) * 6.0f, 4.0f,
                           deltaSeconds, world);
            }
        } else if (distance > 15.0f) { // 太远就逼近
            moveToward(entity, aimTarget, 3.6f, deltaSeconds, world);
        } else if (entity.attackCooldown <= 0.0f) { // 距离合适就射箭
            entity.attackCooldown = 1.8f + randRange(0.0f, 0.5f); // 冷却 1.8~2.3 秒
            entity.attackAnim = 0.3f;

            const glm::vec3 origin = entity.position + glm::vec3(0.0f, 1.4f, 0.0f);
            glm::vec3 dir = aimTarget - origin;
            const float flatDistance = glm::length(glm::vec2(dir.x, dir.z));
            if (flatDistance > 0.01f) {
                dir = glm::normalize(dir);
                const float flight = flatDistance / 34.0f; // 飞行时间
                dir.y += 0.5f * 12.0f * flight * flight / std::max(flatDistance, 1.0f); // 抬弓补重力下坠
                dir = glm::normalize(dir);
            }
            dir += glm::vec3(randRange(-0.02f, 0.02f), randRange(0.01f, 0.03f),
                             randRange(-0.02f, 0.02f)); // 一点散布误差
            spawnArrow(origin + dir * 0.6f, dir, 34.0f, 22.0f, entity.team);
        }
        return;
    }

    // 近战行为：没贴身就冲过去
    if (distance > 1.7f) {
        moveToward(entity, aimTarget, 4.2f, deltaSeconds, world);
        return;
    }

    if (entity.attackCooldown > 0.0f) return; // 冷却中
    entity.attackCooldown = 0.9f; // 近战冷却 0.9 秒
    entity.attackAnim = 0.3f;

    if (chasePlayer) { // 打玩家
        survival.damage(16.0f);
        survival.knockback = 2.0f;
    } else if (target >= 0) { // 打敌方士兵
        damageEntity(target, 18.0f, entity.position, survival, false, entity.team);
    }
}

// 核心：每帧遍历士兵——死亡计时复活、刷新状态、跑 AI；更新箭并判定胜负
void EntitySystem::update(float deltaSeconds, World& world, Survival& survival,
                          const glm::vec3& playerPos, bool playerAlive) {
    for (int i = 0; i < static_cast<int>(m_entities.size()); ++i) {
        Entity& entity = m_entities[static_cast<std::size_t>(i)];
        entity.speed = 0.0f;

        if (!entity.alive) { // 死亡：倒计时后在出生点复活
            if (entity.kind == EntityKind::Soldier && m_battleActive) {
                entity.respawnTimer -= deltaSeconds;
                if (entity.respawnTimer <= 0.0f) {
                    entity.alive = true;
                    entity.health = entity.maxHealth;
                    entity.position = entity.spawnPos;
                    entity.hurtFlash = 0.0f;
                    entity.attackCooldown = 0.0f;
                    entity.attackAnim = 0.0f;
                }
            }
            continue;
        }

        entity.hurtFlash = std::max(0.0f, entity.hurtFlash - deltaSeconds * 1.6f);
        entity.attackAnim = std::max(0.0f, entity.attackAnim - deltaSeconds);
        entity.attackCooldown = std::max(0.0f, entity.attackCooldown - deltaSeconds);
        entity.stateTimer -= deltaSeconds;
        entity.lifetime += deltaSeconds;

        updateSoldier(entity, i, deltaSeconds, world, survival, playerPos, playerAlive);

        if (entity.speed < 0.05f) { // 站着时动画缓慢播放
            entity.animPhase += deltaSeconds * 1.2f;
        }
    }

    if (m_battleActive) {
        m_battleTimer -= deltaSeconds;
        updateArrows(deltaSeconds, world, survival, playerPos, playerAlive);

        // 先到 15 杀或时间到，判胜负
        if (m_blueKills >= 15 || m_redKills >= 15 || m_battleTimer <= 0.0f) {
            m_battleActive = false;
            if (m_blueKills > m_redKills) {
                m_battleWinner = 1;
            } else if (m_redKills > m_blueKills) {
                m_battleWinner = 2;
            } else {
                m_battleWinner = 3; // 平局
            }
            std::printf("[War] battle over: blue %d - %d red\n", m_blueKills, m_redKills);
        }
    }
}

// 核心：遍历所有士兵，用包围盒射线找最近命中的那个
int EntitySystem::findEntityAtRay(const glm::vec3& origin, const glm::vec3& direction,
                                   float maxDistance, float& hitDistance) const {
    int best = -1;
    float bestDistance = maxDistance;

    for (int i = 0; i < static_cast<int>(m_entities.size()); ++i) {
        const Entity& entity = m_entities[static_cast<std::size_t>(i)];
        if (!entity.alive) continue;

        glm::vec3 min;
        glm::vec3 max;
        entityBounds(entity, min, max);

        float distance = 0.0f;
        if (slabRay(origin, direction, min, max, distance) && distance < bestDistance) {
            bestDistance = distance;
            best = i;
        }
    }

    hitDistance = bestDistance;
    return best;
}

bool EntitySystem::raycast(const glm::vec3& origin, const glm::vec3& direction,
                           float maxDistance, int& entityIndex, float& hitDistance) const {
    entityIndex = findEntityAtRay(origin, direction, maxDistance, hitDistance);
    return entityIndex >= 0;
}

// 核心：对指定实体扣血、受击击退；血尽则死亡、记复活时间和击杀方
void EntitySystem::damageEntity(int index, float amount, const glm::vec3& from,
                                Survival& survival, bool byPlayer, int sourceTeam) {
    if (index < 0 || index >= static_cast<int>(m_entities.size())) return;

    Entity& entity = m_entities[static_cast<std::size_t>(index)];
    if (!entity.alive) return;

    entity.health -= amount;
    entity.hurtFlash = 1.0f;

    glm::vec3 push = entity.position - from; // 击退方向
    push.y = 0.0f;
    if (glm::length(push) > 0.01f) {
        push = glm::normalize(push);
        entity.position += push * 0.35f;
    }

    if (entity.health > 0.0f) return; // 还活着就结束

    entity.alive = false;

    if (entity.kind == EntityKind::Soldier) {
        entity.respawnTimer = 6.0f; // 6 秒后复活

        if (sourceTeam == 1) ++m_blueKills;
        else if (sourceTeam == 2) ++m_redKills;

        std::printf("[War] %s soldier down (blue %d - %d red)\n",
                    (entity.team == 2) ? "red" : "blue", m_blueKills, m_redKills);
    }
    (void)survival;
    (void)byPlayer;
}

// 核心：把存活且不太远的士兵、所有箭交给渲染器画
void EntitySystem::render(EntityRenderer& renderer, const glm::vec3& cameraPos) const {
    for (const Entity& entity : m_entities) {
        if (!entity.alive) continue;
        if (glm::distance(entity.position, cameraPos) > 150.0f) continue; // 远处不画
        addSoldierModel(renderer, entity);
    }

    const int shaftTex = static_cast<int>(Tex::LogSide); // 箭杆
    const int headTex = static_cast<int>(Tex::Stone);    // 箭头
    for (const Arrow& arrow : m_arrows) {
        // 按箭的速度方向搭一个朝向坐标系，让箭顺着飞行方向
        const glm::vec3 velocity = glm::normalize(arrow.velocity + glm::vec3(0.0f, 0.0001f, 0.0f));
        const glm::vec3 up = (std::abs(velocity.y) > 0.98f) ? glm::vec3(1.0f, 0.0f, 0.0f)
                                                            : glm::vec3(0.0f, 1.0f, 0.0f);
        glm::vec3 right = glm::normalize(glm::cross(up, velocity));
        const glm::vec3 forward = glm::normalize(glm::cross(velocity, right));

        glm::mat4 basis(1.0f);
        basis[0] = glm::vec4(right, 0.0f);
        basis[1] = glm::vec4(velocity, 0.0f);
        basis[2] = glm::vec4(forward, 0.0f);
        basis[3] = glm::vec4(arrow.position, 1.0f);

        renderer.addBox(glm::scale(basis, glm::vec3(0.045f, 0.62f, 0.045f)), glm::vec3(1.0f),
                        shaftTex, glm::vec3(1.0f)); // 箭杆
        renderer.addBox(glm::translate(basis, velocity * 0.36f), glm::vec3(0.07f, 0.10f, 0.07f),
                        headTex, glm::vec3(1.0f)); // 箭头
    }
}
