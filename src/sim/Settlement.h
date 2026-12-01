#pragma once

// Resources owned by the village rather than by the player. Villagers gather
// into this pool and new villagers are recruited from it.
struct Settlement {
    int wood = 0;
    int food = 4;
    int population = 0;
    int capacity = 8;

    bool canRecruit() const { return population < capacity && wood >= 8 && food >= 4; }

    bool recruit() {
        if (!canRecruit()) return false;
        wood -= 8;
        food -= 4;
        ++population;
        return true;
    }
};
