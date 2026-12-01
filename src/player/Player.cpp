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

constexpr float kEpsilon = 0.001f;

} // namespace

glm::vec3 Player::eye() const {
    return position + glm::vec3(0.0f, EYE_HEIGHT, 0.0f);
}

glm::vec3 Player::forward() const {
    const float ry = glm::radians(yaw);
    const float rp = glm::radians(pitch);
    const glm::vec3 direction(std::cos(ry) * std::cos(rp),
                              std::sin(rp),
                              std::sin(ry) * std::cos(rp));
    return glm::normalize(direction);
}

glm::mat4 Player::view() const {
    return glm::lookAt(eye(), eye() + forward(), glm::vec3(0.0f, 1.0f, 0.0f));
}

void Player::update(float deltaSeconds, World& world, const Window& input) {
    constexpr float sensitivity = 0.12f;
    yaw += input.mouseDX() * sensitivity;
    pitch -= input.mouseDY() * sensitivity;
    pitch = std::clamp(pitch, -89.0f, 89.0f);
    if (yaw > 360.0f) yaw -= 360.0f;
    if (yaw < -360.0f) yaw += 360.0f;

    const glm::vec3 look = forward();
    glm::vec3 flat(look.x, 0.0f, look.z);
    if (glm::length(flat) < 0.0001f) {
        flat = glm::vec3(0.0f, 0.0f, -1.0f);
    } else {
        flat = glm::normalize(flat);
    }
    const glm::vec3 right = glm::normalize(glm::cross(flat, glm::vec3(0.0f, 1.0f, 0.0f)));

    glm::vec3 wish(0.0f);
    if (input.keyDown(GLFW_KEY_W)) wish += flat;
    if (input.keyDown(GLFW_KEY_S)) wish -= flat;
    if (input.keyDown(GLFW_KEY_D)) wish += right;
    if (input.keyDown(GLFW_KEY_A)) wish -= right;
    if (glm::length(wish) > 0.0001f) wish = glm::normalize(wish);

    if (input.keyPressed(GLFW_KEY_F)) {
        flying = !flying;
        velocity = glm::vec3(0.0f);
    }

    if (flying) {
        const float speed = input.keyDown(GLFW_KEY_LEFT_CONTROL) ? 24.0f : 13.0f;
        velocity.x = wish.x * speed;
        velocity.z = wish.z * speed;
        velocity.y = 0.0f;
        if (input.keyDown(GLFW_KEY_SPACE)) velocity.y = speed;
        if (input.keyDown(GLFW_KEY_LEFT_SHIFT)) velocity.y = -speed;
    } else {
        const float speed = input.keyDown(GLFW_KEY_LEFT_CONTROL) ? 8.4f : 5.4f;
        velocity.x = wish.x * speed;
        velocity.z = wish.z * speed;

        velocity.y -= 26.0f * deltaSeconds;
        if (velocity.y < -54.0f) velocity.y = -54.0f;

        if (input.keyDown(GLFW_KEY_SPACE) && onGround) {
            velocity.y = 8.6f;
            onGround = false;
        }
    }

    onGround = false;
    moveAxis(world, 0, velocity.x * deltaSeconds);
    moveAxis(world, 2, velocity.z * deltaSeconds);
    moveAxis(world, 1, velocity.y * deltaSeconds);

    if (position.y < -30.0f) {
        respawn(world);
    }
}

void Player::moveAxis(World& world, int axis, float amount) {
    if (std::abs(amount) < 1e-9f) return;

    position[axis] += amount;

    const float half = WIDTH * 0.5f;
    const glm::vec3 mn(position.x - half, position.y, position.z - half);
    const glm::vec3 mx(position.x + half, position.y + HEIGHT, position.z + half);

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

                if (mx.x <= static_cast<float>(x) || mn.x >= static_cast<float>(x + 1) ||
                    mx.y <= static_cast<float>(y) || mn.y >= static_cast<float>(y + 1) ||
                    mx.z <= static_cast<float>(z) || mn.z >= static_cast<float>(z + 1)) {
                    continue;
                }

                hit = true;
                if (axis == 0) {
                    limit = (amount > 0.0f) ? std::min(limit, static_cast<float>(x))
                                            : std::max(limit, static_cast<float>(x + 1));
                } else if (axis == 1) {
                    limit = (amount > 0.0f) ? std::min(limit, static_cast<float>(y))
                                            : std::max(limit, static_cast<float>(y + 1));
                } else {
                    limit = (amount > 0.0f) ? std::min(limit, static_cast<float>(z))
                                            : std::max(limit, static_cast<float>(z + 1));
                }
            }
        }
    }

    if (!hit) return;

    if (axis == 0) {
        position.x = (amount > 0.0f) ? limit - half - kEpsilon : limit + half + kEpsilon;
    } else if (axis == 1) {
        position.y = (amount > 0.0f) ? limit - HEIGHT - kEpsilon : limit + kEpsilon;
        if (amount < 0.0f) onGround = true;
    } else {
        position.z = (amount > 0.0f) ? limit - half - kEpsilon : limit + half + kEpsilon;
    }

    velocity[axis] = 0.0f;
}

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

RayHit Player::raycast(const World& world, float maxDistance) const {
    RayHit result;

    const glm::vec3 origin = eye();
    const glm::vec3 direction = forward();

    glm::ivec3 block(static_cast<int>(std::floor(origin.x)),
                     static_cast<int>(std::floor(origin.y)),
                     static_cast<int>(std::floor(origin.z)));

    const glm::ivec3 step(direction.x > 0.0f ? 1 : -1,
                          direction.y > 0.0f ? 1 : -1,
                          direction.z > 0.0f ? 1 : -1);

    const float inf = std::numeric_limits<float>::infinity();

    glm::vec3 tDelta(
        std::abs(direction.x) > 1e-6f ? std::abs(1.0f / direction.x) : inf,
        std::abs(direction.y) > 1e-6f ? std::abs(1.0f / direction.y) : inf,
        std::abs(direction.z) > 1e-6f ? std::abs(1.0f / direction.z) : inf);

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

    glm::ivec3 normal(0);
    float distance = 0.0f;

    for (int i = 0; i < 256; ++i) {
        if (world.isSolidBlock(block.x, block.y, block.z)) {
            result.hit = true;
            result.block = block;
            result.normal = normal;
            result.distance = distance;
            return result;
        }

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

        if (distance > maxDistance) break;
    }

    return result;
}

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
