#include "sim/GameTime.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

constexpr float kPi = 3.14159265358979323846f;

// 核心：平滑过渡函数，x 在两端之间平滑从 0 升到 1
float smoothStep(float edge0, float edge1, float x) {
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

} // namespace

void GameTime::update(float deltaSeconds) {
    m_hour += deltaSeconds / m_dayLengthSeconds * 24.0f; // 按一天时长换算成游戏小时
    while (m_hour >= 24.0f) { // 过了 24 点就进第二天
        m_hour -= 24.0f;
        ++m_day;
    }
}

void GameTime::advanceHours(float hours) {
    m_hour += hours;
    while (m_hour >= 24.0f) { // 进位到第二天
        m_hour -= 24.0f;
        ++m_day;
    }
    while (m_hour < 0.0f) { // 退回到前一天
        m_hour += 24.0f;
        --m_day;
    }
}

void GameTime::setHour(float hour) {
    m_hour = std::fmod(std::max(hour, 0.0f), 24.0f); // 取模到 0~24
}

void GameTime::restoreTime(int day, float hour) {
    m_day = std::max(day, 1);
    m_hour = std::fmod(std::max(hour, 0.0f), 24.0f);
}

// 核心：把小时和小数部分转成 "Day X HH:MM" 字符串
std::string GameTime::clockText() const {
    const int hours = static_cast<int>(m_hour);
    const int minutes = static_cast<int>((m_hour - static_cast<float>(hours)) * 60.0f);
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "Day %d  %02d:%02d", m_day, hours, minutes);
    return std::string(buffer);
}

// 核心：按当前小时算太阳角度，返回太阳方向（绕 X 轴转圈）
glm::vec3 GameTime::sunDirection() const {
    const float angle = (m_hour / 24.0f) * 2.0f * kPi - kPi * 0.5f;
    return glm::normalize(glm::vec3(std::cos(angle), std::sin(angle), 0.35f));
}

// 核心：太阳越高越亮，得到 0~1 的白天强度
float GameTime::daylight() const {
    return smoothStep(-0.10f, 0.22f, sunDirection().y);
}

// 核心：太阳低时偏暖橙色，正午偏白；再按白天强度调亮度
glm::vec3 GameTime::sunColor() const {
    const float height = sunDirection().y;
    const float warm = std::clamp(1.0f - std::abs(height) / 0.38f, 0.0f, 1.0f);
    const glm::vec3 noon(1.0f, 0.97f, 0.90f); // 正午白
    const glm::vec3 low(1.0f, 0.55f, 0.26f);  // 日出日落橙
    const glm::vec3 tint = glm::mix(noon, low, warm * 0.85f);
    const float intensity = 0.12f + 0.95f * daylight();
    return tint * intensity;
}

// 核心：环境光在夜晚深蓝和白天亮灰之间过渡
glm::vec3 GameTime::ambientColor() const {
    const glm::vec3 night(0.15f, 0.18f, 0.28f);
    const glm::vec3 day(0.48f, 0.53f, 0.60f);
    return glm::mix(night, day, daylight());
}

// 核心：天顶颜色在夜黑和白天蓝之间过渡
glm::vec3 GameTime::zenithColor() const {
    const glm::vec3 night(0.015f, 0.022f, 0.065f);
    const glm::vec3 day(0.27f, 0.50f, 0.86f);
    return glm::mix(night, day, daylight());
}

// 核心：地平线颜色过渡，并在日落处叠一层暖橙色光晕
glm::vec3 GameTime::horizonColor() const {
    const glm::vec3 night(0.045f, 0.065f, 0.13f);
    const glm::vec3 day(0.68f, 0.82f, 0.95f);
    glm::vec3 color = glm::mix(night, day, daylight());

    const float height = sunDirection().y;
    const float glow = std::clamp(1.0f - std::abs(height) / 0.30f, 0.0f, 1.0f) * (1.0f - daylight());
    color += glm::vec3(0.50f, 0.20f, 0.05f) * glow * 0.9f; // 橙色霞光
    return color;
}
