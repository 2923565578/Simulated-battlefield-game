#include "sim/Entity.h"

#include "render/EntityRenderer.h"
#include "sim/GameTime.h"
#include "sim/Settlement.h"
#include "sim/Survival.h"
#include "world/Block.h"
#include "world/VillageGen.h"
#include "world/World.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

constexpr float kPi = 3.14159265358979323846f;

inline float xzDistance(const glm::vec3& a, const glm::vec3& b) {
    const float dx = a.x - b.x;
    const float dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}

struct HutBlock {
    int x;
    int y;
    int z;
    BlockId id;
};

const std::vector<HutBlock>& hutBlueprint() {
    static std::vector<HutBlock> plan;
    if (!plan.empty()) return plan;

    for (int z = -2; z <= 2; ++z) {
        for (int x = -2; x <= 2; ++x) {
            plan.push_back({x, 0, z, BlockId::Cobble});
        }
    }

    for (int y = 1; y <= 3; ++y) {
        for (int z = -2; z <= 2; ++z) {
            for (int x = -2; x <= 2; ++x) {
                const bool edge = (std::abs(x) == 2 || std::abs(z) == 2);
                if (!edge) continue;
                if (z == 2 && x == 0 && y <= 2) continue; // door

                const bool corner = (std::abs(x) == 2 && std::abs(z) == 2);
                plan.push_back({x, y, z, corner ? BlockId::Wood : BlockId::Planks});
            }
        }
    }

    for (int z = -2; z <= 2; ++z) {
        for (int x = -2; x <= 2; ++x) {
            plan.push_back({x, 4, z, BlockId::Planks});
        }
    }
    for (int z = -1; z <= 1; ++z) {
        for (int x = -1; x <= 1; ++x) {
            plan.push_back({x, 5, z, BlockId::Cobble});
        }
    }

    return plan;
}

bool slabRay(const glm::vec3& origin, const glm::vec3& direction,
             const glm::vec3& min, const glm::vec3& max, float& distance) {
    float tMin = 0.0f;
    float tMax = 1.0e9f;

    for (int axis = 0; axis < 3; ++axis) {
        const float dir = direction[axis];
        if (std::abs(dir) < 1.0e-6f) {
            if (origin[axis] < min[axis] || origin[axis] > max[axis]) return false;
            continue;
        }

        float t1 = (min[axis] - origin[axis]) / dir;
        float t2 = (max[axis] - origin[axis]) / dir;
        if (t1 > t2) std::swap(t1, t2);

        tMin = std::max(tMin, t1);
        tMax = std::min(tMax, t2);
        if (tMin > tMax) return false;
    }

    distance = tMin;
    return true;
}

void entityBounds(const Entity& entity, glm::vec3& min, glm::vec3& max) {
    float radius = 0.32f;
    float height = 1.9f;

    switch (entity.kind) {
        case EntityKind::Villager: radius = 0.32f; height = 1.9f; break;
        case EntityKind::Deer: radius = 0.55f; height = 1.9f; break;
        case EntityKind::Boar: radius = 0.55f; height = 1.15f; break;
        case EntityKind::Wolf: radius = 0.45f; height = 1.05f; break;
        case EntityKind::Bear: radius = 0.75f; height = 1.75f; break;
        case EntityKind::Soldier: radius = 0.36f; height = 1.9f; break;
    }

    min = glm::vec3(entity.position.x - radius, entity.position.y - 0.05f,
                    entity.position.z - radius);
    max = glm::vec3(entity.position.x + radius, entity.position.y + height,
                    entity.position.z + radius);
}

glm::vec3 hurtTint(const Entity& entity) {
    const float flash = std::clamp(entity.hurtFlash * 2.2f, 0.0f, 1.0f);
    return glm::vec3(1.0f, 1.0f - flash * 0.75f, 1.0f - flash * 0.75f);
}

glm::mat4 rootTransform(const Entity& entity) {
    glm::mat4 matrix = glm::translate(glm::mat4(1.0f), entity.position);
    matrix = glm::rotate(matrix, entity.yaw, glm::vec3(0.0f, 1.0f, 0.0f));
    return matrix;
}

void addVillagerModel(EntityRenderer& renderer, const Entity& entity) {
    const glm::mat4 root = rootTransform(entity);
    const glm::vec3 tint = hurtTint(entity);

    const int shirt = static_cast<int>(Tex::ShirtBlue) + (entity.variant % 3);
    const int pants = static_cast<int>(Tex::Pants);
    const int skin = static_cast<int>(Tex::Skin);
    const int hair = static_cast<int>(Tex::FurDark);

    const float speedFactor = std::clamp(entity.speed / 2.4f, 0.0f, 1.0f);
    const float swing = std::sin(entity.animPhase) * speedFactor * 38.0f;

    const float armLift = entity.attackAnim > 0.0f ? -80.0f : -swing;

    // Legs.
    for (int side = -1; side <= 1; side += 2) {
        const glm::mat4 hip = glm::translate(root, glm::vec3(0.13f * side, 0.74f, 0.0f));
        const glm::mat4 rotation = glm::rotate(glm::mat4(1.0f),
                                               glm::radians(swing * side), glm::vec3(1, 0, 0));
        const glm::mat4 offset = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.37f, 0.0f));
        renderer.addBox(hip * rotation * offset, glm::vec3(0.19f, 0.74f, 0.21f), pants, tint);
    }

    // Torso.
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.08f, 0.0f)),
                    glm::vec3(0.46f, 0.70f, 0.28f), shirt, tint);

    // Arms.
    for (int side = -1; side <= 1; side += 2) {
        const glm::mat4 shoulder = glm::translate(root, glm::vec3(0.30f * side, 1.36f, 0.0f));
        const float angle = (side > 0) ? armLift : -swing * side;
        const glm::mat4 rotation = glm::rotate(glm::mat4(1.0f),
                                               glm::radians(angle), glm::vec3(1, 0, 0));
        const glm::mat4 offset = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.30f, 0.0f));
        renderer.addBox(shoulder * rotation * offset, glm::vec3(0.14f, 0.60f, 0.18f), shirt, tint);
    }

    // Head, hair, nose.
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.60f, 0.0f)),
                    glm::vec3(0.40f, 0.40f, 0.38f), skin, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.79f, 0.0f)),
                    glm::vec3(0.42f, 0.14f, 0.40f), hair, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.57f, 0.21f)),
                    glm::vec3(0.10f, 0.10f, 0.08f), skin, tint);
}

void addDeerModel(EntityRenderer& renderer, const Entity& entity) {
    const glm::mat4 root = rootTransform(entity);
    const glm::vec3 tint = hurtTint(entity);
    const int fur = static_cast<int>(Tex::FurBrown);
    const int white = static_cast<int>(Tex::FurWhite);
    const int bone = static_cast<int>(Tex::Bone);

    const float speedFactor = std::clamp(entity.speed / 4.0f, 0.0f, 1.0f);
    const float swing = std::sin(entity.animPhase) * speedFactor * 42.0f;

    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.00f, 0.0f)),
                    glm::vec3(0.50f, 0.46f, 1.00f), fur, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.28f, 0.40f)),
                    glm::vec3(0.26f, 0.48f, 0.28f), fur, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.56f, 0.52f)),
                    glm::vec3(0.32f, 0.30f, 0.40f), fur, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.50f, 0.74f)),
                    glm::vec3(0.18f, 0.16f, 0.20f), white, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.12f, -0.54f)),
                    glm::vec3(0.14f, 0.20f, 0.16f), white, tint);

    // Ears and antlers.
    for (int side = -1; side <= 1; side += 2) {
        renderer.addBox(glm::translate(root, glm::vec3(0.19f * side, 1.74f, 0.46f)),
                        glm::vec3(0.10f, 0.14f, 0.06f), fur, tint);
        renderer.addBox(glm::translate(root, glm::vec3(0.12f * side, 1.86f, 0.48f)),
                        glm::vec3(0.05f, 0.30f, 0.05f), bone, tint);
        renderer.addBox(glm::translate(root, glm::vec3(0.20f * side, 1.96f, 0.50f)),
                        glm::vec3(0.20f, 0.05f, 0.05f), bone, tint);
        renderer.addBox(glm::translate(root, glm::vec3(0.24f * side, 2.04f, 0.48f)),
                        glm::vec3(0.05f, 0.16f, 0.05f), bone, tint);
    }

    // Four legs.
    for (int i = 0; i < 4; ++i) {
        const int side = (i < 2) ? -1 : 1;
        const int front = (i % 2 == 0) ? 1 : -1;
        const glm::mat4 hip = glm::translate(root, glm::vec3(0.17f * side, 0.86f, 0.34f * front));
        const float angle = swing * (front > 0 ? 1.0f : -1.0f);
        const glm::mat4 rotation = glm::rotate(glm::mat4(1.0f),
                                               glm::radians(angle), glm::vec3(1, 0, 0));
        const glm::mat4 offset = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.43f, 0.0f));
        renderer.addBox(hip * rotation * offset, glm::vec3(0.12f, 0.86f, 0.12f), fur, tint);
    }
}

