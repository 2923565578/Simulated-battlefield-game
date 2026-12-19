#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "engine/Shader.h"

// 一句话：实体（士兵/箭）批量渲染器，先攒一堆小方块，最后一次性画出来
class EntityRenderer {
public:
    struct Vertex { // 实体顶点数据
        glm::vec3 pos;     // 位置
        glm::vec3 normal;  // 法线
        glm::vec2 uv;      // 贴图坐标
        float layer;       // 贴图层
        glm::vec3 tint;    // 颜色调（受击红等）
    };

    bool init(std::string& error); // 加载着色器并创建缓冲
    void shutdown();               // 释放资源

    void begin(); // 开始一帧，清空待画顶点
    void addBox(const glm::mat4& transform, const glm::vec3& size, int layer,
                const glm::vec3& tint); // 加一个小方块
    void flush(const glm::mat4& viewProjection, const glm::vec3& cameraPos,
               const glm::vec3& sunDir, const glm::vec3& sunColor,
               const glm::vec3& ambient, const glm::vec3& fogColor,
               float fogStart, float fogEnd); // 把攒好的方块一次性画出来

private:
    Shader m_shader;                  // 实体着色器
    std::vector<Vertex> m_vertices;   // 待画顶点

    unsigned int m_vao = 0;
    unsigned int m_vbo = 0;
    std::size_t m_capacity = 0;       // 缓冲当前容量
};
