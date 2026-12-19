#include "player/Player.h"

#include "engine/Window.h"
#include "world/World.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

constexpr float kEpsilon = 0.001f; // 碰撞留出的微小缝隙，避免贴在方块面上

} // namespace

glm::vec3 Player::eye() const {
    return position + glm::vec3(0.0f, EYE_HEIGHT, 0.0f); // 脚底往上眼睛高度
}

// 核心：由俯仰角和水平角算出视线单位方向
glm::vec3 Player::forward() const {
    const float ry = glm::radians(yaw);
    const float rp = glm::radians(pitch);
    const glm::vec3 direction(std::cos(ry) * std::cos(rp),
                              std::sin(rp),
                              std::sin(ry) * std::cos(rp));
    return glm::normalize(direction);
}

// 核心：相机在眼睛位置，朝视线方向看，向上为 Y 轴
glm::mat4 Player::view() const {
    return glm::lookAt(eye(), eye() + forward(), glm::vec3(0.0f, 1.0f, 0.0f));
}

// 核心：鼠标转视角 → WASD 算移动方向 → 重力/跳跃/飞行 → 分轴碰撞移动
void Player::update(float deltaSeconds, World& world, const Window& input) {
    constexpr float sensitivity = 0.12f; // 鼠标灵敏度
    yaw += input.mouseDX() * sensitivity;
    pitch -= input.mouseDY() * sensitivity;
    pitch = std::clamp(pitch, -89.0f, 89.0f); // 限制俯仰，不翻跟头
    if (yaw > 360.0f) yaw -= 360.0f;
    if (yaw < -360.0f) yaw += 360.0f;

    const glm::vec3 look = forward();
    glm::vec3 flat(look.x, 0.0f, look.z); // 水平方向（去掉俯仰）
    if (glm::length(flat) < 0.0001f) {
        flat = glm::vec3(0.0f, 0.0f, -1.0f);
    } else {
        flat = glm::normalize(flat);
    }
    const glm::vec3 right = glm::normalize(glm::cross(flat, glm::vec3(0.0f, 1.0f, 0.0f))); // 右方向

    glm::vec3 wish(0.0f); // 期望移动方向
    if (input.keyDown(GLFW_KEY_W)) wish += flat;  // 前
    if (input.keyDown(GLFW_KEY_S)) wish -= flat;  // 后
    if (input.keyDown(GLFW_KEY_D)) wish += right; // 右
    if (input.keyDown(GLFW_KEY_A)) wish -= right; // 左
    if (glm::length(wish) > 0.0001f) wish = glm::normalize(wish);

    if (input.keyPressed(GLFW_KEY_F)) { // F 切换飞行
        flying = !flying;
        velocity = glm::vec3(0.0f);
    }

    if (flying) { // 飞行模式：自由上下左右
        const float speed = input.keyDown(GLFW_KEY_LEFT_CONTROL) ? 24.0f : 13.0f; // 加速
        velocity.x = wish.x * speed;
        velocity.z = wish.z * speed;
        velocity.y = 0.0f;
        if (input.keyDown(GLFW_KEY_SPACE)) velocity.y = speed;      // 空格上升
        if (input.keyDown(GLFW_KEY_LEFT_SHIFT)) velocity.y = -speed; // Shift 下降
    } else { // 走路模式：有重力和跳跃
        const float speed = input.keyDown(GLFW_KEY_LEFT_CONTROL) ? 8.4f : 5.4f; // 跑步
        velocity.x = wish.x * speed;
        velocity.z = wish.z * speed;

        velocity.y -= 26.0f * deltaSeconds; // 重力下坠
        if (velocity.y < -54.0f) velocity.y = -54.0f; // 下坠速度上限

        if (input.keyDown(GLFW_KEY_SPACE) && onGround) { // 站地上才能跳
            velocity.y = 8.6f;
            onGround = false;
        }
    }

    onGround = false;
    moveAxis(world, 0, velocity.x * deltaSeconds); // 先 X 轴碰撞
    moveAxis(world, 2, velocity.z * deltaSeconds); // 再 Z 轴碰撞
    moveAxis(world, 1, velocity.y * deltaSeconds); // 最后 Y 轴碰撞

    if (position.y < -30.0f) { // 掉出世界就重生
        respawn(world);
    }
}