void addBoarModel(EntityRenderer& renderer, const Entity& entity) {
    glm::mat4 root = rootTransform(entity);
    if (entity.variant == 1) {
        root = glm::scale(root, glm::vec3(1.28f));
    }
    const glm::vec3 tint = hurtTint(entity);
    const int fur = static_cast<int>(Tex::FurDark);
    const int skin = static_cast<int>(Tex::Skin);
    const int bone = static_cast<int>(Tex::Bone);

    const float speedFactor = std::clamp(entity.speed / 3.5f, 0.0f, 1.0f);
    const float swing = std::sin(entity.animPhase) * speedFactor * 38.0f;

    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.74f, 0.0f)),
                    glm::vec3(0.60f, 0.58f, 1.00f), fur, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.82f, 0.62f)),
                    glm::vec3(0.42f, 0.40f, 0.42f), fur, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.74f, 0.86f)),
                    glm::vec3(0.20f, 0.18f, 0.18f), skin, tint);
    for (int side = -1; side <= 1; side += 2) {
        renderer.addBox(glm::translate(root, glm::vec3(0.11f * side, 0.66f, 0.92f)),
                        glm::vec3(0.06f, 0.18f, 0.06f), bone, tint);
        renderer.addBox(glm::translate(root, glm::vec3(0.16f * side, 1.03f, 0.50f)),
                        glm::vec3(0.10f, 0.12f, 0.06f), fur, tint);
    }

    for (int i = 0; i < 4; ++i) {
        const int side = (i < 2) ? -1 : 1;
        const int front = (i % 2 == 0) ? 1 : -1;
        const glm::mat4 hip = glm::translate(root, glm::vec3(0.20f * side, 0.50f, 0.34f * front));
        const float angle = swing * (front > 0 ? 1.0f : -1.0f);
        const glm::mat4 rotation = glm::rotate(glm::mat4(1.0f),
                                               glm::radians(angle), glm::vec3(1, 0, 0));
        const glm::mat4 offset = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.25f, 0.0f));
        renderer.addBox(hip * rotation * offset, glm::vec3(0.14f, 0.50f, 0.14f), fur, tint);
    }
}

void addWolfModel(EntityRenderer& renderer, const Entity& entity) {
    glm::mat4 root = rootTransform(entity);
    const glm::vec3 tint = hurtTint(entity);
    if (entity.variant == 1) {
        root = glm::scale(root, glm::vec3(1.22f));
    }
    const int fur = static_cast<int>(Tex::FurDark);
    const int white = static_cast<int>(Tex::FurWhite);

    const float speedFactor = std::clamp(entity.speed / 4.0f, 0.0f, 1.0f);
    const float swing = std::sin(entity.animPhase) * speedFactor * 48.0f;

    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.70f, 0.0f)),
                    glm::vec3(0.42f, 0.40f, 0.92f), fur, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.64f, 0.26f)),
                    glm::vec3(0.34f, 0.30f, 0.30f), white, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.94f, 0.52f)),
                    glm::vec3(0.36f, 0.34f, 0.38f), fur, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.86f, 0.74f)),
                    glm::vec3(0.18f, 0.16f, 0.24f), fur, tint);

    for (int side = -1; side <= 1; side += 2) {
        renderer.addBox(glm::translate(root, glm::vec3(0.13f * side, 1.15f, 0.44f)),
                        glm::vec3(0.10f, 0.14f, 0.06f), fur, tint);
    }

    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.82f, -0.52f)),
                    glm::vec3(0.12f, 0.12f, 0.44f), fur, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 0.84f, -0.74f)),
                    glm::vec3(0.12f, 0.12f, 0.10f), white, tint);

    for (int i = 0; i < 4; ++i) {
        const int side = (i < 2) ? -1 : 1;
        const int front = (i % 2 == 0) ? 1 : -1;
        const glm::mat4 hip = glm::translate(root, glm::vec3(0.16f * side, 0.54f, 0.32f * front));
        const float angle = swing * (front > 0 ? 1.0f : -1.0f);
        const glm::mat4 rotation = glm::rotate(glm::mat4(1.0f),
                                               glm::radians(angle), glm::vec3(1, 0, 0));
        const glm::mat4 offset = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.27f, 0.0f));
        renderer.addBox(hip * rotation * offset, glm::vec3(0.12f, 0.54f, 0.12f), fur, tint);
    }
}

void addBearModel(EntityRenderer& renderer, const Entity& entity) {
    const glm::mat4 root = rootTransform(entity);
    const glm::vec3 tint = hurtTint(entity);
    const int fur = static_cast<int>(Tex::FurBrown);
    const int dark = static_cast<int>(Tex::FurDark);
    const int bone = static_cast<int>(Tex::Bone);

    const float speedFactor = std::clamp(entity.speed / 3.2f, 0.0f, 1.0f);
    const float swing = std::sin(entity.animPhase) * speedFactor * 30.0f;

    // While winding up a swipe the bear rears onto its hind legs.
    const bool rearing = entity.windup > 0.0f;
    glm::mat4 body = root;
    if (rearing) {
        body = glm::translate(root, glm::vec3(0.0f, 0.34f, -0.08f));
        body = glm::rotate(body, glm::radians(-14.0f), glm::vec3(1.0f, 0.0f, 0.0f));
    }

    // Heavy body with a shoulder hump.
    renderer.addBox(glm::translate(body, glm::vec3(0.0f, 1.05f, 0.0f)),
                    glm::vec3(0.98f, 0.92f, 1.55f), fur, tint);
    renderer.addBox(glm::translate(body, glm::vec3(0.0f, 1.50f, 0.30f)),
                    glm::vec3(0.82f, 0.42f, 0.72f), fur, tint);

    // Head and snout.
    renderer.addBox(glm::translate(body, glm::vec3(0.0f, 1.48f, 1.02f)),
                    glm::vec3(0.66f, 0.60f, 0.62f), fur, tint);
    renderer.addBox(glm::translate(body, glm::vec3(0.0f, 1.36f, 1.34f)),
                    glm::vec3(0.34f, 0.30f, 0.30f), dark, tint);
    renderer.addBox(glm::translate(body, glm::vec3(0.0f, 1.38f, 1.50f)),
                    glm::vec3(0.18f, 0.14f, 0.10f), bone, tint);

    // Ears.
    for (int side = -1; side <= 1; side += 2) {
        renderer.addBox(glm::translate(body, glm::vec3(0.23f * side, 1.82f, 0.92f)),
                        glm::vec3(0.17f, 0.19f, 0.10f), dark, tint);
    }

    // Legs.
    for (int i = 0; i < 4; ++i) {
        const int side = (i < 2) ? -1 : 1;
        const int front = (i % 2 == 0) ? 1 : -1;
        const glm::mat4 hip = glm::translate(root, glm::vec3(0.32f * side, 0.80f, 0.52f * front));
        float angle = swing * (front > 0 ? 1.0f : -1.0f);
        if (rearing && front > 0) angle = -62.0f;
        const glm::mat4 rotation = glm::rotate(glm::mat4(1.0f),
                                               glm::radians(angle), glm::vec3(1, 0, 0));
        const glm::mat4 offset = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.40f, 0.0f));
        renderer.addBox(hip * rotation * offset, glm::vec3(0.26f, 0.80f, 0.28f), fur, tint);

        // Claws.
        renderer.addBox(hip * rotation * glm::translate(glm::mat4(1.0f),
                                                        glm::vec3(0.0f, -0.78f, 0.12f * front)),
                        glm::vec3(0.20f, 0.08f, 0.12f), bone, tint);
    }
}

