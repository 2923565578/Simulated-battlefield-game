#pragma once

#include <string>

#include <glm/glm.hpp>

class GameTime {
public:
    void update(float deltaSeconds);
    void advanceHours(float hours);
    void setHour(float hour);
    void restoreTime(int day, float hour);

    float hour() const { return m_hour; }
    int day() const { return m_day; }
    std::string clockText() const;

    glm::vec3 sunDirection() const;
    glm::vec3 sunColor() const;
    glm::vec3 ambientColor() const;
    glm::vec3 zenithColor() const;
    glm::vec3 horizonColor() const;

    float daylight() const;

private:
    float m_hour = 8.0f;
    int m_day = 1;
    float m_dayLengthSeconds = 600.0f;
};