// 核心：沿一个轴移动，扫过玩家碰撞箱内的实心方块，撞到就贴边停下并清零该轴速度
void Player::moveAxis(World& world, int axis, float amount) {
    if (std::abs(amount) < 1e-9f) return;

    position[axis] += amount;

    const float half = WIDTH * 0.5f; // 碰撞箱半宽
    const glm::vec3 mn(position.x - half, position.y, position.z - half); // 盒最小角
    const glm::vec3 mx(position.x + half, position.y + HEIGHT, position.z + half); // 盒最大角

    // 算出碰撞箱覆盖到哪些方块
    const int x0 = static_cast<int>(std::floor(mn.x + 1e-4f));
    const int x1 = static_cast<int>(std::floor(mx.x - 1e-4f));
    const int y0 = static_cast<int>(std::floor(mn.y + 1e-4f));
    const int y1 = static_cast<int>(std::floor(mx.y - 1e-4f));
    const int z0 = static_cast<int>(std::floor(mn.z + 1e-4f));
    const int z1 = static_cast<int>(std::floor(mx.z - 1e-4f));

    float limit = (amount > 0.0f) ? std::numeric_limits<float>::max()
                                  : -std::numeric_limits<float>::max();
    bool hit = false;

    for (int y = y0; y <= y1; ++y) {
        for (int z = z0; z <= z1; ++z) {
            for (int x = x0; x <= x1; ++x) {
                if (!world.isSolidBlock(x, y, z)) continue;

                // 不相交就跳过
                if (mx.x <= static_cast<float>(x) || mn.x >= static_cast<float>(x + 1) ||
                    mx.y <= static_cast<float>(y) || mn.y >= static_cast<float>(y + 1) ||
                    mx.z <= static_cast<float>(z) || mn.z >= static_cast<float>(z + 1)) {
                    continue;
                }

                hit = true;
                if (axis == 0) { // X 轴：取最近的方块边界
                    limit = (amount > 0.0f) ? std::min(limit, static_cast<float>(x))
                                            : std::max(limit, static_cast<float>(x + 1));
                } else if (axis == 1) { // Y 轴
                    limit = (amount > 0.0f) ? std::min(limit, static_cast<float>(y))
                                            : std::max(limit, static_cast<float>(y + 1));
                } else { // Z 轴
                    limit = (amount > 0.0f) ? std::min(limit, static_cast<float>(z))
                                            : std::max(limit, static_cast<float>(z + 1));
                }
            }
        }
    }

    if (!hit) return;

    // 把玩家贴到碰撞边界，留一点缝隙
    if (axis == 0) {
        position.x = (amount > 0.0f) ? limit - half - kEpsilon : limit + half + kEpsilon;
    } else if (axis == 1) {
        position.y = (amount > 0.0f) ? limit - HEIGHT - kEpsilon : limit + kEpsilon;
        if (amount < 0.0f) onGround = true; // 向下撞到地面
    } else {
        position.z = (amount > 0.0f) ? limit - half - kEpsilon : limit + half + kEpsilon;
    }

    velocity[axis] = 0.0f; // 撞到后该轴速度清零
}

// 核心：回到出生点，朝向世界中心
void Player::respawn(const World& world) {
    position = world.findSpawn();
    velocity = glm::vec3(0.0f);
    onGround = false;
    flying = false;
    pitch = -8.0f;

    const float dx = static_cast<float>(WORLD_W) * 0.5f - position.x;
    const float dz = static_cast<float>(WORLD_D) * 0.5f - position.z;
    if (std::abs(dx) + std::abs(dz) > 0.01f) {
        yaw = glm::degrees(std::atan2(dz, dx));
    }
}

