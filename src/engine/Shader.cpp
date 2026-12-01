#include "engine/Shader.h"

#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>

#include <cstdio>
#include <fstream>
#include <sstream>
#include <vector>

namespace {

bool readFile(const std::string& path, std::string& out) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) return false;
    std::ostringstream ss;
    ss << file.rdbuf();
    out = ss.str();
    return true;
}

} // namespace

bool Shader::load(const std::string& vertexPath, const std::string& fragmentPath, std::string& error) {
    std::string vertexSource;
    std::string fragmentSource;
    if (!readFile(vertexPath, vertexSource)) {
        error = "cannot read " + vertexPath;
        return false;
    }
    if (!readFile(fragmentPath, fragmentSource)) {
        error = "cannot read " + fragmentPath;
        return false;
    }

    unsigned int vertex = glCreateShader(GL_VERTEX_SHADER);
    const char* vsrc = vertexSource.c_str();
    glShaderSource(vertex, 1, &vsrc, nullptr);
    glCompileShader(vertex);

    int success = 0;
    glGetShaderiv(vertex, GL_COMPILE_STATUS, &success);
    if (!success) {
        int length = 0;
        glGetShaderiv(vertex, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> log(static_cast<size_t>(length > 1 ? length : 1));
        glGetShaderInfoLog(vertex, length, nullptr, log.data());
        error = vertexPath + " compile error:\n" + std::string(log.data());
        glDeleteShader(vertex);
        return false;
    }

    unsigned int fragment = glCreateShader(GL_FRAGMENT_SHADER);
    const char* fsrc = fragmentSource.c_str();
    glShaderSource(fragment, 1, &fsrc, nullptr);
    glCompileShader(fragment);

    glGetShaderiv(fragment, GL_COMPILE_STATUS, &success);
    if (!success) {
        int length = 0;
        glGetShaderiv(fragment, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> log(static_cast<size_t>(length > 1 ? length : 1));
        glGetShaderInfoLog(fragment, length, nullptr, log.data());
        error = fragmentPath + " compile error:\n" + std::string(log.data());
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        return false;
    }

    unsigned int program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);

    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success) {
        int length = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> log(static_cast<size_t>(length > 1 ? length : 1));
        glGetProgramInfoLog(program, length, nullptr, log.data());
        error = "link error:\n" + std::string(log.data());
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        glDeleteProgram(program);
        return false;
    }

    glDeleteShader(vertex);
    glDeleteShader(fragment);

    if (m_id != 0) glDeleteProgram(m_id);
    m_id = program;
    return true;
}

void Shader::destroy() {
    if (m_id != 0) {
        glDeleteProgram(m_id);
        m_id = 0;
    }
}

void Shader::use() const {
    glUseProgram(m_id);
}

void Shader::setInt(const char* name, int value) const {
    glUniform1i(glGetUniformLocation(m_id, name), value);
}

void Shader::setFloat(const char* name, float value) const {
    glUniform1f(glGetUniformLocation(m_id, name), value);
}

void Shader::setVec2(const char* name, const glm::vec2& value) const {
    glUniform2fv(glGetUniformLocation(m_id, name), 1, glm::value_ptr(value));
}

void Shader::setVec3(const char* name, const glm::vec3& value) const {
    glUniform3fv(glGetUniformLocation(m_id, name), 1, glm::value_ptr(value));
}

void Shader::setVec4(const char* name, const glm::vec4& value) const {
    glUniform4fv(glGetUniformLocation(m_id, name), 1, glm::value_ptr(value));
}

void Shader::setMat4(const char* name, const glm::mat4& value) const {
    glUniformMatrix4fv(glGetUniformLocation(m_id, name), 1, GL_FALSE, glm::value_ptr(value));
}
