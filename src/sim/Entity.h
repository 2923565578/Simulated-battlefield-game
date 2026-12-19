#pragma once

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

class World;
class EntityRenderer;
struct Survival;

// 战争精简版：只保留士兵这一种实体
enum class EntityKind : std::uint8_t {
    Soldier, // 士兵
};

// 一支飞出去的箭：位置、速度、存活时间、伤害、所属队伍
struct Arrow {
    glm::vec3 position{0.0f}; // 位置
    glm::vec3 velocity{0.0f};  // 速度向量
    float life = 0.0f;        // 还能飞多久
    float damage = 0.0f;      // 伤害
    int team = 0;             // 哪一队射的
};

// 一个士兵（实体）的全部数据
struct Entity {
    int id = 0; // 编号
    EntityKind kind = EntityKind::Soldier; // 类型（士兵）

    glm::vec3 position{0.0f}; // 位置
    float yaw = 0.0f;         // 朝向角
    float speed = 0.0f;       // 移动速度
    float animPhase = 0.0f;   // 走路动画相位
    float attackAnim = 0.0f;  // 攻击动画计时

    float health = 100.0f;    // 血量
    float maxHealth = 100.0f; // 满血

    float attackCooldown = 0.0f; // 攻击冷却（秒）
    float hurtFlash = 0.0f;      // 受击闪烁
    float stateTimer = 0.0f;     // 当前状态计时
    float lifetime = 0.0f;       // 已存活时间

    int variant = 0; // 外观变体
    int team = 0;   // 1 蓝队，2 红队
    int role = 0;   // 0 近战，1 弓手
    float respawnTimer = 0.0f; // 复活倒计时
    glm::vec3 spawnPos{0.0f};  // 出生位置
    bool alive = true;         // 是否活着
};

// 一句话：实体系统，管理所有士兵和箭，负责 AI 寻路攻击、血量、击杀、比分
class EntitySystem {
public:
    void update(float deltaSeconds, World& world, Survival& survival,
                const glm::vec3& playerPos, bool playerAlive); // 每帧更新士兵和箭

    void render(EntityRenderer& renderer, const glm::vec3& cameraPos) const; // 交给渲染器画

    bool raycast(const glm::vec3& origin, const glm::vec3& direction,
                 float maxDistance, int& entityIndex, float& hitDistance) const; // 射线打到哪个实体

    void damageEntity(int index, float amount, const glm::vec3& from,
                      Survival& survival, bool byPlayer, int sourceTeam = 0); // 对实体造成伤害

    // 对战：两队 AI 士兵，玩家在蓝队
    void beginBattle(World& world, const glm::vec3& center); // 开战
    void endBattle();        // 结束战斗
    void restartBattle(World& world); // 重新开局
    bool battleActive() const { return m_battleActive; } // 是否正在打
    int battleWinner() const { return m_battleWinner; } // 胜方队伍
    int teamKills(int team) const;  // 某队击杀数
    int teamAlive(int team) const;  // 某队存活人数
    float battleTimeLeft() const { return m_battleTimer; } // 剩余时间
    glm::vec3 playerSpawn() const { return m_blueSpawn; }  // 玩家出生点
    glm::vec3 enemySpawn() const { return m_redSpawn; }    // 敌方出生点

    void spawnArrow(const glm::vec3& origin, const glm::vec3& direction, float speed,
                   float damage, int team); // 生成一支箭
    const std::vector<Arrow>& arrows() const { return m_arrows; } // 取所有箭

    void creditKill(int team); // 给某队记一次击杀

    std::vector<Entity>& entities() { return m_entities; }       // 取实体列表（可写）
    const std::vector<Entity>& entities() const { return m_entities; } // 取实体列表（只读）

private:
    std::vector<Entity> m_entities; // 所有士兵

    glm::vec3 m_center{0.0f}; // 战场中心
    std::uint32_t m_rng = 0x9e3779b9U; // 随机数种子
    int m_nextId = 1;         // 下一个实体编号

    float rand01();            // 0~1 随机小数
    float randRange(float minValue, float maxValue); // 区间内随机数

    float groundHeight(const World& world, float x, float z) const; // 地表高度
    bool walkable(const World& world, float x, float z, float currentGround) const; // 能否走
    bool moveToward(Entity& entity, const glm::vec3& target, float speed,
                    float deltaSeconds, World& world); // 朝目标移动

    void updateSoldier(Entity& entity, int index, float deltaSeconds, World& world,
                       Survival& survival, const glm::vec3& playerPos, bool playerAlive); // 更新单个士兵
    void updateArrows(float deltaSeconds, World& world, Survival& survival,
                      const glm::vec3& playerPos, bool playerAlive); // 更新所有箭

    int findEntityAtRay(const glm::vec3& origin, const glm::vec3& direction,
                        float maxDistance, float& hitDistance) const; // 射线命中查找

    Entity makeSoldier(World& world, const glm::vec3& position, int team, int role); // 造一个士兵

    std::vector<Arrow> m_arrows; // 所有箭
    glm::vec3 m_blueSpawn{0.0f}; // 蓝队出生点
    glm::vec3 m_redSpawn{0.0f};  // 红队出生点
    bool m_battleActive = false; // 是否战斗中
    int m_battleWinner = 0;      // 胜方
    int m_blueKills = 0;         // 蓝队击杀
    int m_redKills = 0;          // 红队击杀
    float m_battleTimer = 0.0f;  // 战斗计时
};
