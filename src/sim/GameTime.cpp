#include "sim/GameTime.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

constexpr float kPi = 3.14159265358979323846f;

float smoothStep(float edge0, float edge1, float x) {
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

} // namespace

void GameTime::update(float deltaSeconds) {
    m_hour += deltaSeconds / m_dayLengthSeconds * 24.0f;
    while (m_hour >= 24.0f) {
        m_hour -= 24.0f;
        ++m_day;
    }
}

void GameTime::advanceHours(float hours) {
    m_hour += hours;
    while (m_hour >= 24.0f) {
        m_hour -= 24.0f;
        ++m_day;
    }
    while (m_hour < 0.0f) {
        m_hour += 24.0f;
        --m_day;
    }
}

void GameTime::setHour(float hour) {
    m_hour = std::fmod(std::max(hour, 0.0f), 24.0f);
}

void GameTime::restoreTime(int day, float hour) {
    m_day = std::max(day, 1);
    m_hour = std::fmod(std::max(hour, 0.0f), 24.0f);
}

std::string GameTime::clockText() const {
    const int hours = static_cast<int>(m_hour);
    const int minutes = static_cast<int>((m_hour - static_cast<float>(hours)) * 60.0f);
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "Day %d  %02d:%02d", m_day, hours, minutes);
    return std::string(buffer);
}

glm::vec3 GameTime::sunDirection() const {
    const float angle = (m_hour / 24.0f) * 2.0f * kPi - kPi * 0.5f;
    return glm::normalize(glm::vec3(std::cos(angle), std::sin(angle), 0.35f));
}

float GameTime::daylight() const {
    return smoothStep(-0.10f, 0.22f, sunDirection().y);
}

glm::vec3 GameTime::sunColor() const {
    const float height = sunDirection().y;
    const float warm = std::clamp(1.0f - std::abs(height) / 0.38f, 0.0f, 1.0f);
    const glm::vec3 noon(1.0f, 0.97f, 0.90f);
    const glm::vec3 low(1.0f, 0.55f, 0.26f);
    const glm::vec3 tint = glm::mix(noon, low, warm * 0.85f);
    const float intensity = 0.12f + 0.95f * daylight();
    return tint * intensity;
}

glm::vec3 GameTime::ambientColor() const {
    const glm::vec3 night(0.15f, 0.18f, 0.28f);
    const glm::vec3 day(0.48f, 0.53f, 0.60f);
    return glm::mix(night, day, daylight());
}

glm::vec3 GameTime::zenithColor() const {
    const glm::vec3 night(0.015f, 0.022f, 0.065f);
    const glm::vec3 day(0.27f, 0.50f, 0.86f);
    return glm::mix(night, day, daylight());
}

glm::vec3 GameTime::horizonColor() const {
    const glm::vec3 night(0.045f, 0.065f, 0.13f);
    const glm::vec3 day(0.68f, 0.82f, 0.95f);
    glm::vec3 color = glm::mix(night, day, daylight());

    const float height = sunDirection().y;
    const float glow = std::clamp(1.0f - std::abs(height) / 0.30f, 0.0f, 1.0f) * (1.0f - daylight());
    color += glm::vec3(0.50f, 0.20f, 0.05f) * glow * 0.9f;
    return color;
}