void addSoldierModel(EntityRenderer& renderer, const Entity& entity) {
    const glm::mat4 root = rootTransform(entity);
    const glm::vec3 tint = hurtTint(entity);
    const int shirt = (entity.team == 2) ? static_cast<int>(Tex::ShirtRed)
                                         : static_cast<int>(Tex::ShirtBlue);
    const int skin = static_cast<int>(Tex::Skin);
    const int pants = static_cast<int>(Tex::Pants);
    const int stone = static_cast<int>(Tex::Stone);
    const int wood = static_cast<int>(Tex::LogSide);

    const float speedFactor = std::clamp(entity.speed / 4.2f, 0.0f, 1.0f);
    const float swing = std::sin(entity.animPhase) * speedFactor * 34.0f;
    const bool attacking = entity.attackAnim > 0.0f;

    for (int side = -1; side <= 1; side += 2) {
        const glm::mat4 hip = glm::translate(root, glm::vec3(0.15f * side, 0.72f, 0.0f));
        const glm::mat4 rotation = glm::rotate(glm::mat4(1.0f),
                                               glm::radians(swing * static_cast<float>(side)),
                                               glm::vec3(1, 0, 0));
        renderer.addBox(hip * rotation * glm::translate(glm::mat4(1.0f),
                                                        glm::vec3(0.0f, -0.28f, 0.0f)),
                        glm::vec3(0.22f, 0.56f, 0.24f), pants, tint);
    }

    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.05f, 0.0f)),
                    glm::vec3(0.52f, 0.62f, 0.30f), shirt, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.30f, 0.16f)),
                    glm::vec3(0.36f, 0.07f, 0.05f), pants, glm::vec3(0.62f));

    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.62f, 0.0f)),
                    glm::vec3(0.36f, 0.36f, 0.36f), skin, tint);
    renderer.addBox(glm::translate(root, glm::vec3(0.0f, 1.80f, 0.0f)),
                    glm::vec3(0.38f, 0.07f, 0.38f), shirt, tint);

    // Arms: the right arm lifts when attacking.
    for (int side = -1; side <= 1; side += 2) {
        const glm::mat4 shoulder = glm::translate(root, glm::vec3(0.34f * side, 1.30f, 0.0f));
        float angle = swing * static_cast<float>(side) * 0.6f;
        if (attacking) angle = (side > 0) ? -78.0f : -18.0f;
        const glm::mat4 rotation = glm::rotate(glm::mat4(1.0f), glm::radians(angle),
                                               glm::vec3(1, 0, 0));
        renderer.addBox(shoulder * rotation * glm::translate(glm::mat4(1.0f),
                                                             glm::vec3(0.0f, -0.28f, 0.0f)),
                        glm::vec3(0.16f, 0.56f, 0.18f), skin, tint);
    }

    const glm::mat4 hand = glm::translate(root, glm::vec3(0.42f, 0.92f, 0.16f));

    if (entity.role == 1) {
        // Simple bow held out to the side.
        const glm::mat4 bow = glm::translate(hand, glm::vec3(0.04f, 0.10f, 0.10f));
        renderer.addBox(bow * glm::rotate(glm::mat4(1.0f), glm::radians(18.0f),
                                          glm::vec3(0, 0, 1)),
                        glm::vec3(0.05f, 0.34f, 0.05f), wood, tint);
        renderer.addBox(bow * glm::rotate(glm::mat4(1.0f), glm::radians(-18.0f),
                                          glm::vec3(0, 0, 1)),
                        glm::vec3(0.05f, 0.34f, 0.05f), wood, tint);
    } else {
        renderer.addBox(glm::translate(hand, glm::vec3(0.0f, 0.06f, 0.06f)),
                        glm::vec3(0.16f, 0.06f, 0.08f), wood, tint);
        renderer.addBox(glm::translate(hand, glm::vec3(0.0f, 0.36f, 0.06f)),
                        glm::vec3(0.07f, 0.54f, 0.07f), stone, tint);
    }
}

} // namespace

const char* villagerJobName(VillagerJob job) {
    switch (job) {
        case VillagerJob::Lumberjack: return "Lumberjack";
        case VillagerJob::Farmer: return "Farmer";
        case VillagerJob::Builder: return "Builder";
        case VillagerJob::Guard: return "Guard";
        default: return "Idle";
    }
}

float EntitySystem::rand01() {
    m_rng ^= m_rng << 13;
    m_rng ^= m_rng >> 17;
    m_rng ^= m_rng << 5;
    return static_cast<float>(m_rng & 0xFFFFFFU) / 16777215.0f;
}

float EntitySystem::randRange(float minValue, float maxValue) {
    return minValue + (maxValue - minValue) * rand01();
}

float EntitySystem::groundHeight(const World& world, float x, float z) const {
    const int ix = static_cast<int>(std::floor(x));
    const int iz = static_cast<int>(std::floor(z));
    if (ix < 0 || iz < 0 || ix >= WORLD_W || iz >= WORLD_D) return -100.0f;

    const int h = world.surfaceHeight(ix, iz);
    if (h < 0) return -100.0f;
    return static_cast<float>(h) + 1.0f;
}

float EntitySystem::terrainHeight(const World& world, float x, float z) const {
    const int ix = static_cast<int>(std::floor(x));
    const int iz = static_cast<int>(std::floor(z));
    if (ix < 1 || iz < 1 || ix >= WORLD_W - 1 || iz >= WORLD_D - 1) return -100.0f;

    for (int y = CHUNK_H - 1; y >= 1; --y) {
        const std::uint8_t id = world.getBlock(ix, y, iz);
        if (id == static_cast<std::uint8_t>(BlockId::Grass) ||
            id == static_cast<std::uint8_t>(BlockId::Dirt) ||
            id == static_cast<std::uint8_t>(BlockId::Sand) ||
            id == static_cast<std::uint8_t>(BlockId::Stone) ||
            id == static_cast<std::uint8_t>(BlockId::Cobble) ||
            id == static_cast<std::uint8_t>(BlockId::Farmland)) {
            return static_cast<float>(y) + 1.0f;
        }
    }
    return -100.0f;
}

bool EntitySystem::walkable(const World& world, float x, float z, float currentGround) const {    const float g = groundHeight(world, x, z);
    if (g < 0.0f) return false;
    if (g < static_cast<float>(SEA_LEVEL) + 1.0f) return false;
    if (g > currentGround + 1.05f) return false;
    if (g < currentGround - 8.0f) return false;
    return true;
}

bool EntitySystem::moveToward(Entity& entity, const glm::vec3& target, float speed,
                              float deltaSeconds, World& world) {
    glm::vec3 delta(target.x - entity.position.x, 0.0f, target.z - entity.position.z);
    const float distance = glm::length(delta);
    if (distance < 0.20f) {
        entity.speed = 0.0f;
        return true;
    }

    glm::vec3 direction = delta / distance;

    const float stepLength = std::min(distance, speed * deltaSeconds);
    const float nextX = entity.position.x + direction.x * stepLength;
    const float nextZ = entity.position.z + direction.z * stepLength;

    const float currentGround = groundHeight(world, entity.position.x, entity.position.z);
    float gx = nextX;
    float gz = nextZ;

    if (!walkable(world, nextX, nextZ, currentGround)) {
        // Slide along whichever axis is still open.
        const bool canX = walkable(world, nextX, entity.position.z, currentGround);
        const bool canZ = walkable(world, entity.position.x, nextZ, currentGround);
        if (canX) {
            gz = entity.position.z;
        } else if (canZ) {
            gx = entity.position.x;
        } else {
            entity.speed = 0.0f;
            entity.hasTarget = false;
            return false;
        }
    }

    entity.position.x = gx;
    entity.position.z = gz;

    // Entities stay glued to the walkable ground instead of interpolating,
    // otherwise they can ratchet themselves up walls and roofs.
    const float ground = groundHeight(world, gx, gz);
    if (ground > 0.0f) entity.position.y = ground;

    entity.yaw = std::atan2(direction.x, direction.z);
    entity.speed = speed;
    entity.animPhase += deltaSeconds * speed * 2.6f;

    return distance <= 0.25f;
}

void EntitySystem::wander(Entity& entity, World& world, float radius, float speed,
                          float deltaSeconds) {
    if (!entity.hasTarget || xzDistance(entity.position, entity.target) < 0.6f) {
        for (int attempt = 0; attempt < 10; ++attempt) {
            const float angle = rand01() * 2.0f * kPi;
            const float distance = randRange(1.5f, radius);
            const float tx = entity.home.x + std::cos(angle) * distance;
            const float tz = entity.home.z + std::sin(angle) * distance;
            const float g = groundHeight(world, tx, tz);
            if (g < static_cast<float>(SEA_LEVEL) + 1.0f) continue;
            if (std::abs(g - entity.position.y) > 1.0f) continue;

            entity.target = glm::vec3(tx, g, tz);
            entity.hasTarget = true;
            break;
        }
    }

    if (moveToward(entity, entity.target, speed, deltaSeconds, world)) {
        entity.hasTarget = false;
    }
}

