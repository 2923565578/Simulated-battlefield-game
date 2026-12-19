#pragma once

// 一句话：玩家生存状态，只保留血量、击退和受击反馈（精简后去掉了饥饿、耐力、资源等）
struct Survival {
    static constexpr float MAX_HEALTH = 100.0f; // 满血

    float health = MAX_HEALTH; // 当前血量
    float knockback = 0.0f;    // 击退距离
    float hurtFlash = 0.0f;    // 受击红屏闪烁计时
    bool dead = false;         // 是否已死亡

    float m_pendingDamage = 0.0f; // 还没被消费的累计伤害

    void update(float deltaSeconds); // 每帧更新状态
    void damage(float amount);       // 扣血
    void heal(float amount);         // 回血
    float consumeDamage();           // 取出并清空累计伤害
    void respawn();                  // 复活，状态重置
};
