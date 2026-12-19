#include "sim/Survival.h"

#include <algorithm>

void Survival::update(float deltaSeconds) {
    if (dead) return; // 死亡后不再更新

    hurtFlash = std::max(0.0f, hurtFlash - deltaSeconds); // 红屏闪烁随时间消退

    if (health <= 0.0f) { // 血量见底判死
        health = 0.0f;
        dead = true;
    }
}

void Survival::damage(float amount) {
    if (dead) return;
    health = std::max(0.0f, health - amount); // 扣血，最少 0
    m_pendingDamage += amount;                 // 累计伤害留着
    hurtFlash = std::min(1.0f, hurtFlash + amount * 0.05f); // 加重红屏
    if (health <= 0.0f) dead = true;
}

void Survival::heal(float amount) {
    health = std::clamp(health + amount, 0.0f, MAX_HEALTH); // 回血，不超过满血
}

float Survival::consumeDamage() {
    const float amount = m_pendingDamage; // 取出累计伤害
    m_pendingDamage = 0.0f;              // 清空
    return amount;
}

void Survival::respawn() {
    health = MAX_HEALTH; // 回满血
    knockback = 0.0f;
    hurtFlash = 0.0f;
    m_pendingDamage = 0.0f;
    dead = false; // 复活
}