Entity EntitySystem::makeVillager(World& world, const glm::vec3& position, VillagerJob job) {
    (void)world;
    Entity entity;
    entity.id = m_nextId++;
    entity.kind = EntityKind::Villager;
    entity.job = job;
    entity.position = position;
    entity.target = position;
    entity.home = position;
    entity.health = 55.0f;
    entity.maxHealth = 55.0f;
    if (job == VillagerJob::Guard) {
        entity.health = 90.0f;
        entity.maxHealth = 90.0f;
    }
    entity.hunger = randRange(70.0f, 100.0f);
    entity.energy = randRange(70.0f, 100.0f);
    entity.yaw = rand01() * 2.0f * kPi;
    entity.variant = static_cast<int>(rand01() * 3.0f) % 3;
    return entity;
}

Entity EntitySystem::makeAnimal(World& world, EntityKind kind, const glm::vec3& position) {
    (void)world;
    Entity entity;
    entity.id = m_nextId++;
    entity.kind = kind;
    entity.position = position;
    entity.target = position;
    entity.home = position;
    entity.yaw = rand01() * 2.0f * kPi;
    entity.hostile = (kind == EntityKind::Wolf);

    switch (kind) {
        case EntityKind::Deer:
            entity.health = entity.maxHealth = 22.0f;
            break;
        case EntityKind::Boar:
            entity.health = entity.maxHealth = 38.0f;
            break;
        case EntityKind::Wolf:
            entity.health = entity.maxHealth = 24.0f;
            break;
        case EntityKind::Bear:
            entity.health = entity.maxHealth = 70.0f;
            break;
        default:
            entity.health = entity.maxHealth = 20.0f;
            break;
    }

    return entity;
}

glm::vec3 EntitySystem::findAnimalSpot(World& world, float minRadius, float maxRadius) {
    for (int attempt = 0; attempt < 60; ++attempt) {
        const float angle = rand01() * 2.0f * kPi;
        const float radius = randRange(minRadius, maxRadius);
        const float x = m_center.x + std::cos(angle) * radius;
        const float z = m_center.z + std::sin(angle) * radius;

        const int ix = static_cast<int>(std::floor(x));
        const int iz = static_cast<int>(std::floor(z));
        if (ix < 3 || iz < 3 || ix >= WORLD_W - 3 || iz >= WORLD_D - 3) continue;

        const int h = world.surfaceHeight(ix, iz);
        if (h <= SEA_LEVEL + 1 || h >= CHUNK_H - 10) continue;

        const std::uint8_t top = world.getBlock(ix, h, iz);
        if (top != static_cast<std::uint8_t>(BlockId::Grass) &&
            top != static_cast<std::uint8_t>(BlockId::Sand)) {
            continue;
        }

        return glm::vec3(x, static_cast<float>(h) + 1.0f, z);
    }

    return glm::vec3(0.0f);
}

glm::vec3 EntitySystem::findWolfSpot(World& world) {
    // Wolves may come out of the forest, so ignore trees/leaves and look for
    // the solid ground underneath instead of a clear grass surface.
    for (int attempt = 0; attempt < 120; ++attempt) {
        const float angle = rand01() * 2.0f * kPi;
        const float radius = randRange(32.0f, 54.0f);
        const float x = m_center.x + std::cos(angle) * radius;
        const float z = m_center.z + std::sin(angle) * radius;

        const float ground = terrainHeight(world, x, z);
        if (ground < static_cast<float>(SEA_LEVEL) + 1.0f) continue;
        if (ground >= static_cast<float>(CHUNK_H) - 8.0f) continue;

        return glm::vec3(x, ground, z);
    }

    return glm::vec3(0.0f);
}

void EntitySystem::setup(World& world, const VillageLayout& layout) {
    m_entities.clear();
    m_trees = layout.trees;
    m_treeOwners.assign(m_trees.size(), -1);
    m_buildSites = layout.buildSites;
    m_farms = layout.farms;
    m_homes = layout.houses;
    m_center = layout.center;
    m_nextId = 1;
    m_wolfTimer = 18.0f;

    if (layout.houses.empty()) {
        std::printf("[Entities] village has no houses, skipping spawn\n");
        return;
    }

    const VillagerJob jobs[] = {
        VillagerJob::Lumberjack,
        VillagerJob::Farmer,
        VillagerJob::Builder,
        VillagerJob::Guard,
        VillagerJob::Lumberjack,
    };

    for (int i = 0; i < 5; ++i) {
        const glm::vec3 home = layout.houses[static_cast<std::size_t>(i) % layout.houses.size()];
        glm::vec3 spawn(home.x + randRange(-0.3f, 0.3f), home.y,
                        home.z + randRange(-0.3f, 0.3f));
        const float g = groundHeight(world, spawn.x, spawn.z);
        if (g > 0.0f && g < static_cast<float>(layout.groundY) + 3.0f) {
            spawn.y = g;
        } else {
            spawn = m_center + glm::vec3(0.0f, 0.0f, 6.0f);
            spawn.y = static_cast<float>(layout.groundY) + 1.0f;
        }

        Entity villager = makeVillager(world, spawn, jobs[i]);
        villager.home = home;
        m_entities.push_back(villager);
    }

    for (int i = 0; i < 8; ++i) {
        const glm::vec3 spot = findAnimalSpot(world, 18.0f, 52.0f);
        if (spot.y <= 0.0f) continue;
        m_entities.push_back(makeAnimal(world, EntityKind::Deer, spot));
    }

    for (int i = 0; i < 5; ++i) {
        const glm::vec3 spot = findAnimalSpot(world, 22.0f, 56.0f);
        if (spot.y <= 0.0f) continue;
        Entity boar = makeAnimal(world, EntityKind::Boar, spot);
        if (rand01() < 0.3f) {
            boar.variant = 1;
            boar.health = boar.maxHealth = 70.0f;
        }
        m_entities.push_back(boar);
    }

    for (int i = 0; i < 2; ++i) {
        const glm::vec3 spot = findAnimalSpot(world, 46.0f, 64.0f);
        if (spot.y <= 0.0f) continue;
        m_entities.push_back(makeAnimal(world, EntityKind::Bear, spot));
    }

    std::printf("[Entities] spawned %d villagers, %d animals\n",
                villagerCount(), animalCount());
}

