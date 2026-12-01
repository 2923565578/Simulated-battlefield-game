#pragma once

struct Survival {
    static constexpr float MAX_HEALTH = 100.0f;

    float health = MAX_HEALTH;
    float hunger = 100.0f;
    float stamina = 100.0f;

    int wood = 0;
    int stone = 0;
    int meat = 0;
    int hide = 0;

    int weaponTier = 0; // 0 hand, 1 stone axe, 2 stone spear
    int armor = 0;      // 0..3, each point blocks 15% damage

    float hurtFlash = 0.0f;
    float eatCooldown = 0.0f;
    float knockback = 0.0f; // outward push requested by the last hit

    bool dead = false;

    // Damage taken since the game last read it, used for combat feedback.
    float consumeDamage();

    void update(float deltaSeconds, bool sprinting);
    void damage(float amount);
    void heal(float amount);

    bool eat();
    void spendStamina(float amount);
    bool hasStamina() const { return stamina > 1.0f; }

    float attackDamage() const { return 16.0f + static_cast<float>(weaponTier) * 9.0f; }
    float attackReach() const { return 4.2f + static_cast<float>(weaponTier) * 0.45f; }
    float damageMultiplier() const { return 1.0f - static_cast<float>(armor) * 0.15f; }

    const char* weaponName() const;

    bool craftWeapon();
    bool craftArmor();
    int weaponCostStone() const;
    int weaponCostHide() const;
    int armorCostHide() const;

    void addWood(int amount);
    void addStone(int amount);
    void addMeat(int amount);
    void addHide(int amount);

    void respawn();

private:
    float m_pendingDamage = 0.0f;
};
