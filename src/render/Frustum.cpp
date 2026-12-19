#include "render/Frustum.h"

#include <glm/gtc/type_ptr.hpp>

#include <cmath>

namespace {

// 核心：把平面方程归一化（法线变成单位长度）
void normalizePlane(glm::vec4& plane) {
    const float length = std::sqrt(plane.x * plane.x + plane.y * plane.y + plane.z * plane.z);
    if (length > 0.00001f) plane /= length;
}

} // namespace

// 核心：从观察投影矩阵里抽出视锥的六个裁剪平面
void Frustum::update(const glm::mat4& viewProjection) {
    const float* m = glm::value_ptr(viewProjection);

    // 列主序矩阵按行取出来（矩阵四行）
    const glm::vec4 row0(m[0], m[4], m[8], m[12]);
    const glm::vec4 row1(m[1], m[5], m[9], m[13]);
    const glm::vec4 row2(m[2], m[6], m[10], m[14]);
    const glm::vec4 row3(m[3], m[7], m[11], m[15]);

    // 左右上下前后六个面：第三行分别加减各轴行
    glm::vec4 planes[6] = {
        row3 + row0,
        row3 - row0,
        row3 + row1,
        row3 - row1,
        row3 + row2,
        row3 - row2,
    };

    for (int i = 0; i < 6; ++i) {
        normalizePlane(planes[i]);
        m_planes[i].normal = glm::vec3(planes[i]);
        m_planes[i].distance = planes[i].w;
    }
}

// 核心：用 AABB 包围盒测试六个面；只要在任一个面外侧就不可见
bool Frustum::aabbVisible(const glm::vec3& min, const glm::vec3& max) const {
    for (const Plane& plane : m_planes) {
        // 取包围盒离法线方向最近（最远外侧）的角点
        const glm::vec3 positive(
            plane.normal.x >= 0.0f ? max.x : min.x,
            plane.normal.y >= 0.0f ? max.y : min.y,
            plane.normal.z >= 0.0f ? max.z : min.z);

        if (glm::dot(plane.normal, positive) + plane.distance < 0.0f) return false; // 在外侧面外
    }
    return true;
}
