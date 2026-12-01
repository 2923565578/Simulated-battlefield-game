#pragma once

#include <string>

#include <glm/glm.hpp>

class Shader {
public:
    bool load(const std::string& vertexPath, const std::string& fragmentPath, std::string& error);
    void destroy();
    void use() const;

    unsigned int id() const { return m_id; }

    void setInt(const char* name, int value) const;
    void setFloat(const char* name, float value) const;
    void setVec2(const char* name, const glm::vec2& value) const;
    void setVec3(const char* name, const glm::vec3& value) const;
    void setVec4(const char* name, const glm::vec4& value) const;
    void setMat4(const char* name, const glm::mat4& value) const;

private:
    unsigned int m_id = 0;
};