void EntitySystem::update(float deltaSeconds, World& world, const GameTime& time,
                          Settlement& settlement, Survival& survival,
                          const glm::vec3& playerPos, bool playerAlive) {
    m_wolfTimer -= deltaSeconds;

    for (int i = 0; i < static_cast<int>(m_entities.size()); ++i) {
        Entity& entity = m_entities[static_cast<std::size_t>(i)];
        entity.speed = 0.0f;

        if (!entity.alive) {
            // Fallen soldiers come back at their base while the battle runs.
            if (entity.kind == EntityKind::Soldier && m_battleActive) {
                entity.respawnTimer -= deltaSeconds;
                if (entity.respawnTimer <= 0.0f) {
                    entity.alive = true;
                    entity.health = entity.maxHealth;
                    entity.position = entity.spawnPos;
                    entity.hurtFlash = 0.0f;
                    entity.attackCooldown = 1.0f;
                    entity.attackAnim = 0.0f;
                    entity.windup = 0.0f;
                }
            }
            continue;
        }

        entity.hurtFlash = std::max(0.0f, entity.hurtFlash - deltaSeconds * 1.6f);
        entity.attackAnim = std::max(0.0f, entity.attackAnim - deltaSeconds);
        entity.attackCooldown = std::max(0.0f, entity.attackCooldown - deltaSeconds);
        entity.stateTimer -= deltaSeconds;
        entity.lifetime += deltaSeconds;

        if (entity.kind == EntityKind::Soldier) {
            updateSoldier(entity, i, deltaSeconds, world, survival, playerPos, playerAlive);
        } else if (entity.kind == EntityKind::Villager) {
            updateVillager(entity, i, deltaSeconds, world, time, settlement, survival,
                           playerPos, playerAlive);
        } else {
            updateAnimal(entity, i, deltaSeconds, world, time, settlement, survival,
                         playerPos, playerAlive);
        }

        if (entity.speed < 0.05f) {
            entity.animPhase += deltaSeconds * 1.2f;
        }
    }

    const float hour = time.hour();
    const bool night = (hour >= 20.0f || hour < 6.0f);

    if (!m_battleActive && night && m_wolfTimer <= 0.0f && hostileCount() < 3) {
        m_wolfTimer = 30.0f;
        const glm::vec3 spot = findWolfSpot(world);
        if (spot.y > 0.0f) {
            Entity wolf = makeAnimal(world, EntityKind::Wolf, spot);
            wolf.hostile = true;

            // From the second night on, some wolves are bigger alphas.
            if (time.day() >= 2 && rand01() < 0.35f) {
                wolf.variant = 1;
                wolf.health = wolf.maxHealth = 48.0f;
                std::printf("[Entities] an alpha wolf leads the pack\n");
            }

            m_entities.push_back(wolf);
            std::printf("[Entities] wolves are circling the village\n");
        }
    }

    // Wild animals wander back in over time so hunting never empties the island.
    m_animalTimer -= deltaSeconds;
    if (!m_battleActive && m_animalTimer <= 0.0f) {
        m_animalTimer = 55.0f;

        int deer = 0;
        int boar = 0;
        int bear = 0;
        for (const Entity& other : m_entities) {
            if (!other.alive) continue;
            if (other.kind == EntityKind::Deer) ++deer;
            else if (other.kind == EntityKind::Boar) ++boar;
            else if (other.kind == EntityKind::Bear) ++bear;
        }

        EntityKind spawnKind = EntityKind::Deer;
        bool wanted = false;
        if (deer < 8) {
            spawnKind = EntityKind::Deer;
            wanted = true;
        } else if (boar < 5) {
            spawnKind = EntityKind::Boar;
            wanted = true;
        } else if (bear < 2) {
            spawnKind = EntityKind::Bear;
            wanted = true;
        }

        if (wanted) {
            const glm::vec3 spot = findAnimalSpot(world, 28.0f, 58.0f);
            if (spot.y > 0.0f) {
                Entity animal = makeAnimal(world, spawnKind, spot);
                if (spawnKind == EntityKind::Boar && rand01() < 0.35f) {
                    animal.variant = 1;
                    animal.health = animal.maxHealth = 70.0f;
                }
                m_entities.push_back(animal);
            }
        }
    }

    // Clean up dead entities.
    bool removedVillager = false;
    for (int i = static_cast<int>(m_entities.size()) - 1; i >= 0; --i) {
        Entity& entity = m_entities[static_cast<std::size_t>(i)];
        if (entity.alive) continue;
        if (entity.kind == EntityKind::Soldier) continue; // kept for respawning

        if (entity.kind == EntityKind::Villager) {
            removedVillager = true;
            for (std::size_t t = 0; t < m_treeOwners.size(); ++t) {
                if (m_treeOwners[t] == entity.id) m_treeOwners[t] = -1;
            }
        }

        m_entities.erase(m_entities.begin() + i);
    }
    (void)removedVillager;

    if (m_battleActive) {
        m_battleTimer -= deltaSeconds;
        updateArrows(deltaSeconds, world, survival, playerPos, playerAlive);

        if (m_blueKills >= 15 || m_redKills >= 15 || m_battleTimer <= 0.0f) {
            m_battleActive = false;
            if (m_blueKills > m_redKills) {
                m_battleWinner = 1;
            } else if (m_redKills > m_blueKills) {
                m_battleWinner = 2;
            } else {
                m_battleWinner = 3; // draw
            }
            std::printf("[War] battle over: blue %d - %d red\n", m_blueKills, m_redKills);
        }
    }

    settlement.population = villagerCount();
}

void EntitySystem::updateVillager(Entity& entity, int index, float deltaSeconds, World& world,
                                  const GameTime& time, Settlement& settlement,
                                  Survival& survival, const glm::vec3& playerPos,
                                  bool playerAlive) {
    (void)index;
    (void)playerPos;
    (void)playerAlive;

    const float hour = time.hour();
    const bool night = (hour >= 20.0f || hour < 6.0f);

    if (entity.hunger > 0.0f) {
        entity.hunger = std::max(0.0f, entity.hunger - deltaSeconds * 0.22f);
    }

    if (night) {
        const int threat = findNearestHostile(entity.position, 13.0f);

        // Guards stay awake and fight; everyone else either sleeps or runs to
        // the plaza when a predator gets close to the houses.
        if (entity.job != VillagerJob::Guard && threat < 0) {
            entity.sleeping = true;
            entity.energy = std::min(100.0f, entity.energy + deltaSeconds * 9.0f);
            if (entity.health < entity.maxHealth) {
                entity.health = std::min(entity.maxHealth, entity.health + deltaSeconds * 0.8f);
            }
            if (xzDistance(entity.position, entity.home) > 0.9f) {
                moveToward(entity, entity.home, 2.6f, deltaSeconds, world);
            }
            return;
        }

        entity.sleeping = false;

        if (entity.job != VillagerJob::Guard) {
            entity.energy = std::min(100.0f, entity.energy + deltaSeconds * 3.0f);
            const glm::vec3 rally = m_center + glm::vec3(0.0f, 0.0f, 6.0f);
            if (xzDistance(entity.position, rally) > 2.0f) {
                moveToward(entity, rally, 3.5f, deltaSeconds, world);
            }
            return;
        }

        // Guard falls through to the job switch below.
        entity.energy = std::min(100.0f, entity.energy + deltaSeconds * 4.0f);
    } else {
        entity.sleeping = false;
        entity.energy = std::min(100.0f, entity.energy + deltaSeconds * 1.2f);
        if (entity.hunger > 50.0f && entity.health < entity.maxHealth) {
            entity.health = std::min(entity.maxHealth, entity.health + deltaSeconds * 1.1f);
        }
    }

    if (entity.hunger < 32.0f) {
        if (settlement.food <= 0) {
            entity.hunger = std::max(0.0f, entity.hunger);
        } else if (xzDistance(entity.position, entity.home) < 2.5f) {
            entity.actionTimer += deltaSeconds;
            if (entity.actionTimer > 1.0f) {
                entity.actionTimer = 0.0f;
                --settlement.food;
                entity.hunger = 100.0f;
            }
            return;
        } else {
            if (moveToward(entity, entity.home, 2.8f, deltaSeconds, world)) {
                entity.hasTarget = false;
            }
            return;
        }
    }

    switch (entity.job) {
        case VillagerJob::Lumberjack: {
            if (!entity.hasWork) {
                int best = -1;
                float bestDistance = 1.0e9f;
                for (std::size_t t = 0; t < m_trees.size(); ++t) {
                    if (m_treeOwners[t] != -1) continue;
                    const glm::vec3 treePos(static_cast<float>(m_trees[t].x) + 0.5f,
                                            static_cast<float>(m_trees[t].y + 1),
                                            static_cast<float>(m_trees[t].z) + 0.5f);
                    const float distance = xzDistance(entity.position, treePos);
                    if (distance < bestDistance && distance < 70.0f) {
                        bestDistance = distance;
                        best = static_cast<int>(t);
                    }
                }

                if (best < 0) {
                    wander(entity, world, 6.0f, 1.6f, deltaSeconds);
                    return;
                }

                m_treeOwners[static_cast<std::size_t>(best)] = entity.id;
                entity.workBlock = m_trees[static_cast<std::size_t>(best)];
                entity.hasWork = true;
                entity.actionTimer = 0.0f;
            }

            const glm::vec3 treePos(static_cast<float>(entity.workBlock.x) + 0.5f,
                                    static_cast<float>(entity.workBlock.y + 1),
                                    static_cast<float>(entity.workBlock.z) + 0.5f);
            const float distance = xzDistance(entity.position, treePos);
            if (distance > 1.9f) {
                moveToward(entity, treePos, 2.3f, deltaSeconds, world);
                return;
            }

            entity.yaw = std::atan2(treePos.x - entity.position.x, treePos.z - entity.position.z);
            entity.actionTimer += deltaSeconds;
            entity.attackAnim = 0.28f;

            if (entity.actionTimer > 1.7f) {
                entity.actionTimer = 0.0f;

                int logs = 0;
                for (int dy = 0; dy < 7; ++dy) {
                    const int y = entity.workBlock.y + dy;
                    if (world.getBlock(entity.workBlock.x, y, entity.workBlock.z) ==
                        static_cast<std::uint8_t>(BlockId::Wood)) {
                        world.setBlock(entity.workBlock.x, y, entity.workBlock.z, 0);
                        ++logs;
                    } else if (dy > 0) {
                        break;
                    }
                }

                // Clear the canopy so chopped trees do not float.
                for (int dy = 2; dy <= 6; ++dy) {
                    for (int dz = -2; dz <= 2; ++dz) {
                        for (int dx = -2; dx <= 2; ++dx) {
                            const int y = entity.workBlock.y + dy;
                            if (world.getBlock(entity.workBlock.x + dx, y,
                                               entity.workBlock.z + dz) ==
                                static_cast<std::uint8_t>(BlockId::Leaves)) {
                                world.setBlock(entity.workBlock.x + dx, y,
                                               entity.workBlock.z + dz, 0);
                            }
                        }
                    }
                }

                settlement.wood += logs;

                for (std::size_t t = 0; t < m_trees.size(); ++t) {
                    if (m_trees[t] == entity.workBlock) {
                        m_treeOwners[t] = -2; // depleted
                        break;
                    }
                }

                entity.hasWork = false;
            }
            return;
        }

        case VillagerJob::Farmer: {
            if (m_farms.empty()) {
                wander(entity, world, 5.0f, 1.4f, deltaSeconds);
                return;
            }

            if (!entity.hasWork) {
                entity.workIndex = static_cast<int>(rand01() * static_cast<float>(m_farms.size())) %
                                   static_cast<int>(m_farms.size());
                entity.workBlock = m_farms[static_cast<std::size_t>(entity.workIndex)];
                entity.hasWork = true;
                entity.actionTimer = 0.0f;
            }

            const glm::vec3 farmPos(static_cast<float>(entity.workBlock.x) + 0.5f,
                                    static_cast<float>(entity.workBlock.y + 1),
                                    static_cast<float>(entity.workBlock.z) + 0.5f);
            if (xzDistance(entity.position, farmPos) > 1.2f) {
                moveToward(entity, farmPos, 2.1f, deltaSeconds, world);
                return;
            }

            entity.attackAnim = 0.2f;
            entity.actionTimer += deltaSeconds;
            if (entity.actionTimer > 3.2f) {
                entity.actionTimer = 0.0f;
                settlement.food += 2;
                entity.hasWork = false;
            }
            return;
        }

        case VillagerJob::Builder: {
            if (!entity.hasWork) {
                if (m_buildSites.empty() || settlement.wood < 12) {
                    wander(entity, world, 7.0f, 1.5f, deltaSeconds);
                    return;
                }

                entity.workBlock = m_buildSites.back();
                m_buildSites.pop_back();
                entity.hasWork = true;
                entity.workStep = 0;
                entity.actionTimer = 0.0f;
                settlement.wood -= 12;
                std::printf("[Builder] started a new hut\n");
            }

            const glm::vec3 standPos(static_cast<float>(entity.workBlock.x) + 0.5f,
                                     static_cast<float>(entity.workBlock.y + 1),
                                     static_cast<float>(entity.workBlock.z) + 3.4f);
            if (xzDistance(entity.position, standPos) > 1.2f) {
                moveToward(entity, standPos, 2.4f, deltaSeconds, world);
                return;
            }

            entity.yaw = std::atan2(static_cast<float>(entity.workBlock.x) - entity.position.x,
                                    static_cast<float>(entity.workBlock.z) - entity.position.z);
            entity.attackAnim = 0.2f;
            entity.actionTimer += deltaSeconds;

            if (entity.actionTimer >= 0.16f) {
                entity.actionTimer = 0.0f;

                const std::vector<HutBlock>& plan = hutBlueprint();
                while (entity.workStep < static_cast<int>(plan.size())) {
                    const HutBlock& part = plan[static_cast<std::size_t>(entity.workStep)];
                    ++entity.workStep;

                    const int x = entity.workBlock.x + part.x;
                    const int y = entity.workBlock.y + part.y;
                    const int z = entity.workBlock.z + part.z;
                    if (world.getBlock(x, y, z) == 0) {
                        world.setBlock(x, y, z, static_cast<std::uint8_t>(part.id));
                        break;
                    }
                }

                if (entity.workStep >= static_cast<int>(plan.size())) {
                    glm::vec3 doorPos(static_cast<float>(entity.workBlock.x) + 0.5f,
                                      static_cast<float>(entity.workBlock.y + 1),
                                      static_cast<float>(entity.workBlock.z) + 3.2f);
                    m_homes.push_back(doorPos);
                    settlement.capacity = std::min(12, settlement.capacity + 1);
                    entity.hasWork = false;
                    std::printf("[Builder] finished a hut (%d homes)\n",
                                static_cast<int>(m_homes.size()));
                }
            }
            return;
        }

        case VillagerJob::Guard: {
            const int target = findNearestHostile(entity.position, 30.0f);
            if (target >= 0) {
                Entity& enemy = m_entities[static_cast<std::size_t>(target)];
                const float distance = xzDistance(entity.position, enemy.position);
                if (distance > 1.9f) {
                    moveToward(entity, enemy.position, 4.0f, deltaSeconds, world);
                } else {
                    entity.yaw = std::atan2(enemy.position.x - entity.position.x,
                                            enemy.position.z - entity.position.z);
                    if (entity.attackCooldown <= 0.0f) {
                        entity.attackCooldown = 0.8f;
                        entity.attackAnim = 0.3f;
                        damageEntity(target, 15.0f + static_cast<float>(entity.rank) * 7.0f,
                                     entity.position, survival, false);
                    }
                }
                return;
            }

            if (!entity.hasTarget || entity.stateTimer <= 0.0f) {
                const float angle = rand01() * 2.0f * kPi;
                const float radius = randRange(4.0f, 10.0f);
                const float tx = m_center.x + std::cos(angle) * radius;
                const float tz = m_center.z + std::sin(angle) * radius;
                const float g = groundHeight(world, tx, tz);
                entity.target = glm::vec3(tx, (g > 0.0f) ? g : m_center.y, tz);
                entity.hasTarget = true;
                entity.stateTimer = randRange(4.0f, 9.0f);
            }

            if (moveToward(entity, entity.target, 1.9f, deltaSeconds, world)) {
                entity.hasTarget = false;
            }
            return;
        }

        default: {
            if (!entity.hasTarget || entity.stateTimer <= 0.0f) {
                wander(entity, world, 7.0f, 1.5f, deltaSeconds);
                entity.stateTimer = randRange(4.0f, 8.0f);
            }
            moveToward(entity, entity.target, 1.5f, deltaSeconds, world);
            return;
        }
    }
}

