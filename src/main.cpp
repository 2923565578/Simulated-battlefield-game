#include "game/Game.h"

#include <string>

int main(int argc, char** argv) {
    Game game;

    if (argc >= 3 && std::string(argv[1]) == "--screenshot") {
        float hour = -1.0f;
        int weaponTier = 0;
        bool combatDemo = false;
        bool war = false;
        if (argc >= 4) hour = std::stof(argv[3]);
        if (argc >= 5) weaponTier = std::stoi(argv[4]);
        if (argc >= 6) combatDemo = std::stoi(argv[5]) != 0;
        if (argc >= 7) war = std::stoi(argv[6]) != 0;
        return game.runScreenshot(argv[2], hour, weaponTier, combatDemo, war);
    }

    if (argc >= 3 && std::string(argv[1]) == "--simulate") {
        const float seconds = std::stof(argv[2]);
        const float hour = (argc >= 4) ? std::stof(argv[3]) : 8.0f;
        const bool war = (argc >= 5) ? (std::stoi(argv[4]) != 0) : false;
        return game.runSimulation(seconds, hour, war);
    }

    if (argc >= 2 && std::string(argv[1]) == "--savetest") {
        return game.runSaveTest();
    }

    return game.run();
}