// 核心：DDA 网格射线，从眼睛出发沿视线逐格前进，找到第一个实心方块
RayHit Player::raycast(const World& world, float maxDistance) const {
    RayHit result;

    const glm::vec3 origin = eye();
    const glm::vec3 direction = forward();

    glm::ivec3 block(static_cast<int>(std::floor(origin.x)), // 起点所在方块
                     static_cast<int>(std::floor(origin.y)),
                     static_cast<int>(std::floor(origin.z)));

    const glm::ivec3 step(direction.x > 0.0f ? 1 : -1, // 各轴前进方向
                          direction.y > 0.0f ? 1 : -1,
                          direction.z > 0.0f ? 1 : -1);

    const float inf = std::numeric_limits<float>::infinity();

    // 每跨过一个方块格子需要走的距离
    glm::vec3 tDelta(
        std::abs(direction.x) > 1e-6f ? std::abs(1.0f / direction.x) : inf,
        std::abs(direction.y) > 1e-6f ? std::abs(1.0f / direction.y) : inf,
        std::abs(direction.z) > 1e-6f ? std::abs(1.0f / direction.z) : inf);

    // 到各轴下一条格子边的距离
    glm::vec3 tMax;
    tMax.x = std::abs(direction.x) > 1e-6f
                 ? ((direction.x > 0.0f ? (static_cast<float>(block.x + 1) - origin.x)
                                        : (origin.x - static_cast<float>(block.x))) / std::abs(direction.x))
                 : inf;
    tMax.y = std::abs(direction.y) > 1e-6f
                 ? ((direction.y > 0.0f ? (static_cast<float>(block.y + 1) - origin.y)
                                        : (origin.y - static_cast<float>(block.y))) / std::abs(direction.y))
                 : inf;
    tMax.z = std::abs(direction.z) > 1e-6f
                 ? ((direction.z > 0.0f ? (static_cast<float>(block.z + 1) - origin.z)
                                        : (origin.z - static_cast<float>(block.z))) / std::abs(direction.z))
                 : inf;

    glm::ivec3 normal(0); // 命中面的法线
    float distance = 0.0f;

    for (int i = 0; i < 256; ++i) { // 最多走 256 格
        if (world.isSolidBlock(block.x, block.y, block.z)) { // 打到实心方块
            result.hit = true;
            result.block = block;
            result.normal = normal;
            result.distance = distance;
            return result;
        }

        // 选最近的那条边，跨到相邻格子，并记下法线
        if (tMax.x < tMax.y && tMax.x < tMax.z) {
            block.x += step.x;
            distance = tMax.x;
            tMax.x += tDelta.x;
            normal = glm::ivec3(-step.x, 0, 0);
        } else if (tMax.y < tMax.z) {
            block.y += step.y;
            distance = tMax.y;
            tMax.y += tDelta.y;
            normal = glm::ivec3(0, -step.y, 0);
        } else {
            block.z += step.z;
            distance = tMax.z;
            tMax.z += tDelta.z;
            normal = glm::ivec3(0, 0, -step.z);
        }

        if (distance > maxDistance) break; // 超过最远距离就停
    }

    return result;
}

// 核心：判断玩家碰撞箱（矩形）是否和某个方块（单位立方体）相交
bool Player::intersectsBlock(const glm::ivec3& block) const {
    const float half = WIDTH * 0.5f;
    const float minX = position.x - half;
    const float maxX = position.x + half;
    const float minY = position.y;
    const float maxY = position.y + HEIGHT;
    const float minZ = position.z - half;
    const float maxZ = position.z + half;

    return maxX > static_cast<float>(block.x) && minX < static_cast<float>(block.x + 1) &&
           maxY > static_cast<float>(block.y) && minY < static_cast<float>(block.y + 1) &&
           maxZ > static_cast<float>(block.z) && minZ < static_cast<float>(block.z + 1);
}
