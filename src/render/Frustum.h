#pragma once

#include <glm/glm.hpp>

// 一句话：视锥剔除，算出相机可见范围的六个面，判断某个方块是否在视野内
class Frustum {
public:
    void update(const glm::mat4& viewProjection);       // 由观察投影矩阵更新六个面
    bool aabbVisible(const glm::vec3& min, const glm::vec3& max) const; // 包围盒是否可见

private:
    struct Plane { // 一个平面：法线 + 到原点距离
        glm::vec3 normal;
        float distance;
    };

    Plane m_planes[6]; // 视锥六个面（左右上下前后）
};
