#pragma once

#include <glm/glm.hpp>

class World;
class Window;

struct RayHit {
    bool hit = false;
    glm::ivec3 block{0, 0, 0};
    glm::ivec3 normal{0, 0, 0};
    float distance = 0.0f;
};

class Player {
public:
    static constexpr float WIDTH = 0.6f;
    static constexpr float HEIGHT = 1.8f;
    static constexpr float EYE_HEIGHT = 1.62f;

    glm::vec3 position{0.0f, 0.0f, 0.0f};
    glm::vec3 velocity{0.0f, 0.0f, 0.0f};
    float yaw = -90.0f;
    float pitch = -10.0f;
    bool flying = false;
    bool onGround = false;

    glm::vec3 eye() const;
    glm::vec3 forward() const;
    glm::mat4 view() const;

    void update(float deltaSeconds, World& world, const Window& input);
    void respawn(const World& world);

    RayHit raycast(const World& world, float maxDistance) const;
    bool intersectsBlock(const glm::ivec3& block) const;

private:
    void moveAxis(World& world, int axis, float amount);
};