void EntitySystem::updateAnimal(Entity& entity, int index, float deltaSeconds, World& world,
                                const GameTime& time, Settlement& settlement,
                                Survival& survival, const glm::vec3& playerPos,
                                bool playerAlive) {
    (void)settlement;

    const float hour = time.hour();
    const bool night = (hour >= 20.0f || hour < 6.0f);

    if (entity.kind == EntityKind::Deer) {
        float threatDistance = 1.0e9f;
        glm::vec3 threatPos = entity.position;

        if (playerAlive) {
            const float distance = xzDistance(entity.position, playerPos);
            if (distance < 9.0f) {
                threatDistance = distance;
                threatPos = playerPos;
            }
        }

        for (const Entity& other : m_entities) {
            if (!other.alive || other.kind == EntityKind::Deer) continue;
            if (other.kind != EntityKind::Wolf && other.kind != EntityKind::Bear) continue;
            const float distance = xzDistance(entity.position, other.position);
            if (distance < 8.0f && distance < threatDistance) {
                threatDistance = distance;
                threatPos = other.position;
            }
        }

        if (threatDistance < 1.0e9f) {
            glm::vec3 away = entity.position - threatPos;
            away.y = 0.0f;
            if (glm::length(away) < 0.01f) away = glm::vec3(1.0f, 0.0f, 0.0f);
            away = glm::normalize(away);
            const glm::vec3 target = entity.position + away * 9.0f;
            moveToward(entity, target, 4.2f, deltaSeconds, world);
            return;
        }

        wander(entity, world, 12.0f, 1.8f, deltaSeconds);
        return;
    }

    if (entity.kind == EntityKind::Bear) {
        const bool aggressive = entity.hurtFlash > 0.0f;

        if (playerAlive) {
            const float distance = xzDistance(entity.position, playerPos);
            const float trigger = aggressive ? 20.0f : 11.0f;

            // Rearing up is the bear's telegraph: stand still, then swipe.
            if (entity.windup > 0.0f) {
                entity.yaw = std::atan2(playerPos.x - entity.position.x,
                                        playerPos.z - entity.position.z);
                entity.windup -= deltaSeconds;

                // A step out of reach makes the heavy swipe miss.
                if (distance > 4.0f) {
                    entity.windup = 0.0f;
                } else if (entity.windup <= 0.0f) {
                    entity.attackCooldown = 1.8f;
                    entity.attackAnim = 0.4f;
                    survival.damage(18.0f);
                    survival.knockback = 5.5f;
                }
                return;
            }

            if (distance < trigger) {
                if (distance > 2.4f) {
                    moveToward(entity, playerPos, 3.2f, deltaSeconds, world);
                } else {
                    entity.yaw = std::atan2(playerPos.x - entity.position.x,
                                            playerPos.z - entity.position.z);
                    if (entity.attackCooldown <= 0.0f) {
                        entity.windup = 0.6f;
                    }
                }
                return;
            }
        }

        wander(entity, world, 14.0f, 1.5f, deltaSeconds);
        return;
    }

    if (entity.kind == EntityKind::Boar) {
        const bool aggressive = night || entity.hurtFlash > 0.0f;
        if (playerAlive) {
            const float distance = xzDistance(entity.position, playerPos);
            const float trigger = aggressive ? 15.0f : ((entity.variant == 1) ? 6.0f : 5.5f);
            if (distance < trigger) {
                if (distance > 1.6f) {
                    moveToward(entity, playerPos, (entity.variant == 1) ? 4.6f : 3.3f,
                               deltaSeconds, world);
                } else {
                    entity.yaw = std::atan2(playerPos.x - entity.position.x,
                                            playerPos.z - entity.position.z);
                    if (entity.attackCooldown <= 0.0f) {
                        entity.attackCooldown = (entity.variant == 1) ? 1.2f : 1.4f;
                        entity.attackAnim = 0.3f;
                        survival.damage((entity.variant == 1) ? 14.0f : 9.0f);
                        survival.knockback = (entity.variant == 1) ? 3.5f : 0.0f;
                    }
                }
                return;
            }
        }

        wander(entity, world, 10.0f, 1.4f, deltaSeconds);
        return;
    }

    // Wolf.
    if (!night) {
        // Wolves retreat and vanish when the sun comes up.
        entity.hurtFlash = std::max(0.0f, entity.hurtFlash - deltaSeconds);
        glm::vec3 away = entity.position - playerPos;
        away.y = 0.0f;
        if (glm::length(away) > 0.01f) {
            away = glm::normalize(away);
            moveToward(entity, entity.position + away * 14.0f, 3.6f, deltaSeconds, world);
        }
        if (entity.lifetime > 25.0f) entity.alive = false;
        return;
    }

    int targetIndex = -1;
    float targetDistance = 1.0e9f;

    for (int i = 0; i < static_cast<int>(m_entities.size()); ++i) {
        if (i == index) continue;
        const Entity& other = m_entities[static_cast<std::size_t>(i)];
        if (!other.alive || other.kind != EntityKind::Villager) continue;

        // Sleeping villagers are hard to notice; awake ones are fair game.
        const float range = other.sleeping ? 4.5f : 30.0f;
        const float distance = xzDistance(entity.position, other.position);
        if (distance < targetDistance && distance < range) {
            targetDistance = distance;
            targetIndex = i;
        }
    }

    const float playerDistance = playerAlive ? xzDistance(entity.position, playerPos) : 1.0e9f;

    // Wolves prefer an easy player target, then awake villagers.
    if (playerAlive && playerDistance < 24.0f && playerDistance < targetDistance + 8.0f) {
        if (playerDistance > 1.5f) {
            moveToward(entity, playerPos, 3.8f, deltaSeconds, world);
        } else if (entity.attackCooldown <= 0.0f) {
            entity.attackCooldown = 1.2f;
            entity.attackAnim = 0.3f;
            survival.damage((entity.variant == 1) ? 10.0f : 7.0f);
        }
        return;
    }

    if (targetIndex >= 0) {
        const Entity& target = m_entities[static_cast<std::size_t>(targetIndex)];
        if (targetDistance > 1.5f) {
            moveToward(entity, target.position, 3.8f, deltaSeconds, world);
        } else if (entity.attackCooldown <= 0.0f) {
            entity.attackCooldown = 1.5f;
            entity.attackAnim = 0.3f;
            damageEntity(targetIndex, (entity.variant == 1) ? 7.5f : 5.0f, entity.position,
                         survival, false);
        }
        return;
    }

    if (playerAlive && playerDistance < 30.0f) {
        if (playerDistance > 1.5f) {
            moveToward(entity, playerPos, 3.8f, deltaSeconds, world);
        } else if (entity.attackCooldown <= 0.0f) {
            entity.attackCooldown = 1.2f;
            entity.attackAnim = 0.3f;
            survival.damage((entity.variant == 1) ? 10.0f : 7.0f);
        }
        return;
    }

    wander(entity, world, 16.0f, 2.2f, deltaSeconds);
}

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
    soldier.hunger = 100.0f;
    soldier.energy = 100.0f;
    soldier.yaw = (team == 1) ? 1.5708f : -1.5708f;
    soldier.variant = team;
    return soldier;
}

