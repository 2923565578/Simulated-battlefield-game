#pragma once

#include <glm/glm.hpp>

class Frustum {
public:
    void update(const glm::mat4& viewProjection);
    bool aabbVisible(const glm::vec3& min, const glm::vec3& max) const;

private:
    struct Plane {
        glm::vec3 normal;
        float distance;
    };

    Plane m_planes[6];
};
