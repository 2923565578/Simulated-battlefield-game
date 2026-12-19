#pragma once

#include <string>

#include <glm/glm.hpp>

// 一句话：封装一套着色器程序（顶点 + 片元），负责加载、启用，以及向着色器传数据
class Shader {
public:
    bool load(const std::string& vertexPath, const std::string& fragmentPath, std::string& error); // 编译并链接着色器，失败返回错误信息
    void destroy();   // 删除 GPU 上的着色器程序
    void use() const; // 启用这套着色器来画

    unsigned int id() const { return m_id; } // 返回着色器程序编号

    // 下面是向着色器传各种类型数据的接口：整数、小数、二维/三维/四维向量、4×4 矩阵
    void setInt(const char* name, int value) const;
    void setFloat(const char* name, float value) const;
    void setVec2(const char* name, const glm::vec2& value) const;
    void setVec3(const char* name, const glm::vec3& value) const;
    void setVec4(const char* name, const glm::vec4& value) const;
    void setMat4(const char* name, const glm::mat4& value) const;

private:
    unsigned int m_id = 0; // 着色器程序编号（0 表示还没创建）
};
