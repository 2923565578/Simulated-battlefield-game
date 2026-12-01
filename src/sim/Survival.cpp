#include "sim/Survival.h"

#include <algorithm>

void Survival::update(float deltaSeconds, bool sprinting) {
    if (dead) return;

    hurtFlash = std::max(0.0f, hurtFlash - deltaSeconds);
    eatCooldown = std::max(0.0f, eatCooldown - deltaSeconds);

    hunger -= deltaSeconds * (sprinting ? 0.95f : 0.55f);
    hunger = std::max(0.0f, hunger);

    if (sprinting && stamina > 0.0f) {
        stamina -= deltaSeconds * 12.0f;
    } else {
        stamina += deltaSeconds * 8.0f;
    }
    stamina = std::clamp(stamina, 0.0f, 100.0f);

    if (hunger <= 0.0f) {
        health -= deltaSeconds * 2.4f;
    } else if (hunger > 65.0f && health < MAX_HEALTH) {
        health += deltaSeconds * 0.9f;
    }
    health = std::clamp(health, 0.0f, MAX_HEALTH);

    if (health <= 0.0f) {
        health = 0.0f;
        dead = true;
    }
}

void Survival::damage(float amount) {
    if (dead) return;
    const float applied = amount * damageMultiplier();
    health = std::max(0.0f, health - applied);
    m_pendingDamage += applied;
    hurtFlash = std::min(1.0f, hurtFlash + amount * 0.05f);
    if (health <= 0.0f) dead = true;
}

float Survival::consumeDamage() {
    const float amount = m_pendingDamage;
    m_pendingDamage = 0.0f;
    return amount;
}

void Survival::heal(float amount) {
    health = std::clamp(health + amount, 0.0f, MAX_HEALTH);
}

bool Survival::eat() {
    if (meat <= 0 || eatCooldown > 0.0f || dead) return false;
    --meat;
    hunger = std::min(100.0f, hunger + 32.0f);
    heal(12.0f);
    eatCooldown = 0.5f;
    return true;
}

void Survival::spendStamina(float amount) {
    stamina = std::max(0.0f, stamina - amount);
}

const char* Survival::weaponName() const {
    switch (weaponTier) {
        case 1: return "Stone Axe";
        case 2: return "Stone Spear";
        default: return "Bare Hands";
    }
}

int Survival::weaponCostStone() const {
    return (weaponTier == 0) ? 15 : (weaponTier == 1) ? 30 : 0;
}

int Survival::weaponCostHide() const {
    return (weaponTier == 1) ? 2 : 0;
}

int Survival::armorCostHide() const {
    return (armor < 3) ? 3 : 0;
}

bool Survival::craftWeapon() {
    if (weaponTier >= 2) return false;

    const int stoneCost = weaponCostStone();
    const int hideCost = weaponCostHide();
    if (stone < stoneCost || hide < hideCost) return false;

    stone -= stoneCost;
    hide -= hideCost;
    ++weaponTier;
    return true;
}

bool Survival::craftArmor() {
    if (armor >= 3) return false;

    const int hideCost = armorCostHide();
    if (hide < hideCost) return false;

    hide -= hideCost;
    ++armor;
    return true;
}

void Survival::addWood(int amount) {
    wood = std::max(0, wood + amount);
}

void Survival::addStone(int amount) {
    stone = std::max(0, stone + amount);
}

void Survival::addMeat(int amount) {
    meat = std::max(0, meat + amount);
}

void Survival::addHide(int amount) {
    hide = std::max(0, hide + amount);
}

void Survival::respawn() {
    health = MAX_HEALTH;
    hunger = 100.0f;
    stamina = 100.0f;
    hurtFlash = 0.0f;
    knockback = 0.0f;
    m_pendingDamage = 0.0f;
    dead = false;
}
