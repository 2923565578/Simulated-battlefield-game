#include "engine/Shader.h"

#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>

#include <cstdio>
#include <fstream>
#include <sstream>
#include <vector>

namespace {

// 核心：把指定文件的内容整个读成一段字符串
bool readFile(const std::string& path, std::string& out) {
    std::ifstream file(path, std::ios::binary); // 二进制方式打开
    if (!file.is_open()) return false;          // 打不开就返回失败
    std::ostringstream ss;                      // 用字符串流接住内容
    ss << file.rdbuf();                          // 把文件全部读进流
    out = ss.str();                              // 转成字符串输出
    return true;
}

} // namespace

// 核心：读顶点/片元源码 → 各自编译 → 链接成一个程序 → 出错就带信息返回
bool Shader::load(const std::string& vertexPath, const std::string& fragmentPath, std::string& error) {
    std::string vertexSource;   // 顶点着色器源码
    std::string fragmentSource; // 片元着色器源码
    if (!readFile(vertexPath, vertexSource)) {        // 读顶点源码失败
        error = "cannot read " + vertexPath;
        return false;
    }
    if (!readFile(fragmentPath, fragmentSource)) {   // 读片元源码失败
        error = "cannot read " + fragmentPath;
        return false;
    }

    // —— 编译顶点着色器 ——
    unsigned int vertex = glCreateShader(GL_VERTEX_SHADER); // 新建一个顶点着色器
    const char* vsrc = vertexSource.c_str();               // 源码转成 C 字符串
    glShaderSource(vertex, 1, &vsrc, nullptr);              // 把源码交给着色器
    glCompileShader(vertex);                                 // 编译

    int success = 0;
    glGetShaderiv(vertex, GL_COMPILE_STATUS, &success);     // 查编译是否成功
    if (!success) {                                          // 失败：取出报错信息
        int length = 0;
        glGetShaderiv(vertex, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> log(static_cast<size_t>(length > 1 ? length : 1));
        glGetShaderInfoLog(vertex, length, nullptr, log.data());
        error = vertexPath + " compile error:\n" + std::string(log.data());
        glDeleteShader(vertex); // 删掉这个失败的着色器
        return false;
    }

    // —— 编译片元着色器 ——
    unsigned int fragment = glCreateShader(GL_FRAGMENT_SHADER); // 新建片元着色器
    const char* fsrc = fragmentSource.c_str();
    glShaderSource(fragment, 1, &fsrc, nullptr);
    glCompileShader(fragment);

    glGetShaderiv(fragment, GL_COMPILE_STATUS, &success); // 查片元编译是否成功
    if (!success) {                                         // 失败：取出报错信息
        int length = 0;
        glGetShaderiv(fragment, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> log(static_cast<size_t>(length > 1 ? length : 1));
        glGetShaderInfoLog(fragment, length, nullptr, log.data());
        error = fragmentPath + " compile error:\n" + std::string(log.data());
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        return false;
    }

    // —— 把两个着色器链接成一个程序 ——
    unsigned int program = glCreateProgram(); // 新建程序对象
    glAttachShader(program, vertex);           // 挂上顶点着色器
    glAttachShader(program, fragment);         // 挂上片元着色器
    glLinkProgram(program);                    // 链接

    glGetProgramiv(program, GL_LINK_STATUS, &success); // 查链接是否成功
    if (!success) {                                      // 链接失败：取出报错信息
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

    glDeleteShader(vertex);   // 链接完成后，着色器本体可以删了
    glDeleteShader(fragment);

    if (m_id != 0) glDeleteProgram(m_id); // 旧程序先删掉，避免泄漏
    m_id = program;                       // 保存新程序编号
    return true;
}

void Shader::destroy() {
    if (m_id != 0) {   // 已创建过才删
        glDeleteProgram(m_id);
        m_id = 0;
    }
}

void Shader::use() const {
    glUseProgram(m_id); // 启用这套着色器，之后画的东西都走它
}

// 下面每个 set 函数：先按名字找到着色器里的变量位置，再把值传进去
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