void EntitySystem::beginBattle(World& world, const glm::vec3& center) {
    endBattle();

    m_blueSpawn = center + glm::vec3(-16.0f, 0.0f, 0.0f);
    m_redSpawn = center + glm::vec3(16.0f, 0.0f, 0.0f);

    float ground = groundHeight(world, m_blueSpawn.x, m_blueSpawn.z);
    if (ground > 0.0f) m_blueSpawn.y = ground;
    ground = groundHeight(world, m_redSpawn.x, m_redSpawn.z);
    if (ground > 0.0f) m_redSpawn.y = ground;

    for (int team = 1; team <= 2; ++team) {
        const glm::vec3 base = (team == 1) ? m_blueSpawn : m_redSpawn;
        for (int i = 0; i < 4; ++i) {
            glm::vec3 position = base + glm::vec3(0.0f, 0.0f, -3.0f + static_cast<float>(i) * 2.0f);
            const float g = groundHeight(world, position.x, position.z);
            if (g > 0.0f) position.y = g;
            m_entities.push_back(makeSoldier(world, position, team, (i == 3) ? 1 : 0));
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
    m_entities.erase(std::remove_if(m_entities.begin(), m_entities.end(),
                                    [](const Entity& entity) {
                                        return entity.kind == EntityKind::Soldier;
                                    }),
                     m_entities.end());
}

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
        entity.attackCooldown = 1.0f;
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
    if (team == 1) {
        ++m_blueKills;
    } else if (team == 2) {
        ++m_redKills;
    }
    std::printf("[War] kill credited to %s (blue %d - %d red)\n",
                (team == 1) ? "blue" : "red", m_blueKills, m_redKills);
}

int EntitySystem::teamAlive(int team) const {
    int count = 0;
    for (const Entity& entity : m_entities) {
        if (entity.alive && entity.kind == EntityKind::Soldier && entity.team == team) ++count;
    }
    return count;
}

void EntitySystem::spawnArrow(const glm::vec3& origin, const glm::vec3& direction, float speed,
                              float damage, int team) {
    glm::vec3 dir = direction;
    const float length = glm::length(dir);
    if (length < 0.001f) return;
    dir /= length;

    Arrow arrow;
    arrow.position = origin;
    arrow.velocity = dir * speed;
    arrow.life = 4.0f;
    arrow.damage = damage;
    arrow.team = team;
    m_arrows.push_back(arrow);
}

void EntitySystem::updateArrows(float deltaSeconds, World& world, Survival& survival,
                                const glm::vec3& playerPos, bool playerAlive) {
    for (int i = static_cast<int>(m_arrows.size()) - 1; i >= 0; --i) {
        Arrow& arrow = m_arrows[i];
        arrow.life -= deltaSeconds;
        arrow.velocity.y -= 12.0f * deltaSeconds;

        const glm::vec3 next = arrow.position + arrow.velocity * deltaSeconds;
        bool remove = arrow.life <= 0.0f;

        if (!remove) {
            const int bx = static_cast<int>(std::floor(next.x));
            const int by = static_cast<int>(std::floor(next.y));
            const int bz = static_cast<int>(std::floor(next.z));
            if (world.isSolidBlock(bx, by, bz)) remove = true;
        }

        if (!remove) {
            for (int e = 0; e < static_cast<int>(m_entities.size()); ++e) {
                const Entity& target = m_entities[static_cast<std::size_t>(e)];
                if (!target.alive || target.kind != EntityKind::Soldier) continue;
                if (target.team == arrow.team) continue;

                const glm::vec3 center = target.position + glm::vec3(0.0f, 1.1f, 0.0f);
                if (glm::distance(next, center) < 0.9f) {
                    damageEntity(e, arrow.damage, arrow.position, survival, false, arrow.team);
                    remove = true;
                    break;
                }
            }
        }

        if (!remove && arrow.team == 2 && playerAlive) {
            const glm::vec3 center = playerPos + glm::vec3(0.0f, 0.9f, 0.0f);
            if (glm::distance(next, center) < 0.85f) {
                survival.damage(arrow.damage);
                survival.knockback = 1.2f;
                remove = true;
            }
        }

        if (remove) {
            m_arrows.erase(m_arrows.begin() + i);
        } else {
            arrow.position = next;
        }
    }
}

void EntitySystem::updateSoldier(Entity& entity, int index, float deltaSeconds, World& world,
                                 Survival& survival, const glm::vec3& playerPos,
                                 bool playerAlive) {
    if (!m_battleActive) return;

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

    const bool playerIsEnemy = (entity.team == 2) && playerAlive;
    const float playerDistance = playerIsEnemy ? xzDistance(entity.position, playerPos) : 1.0e9f;
    const bool chasePlayer = playerIsEnemy && playerDistance < targetDistance;

    glm::vec3 aimTarget;
    float distance = 100.0f;
    if (chasePlayer) {
        aimTarget = playerPos + glm::vec3(0.0f, 1.4f, 0.0f);
        distance = playerDistance;
    } else if (target >= 0) {
        aimTarget = m_entities[static_cast<std::size_t>(target)].position + glm::vec3(0.0f, 1.2f, 0.0f);
        distance = targetDistance;
    } else {
        aimTarget = (entity.team == 1) ? m_redSpawn : m_blueSpawn;
    }

    entity.yaw = std::atan2(aimTarget.x - entity.position.x, aimTarget.z - entity.position.z);

    if (entity.role == 1) {
        if (distance < 7.0f) {
            glm::vec3 away = entity.position - aimTarget;
            away.y = 0.0f;
            if (glm::length(away) > 0.01f) {
                moveToward(entity, entity.position + glm::normalize(away) * 6.0f, 4.0f,
                           deltaSeconds, world);
            }
        } else if (distance > 15.0f) {
            moveToward(entity, aimTarget, 3.6f, deltaSeconds, world);
        } else if (entity.attackCooldown <= 0.0f) {
            entity.attackCooldown = 2.2f + randRange(0.0f, 0.6f);
            entity.attackAnim = 0.3f;

            const glm::vec3 origin = entity.position + glm::vec3(0.0f, 1.4f, 0.0f);
            glm::vec3 dir = aimTarget - origin;
            const float flatDistance = glm::length(glm::vec2(dir.x, dir.z));
            if (flatDistance > 0.01f) {
                dir = glm::normalize(dir);
                // Aim high enough to compensate for arrow drop over the flight.
                const float flight = flatDistance / 34.0f;
                dir.y += 0.5f * 12.0f * flight * flight / std::max(flatDistance, 1.0f);
                dir = glm::normalize(dir);
            }
            dir += glm::vec3(randRange(-0.02f, 0.02f), randRange(0.01f, 0.03f),
                             randRange(-0.02f, 0.02f));
            spawnArrow(origin + dir * 0.6f, dir, 34.0f, 22.0f, entity.team);
        }
        return;
    }

    if (distance > 1.7f) {
        moveToward(entity, aimTarget, 4.2f, deltaSeconds, world);
        return;
    }

    if (entity.attackCooldown > 0.0f) return;
    entity.attackCooldown = 0.95f;
    entity.attackAnim = 0.3f;

    if (chasePlayer) {
        survival.damage(16.0f);
        survival.knockback = 2.0f;
    } else if (target >= 0) {
        damageEntity(target, 18.0f, entity.position, survival, false, entity.team);
    }
}

int EntitySystem::findNearestHostile(const glm::vec3& position, float radius) const {
    int best = -1;
    float bestDistance = radius;

    for (int i = 0; i < static_cast<int>(m_entities.size()); ++i) {
        const Entity& entity = m_entities[static_cast<std::size_t>(i)];
        if (!entity.alive || !entity.hostile) continue;
        const float distance = xzDistance(position, entity.position);
        if (distance < bestDistance) {
            bestDistance = distance;
            best = i;
        }
    }

    return best;
}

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

void EntitySystem::damageEntity(int index, float amount, const glm::vec3& from,
                                Survival& survival, bool byPlayer, int sourceTeam) {
    if (index < 0 || index >= static_cast<int>(m_entities.size())) return;

    Entity& entity = m_entities[static_cast<std::size_t>(index)];
    if (!entity.alive) return;

    entity.health -= amount;
    entity.hurtFlash = 1.0f;
    entity.sleeping = false;

    glm::vec3 push = entity.position - from;
    push.y = 0.0f;
    if (glm::length(push) > 0.01f) {
        push = glm::normalize(push);
        entity.position += push * 0.35f;
    }

    if (entity.health > 0.0f) return;

    entity.alive = false;

    if (entity.kind == EntityKind::Soldier) {
        entity.respawnTimer = 6.0f;

        if (sourceTeam == 1) {
            ++m_blueKills;
        } else if (sourceTeam == 2) {
            ++m_redKills;
        }

        std::printf("[War] %s soldier down (blue %d - %d red)\n",
                    (entity.team == 2) ? "red" : "blue", m_blueKills, m_redKills);
        return;
    }

    if (byPlayer) {
        int meat = 0;
        int hide = 0;
        switch (entity.kind) {
            case EntityKind::Deer: meat = 2; hide = 1; break;
            case EntityKind::Boar: meat = (entity.variant == 1) ? 6 : 4;
                                   hide = (entity.variant == 1) ? 3 : 2; break;
            case EntityKind::Wolf: meat = 1; hide = (entity.variant == 1) ? 2 : 1; break;
            case EntityKind::Bear: meat = 6; hide = 3; break;
            default: break;
        }
        if (meat > 0) {
            survival.addMeat(meat);
            survival.addHide(hide);
            std::printf("[Hunt] +%d meat +%d hide\n", meat, hide);
        }
    }
}

bool EntitySystem::recruit(World& world, Settlement& settlement) {
    if (!settlement.recruit()) return false;

    glm::vec3 home = m_center;
    if (!m_homes.empty()) {
        home = m_homes[static_cast<std::size_t>(rand01() * static_cast<float>(m_homes.size())) % m_homes.size()];
    }

    glm::vec3 spawn(home.x + randRange(-1.5f, 1.5f), home.y, home.z + randRange(-1.5f, 1.5f));
    const float g = groundHeight(world, spawn.x, spawn.z);
    if (g > 0.0f) spawn.y = g;

    const VillagerJob jobs[] = {
        VillagerJob::Lumberjack,
        VillagerJob::Farmer,
        VillagerJob::Guard,
        VillagerJob::Builder,
    };
    const VillagerJob job = jobs[static_cast<int>(rand01() * 4.0f) % 4];

    Entity villager = makeVillager(world, spawn, job);
    villager.home = home;
    m_entities.push_back(villager);

    std::printf("[Village] recruited a new %s\n", villagerJobName(job));
    return true;
}

void EntitySystem::restore(const VillageLayout& layout, std::vector<Entity> entities,
                           std::vector<int> treeOwners, std::vector<glm::ivec3> buildSites,
                           std::vector<glm::vec3> homes, std::uint32_t rng, int nextId,
                           float wolfTimer) {
    m_entities = std::move(entities);
    m_trees = layout.trees;
    m_treeOwners = std::move(treeOwners);
    m_treeOwners.resize(m_trees.size(), -1);
    m_buildSites = std::move(buildSites);
    m_homes = std::move(homes);
    m_center = layout.center;
    m_rng = (rng != 0U) ? rng : 0x9e3779b9U;
    m_nextId = nextId;
    m_wolfTimer = wolfTimer;

    for (Entity& entity : m_entities) {
        if (entity.id >= m_nextId) m_nextId = entity.id + 1;
    }
}

int EntitySystem::villagerCount() const {
    int count = 0;
    for (const Entity& entity : m_entities) {
        if (entity.alive && entity.kind == EntityKind::Villager) ++count;
    }
    return count;
}

int EntitySystem::animalCount() const {
    int count = 0;
    for (const Entity& entity : m_entities) {
        if (entity.alive && entity.kind != EntityKind::Villager) ++count;
    }
    return count;
}

int EntitySystem::hostileCount() const {
    int count = 0;
    for (const Entity& entity : m_entities) {
        if (entity.alive && entity.hostile) ++count;
    }
    return count;
}

void EntitySystem::render(EntityRenderer& renderer, const glm::vec3& cameraPos) const {
    for (const Entity& entity : m_entities) {
        if (!entity.alive) continue;
        if (glm::distance(entity.position, cameraPos) > 150.0f) continue;

        switch (entity.kind) {
            case EntityKind::Villager: addVillagerModel(renderer, entity); break;
            case EntityKind::Deer: addDeerModel(renderer, entity); break;
            case EntityKind::Boar: addBoarModel(renderer, entity); break;
            case EntityKind::Wolf: addWolfModel(renderer, entity); break;
            case EntityKind::Bear: addBearModel(renderer, entity); break;
            case EntityKind::Soldier: addSoldierModel(renderer, entity); break;
        }
    }

    // Arrows: a small wooden shaft pointed along its velocity.
    const int shaftTex = static_cast<int>(Tex::LogSide);
    const int headTex = static_cast<int>(Tex::Stone);
    for (const Arrow& arrow : m_arrows) {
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
                        shaftTex, glm::vec3(1.0f));
        renderer.addBox(glm::translate(basis, velocity * 0.36f), glm::vec3(0.07f, 0.10f, 0.07f),
                        headTex, glm::vec3(1.0f));
    }
}
