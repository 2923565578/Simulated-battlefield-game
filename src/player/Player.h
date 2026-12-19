#pragma once

#include <glm/glm.hpp>

class World;
class Window;

// 一次视线射线检测的结果：是否命中、命中哪个方块、面的法线、距离
struct RayHit {
    bool hit = false;
    glm::ivec3 block{0, 0, 0};
    glm::ivec3 normal{0, 0, 0};
    float distance = 0.0f;
};

// 一句话：玩家角色，负责移动、视角、重力跳跃、碰撞和视线射线
class Player {
public:
    static constexpr float WIDTH = 0.6f;    // 碰撞箱宽
    static constexpr float HEIGHT = 1.8f;   // 碰撞箱高
    static constexpr float EYE_HEIGHT = 1.62f; // 眼睛离脚底高度

    glm::vec3 position{0.0f, 0.0f, 0.0f}; // 脚底位置
    glm::vec3 velocity{0.0f, 0.0f, 0.0f};  // 速度
    float yaw = -90.0f;  // 水平朝向角
    float pitch = -10.0f; // 俯仰角
    bool flying = false;  // 是否飞行模式
    bool onGround = false; // 是否站在地上

    glm::vec3 eye() const;    // 眼睛位置
    glm::vec3 forward() const; // 视线方向
    glm::mat4 view() const;   // 观察矩阵（相机）

    void update(float deltaSeconds, World& world, const Window& input); // 每帧更新移动与视角
    void respawn(const World& world); // 回到出生点

    RayHit raycast(const World& world, float maxDistance) const; // 视线打向哪个方块
    bool intersectsBlock(const glm::ivec3& block) const; // 玩家碰撞箱是否和某方块相交

private:
    void moveAxis(World& world, int axis, float amount); // 沿单个轴移动并做碰撞
};
