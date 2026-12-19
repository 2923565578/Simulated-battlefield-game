#pragma once

#include <string>

#include <glm/glm.hpp>

// 一句话：游戏内的昼夜时钟，负责时间推进、太阳位置和白天/夜晚颜色
class GameTime {
public:
    void update(float deltaSeconds); // 按经过的秒数推进时间
    void advanceHours(float hours);  // 直接往前拨几小时
    void setHour(float hour);        // 直接设到某小时
    void restoreTime(int day, float hour); // 从存档恢复时间

    float hour() const { return m_hour; } // 当前几点
    int day() const { return m_day; }      // 第几天
    std::string clockText() const;        // 拼成 "Day 1 08:30" 文字

    glm::vec3 sunDirection() const; // 太阳所在方向
    glm::vec3 sunColor() const;     // 阳光颜色
    glm::vec3 ambientColor() const;  // 环境光颜色
    glm::vec3 zenithColor() const;   // 天顶颜色
    glm::vec3 horizonColor() const;  // 地平线颜色

    float daylight() const; // 白天强度（0 = 夜，1 = 白天）

private:
    float m_hour = 8.0f;       // 当前小时（默认早上 8 点）
    int m_day = 1;             // 第几天
    float m_dayLengthSeconds = 600.0f; // 一整昼夜现实多少秒
};
