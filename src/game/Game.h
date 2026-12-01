#pragma once

#include <string>
#include <vector>

#include "engine/Window.h"
#include "player/Player.h"
#include "render/EntityRenderer.h"
#include "render/Frustum.h"
#include "render/Hud.h"
#include "render/Renderer.h"
#include "sim/Entity.h"
#include "sim/GameTime.h"
#include "sim/SaveGame.h"
#include "sim/Settlement.h"
#include "sim/Survival.h"
#include "world/VillageGen.h"
#include "world/World.h"

class Game {
public:
    int run();
    int runScreenshot(const std::string& path, float hourOverride = -1.0f,
                      int weaponTier = 0, bool combatDemo = false, bool war = false);
    int runSimulation(float seconds, float startHour, bool war = false);
    int runSaveTest();

private:
    struct Toast {
        std::string text;
        float timer = 0.0f;
        glm::vec4 color{1.0f};
    };

    struct DamageNumber {
        glm::vec3 position{0.0f};
        float life = 0.0f;
        float maxLife = 0.9f;
        std::string text;
        glm::vec4 color{1.0f};
        float scale = 1.7f;
    };

    struct Shell {
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f};
        float life = 0.0f;
    };

    bool init();
    void shutdown();

    void spawnPlayerAtVillage();
    void saveGame();
    void loadGame();
    void handleInput(float deltaSeconds);
    void update(float deltaSeconds);
    void render();
    void drawHud();

    // War mode.
    void buildWarArena();
    void startWar();
    void stopWar();
    void restartWar();
    void spawnPlayerAtWar();
    void handleWarInput(float deltaSeconds);
    void resetAmmo();
    void reloadWeapon();
    void spawnShell();
    void drawInventory(float width, float height);
    void drawWarHud(float width, float height);
    void drawWarDeathOverlay(float width, float height);
    void drawWarResult(float width, float height);

    void drawCrosshair(float width, float height);
    void drawEntityInfo(float width, float height);
    void drawDamageNumbers(float width, float height);
    void drawViewmodel(const glm::mat4& view);
    void drawStatusBars(float width, float height);
    void drawInfoPanel();
    void drawVillagePanel();
    void drawHotbar(float width, float height);
    void drawToasts(float width, float height);
    void drawDeathOverlay(float width, float height);

    void addToast(const std::string& text, const glm::vec4& color = glm::vec4(1.0f));
    void addDamageNumber(const glm::vec3& position, float amount, const glm::vec4& color,
                         bool critical);

    Window m_window;
    Renderer m_renderer;
    EntityRenderer m_entityRenderer;
    Hud m_hud;
    World m_world;
    Player m_player;
    GameTime m_time;
    Frustum m_frustum;

    VillageLayout m_village;
    Settlement m_settlement;
    Survival m_survival;
    EntitySystem m_entities;

    std::string m_error;
    std::vector<Toast> m_toasts;
    std::vector<DamageNumber> m_damageNumbers;
    glm::mat4 m_viewProjection{1.0f};

    int m_selectedBlock = 0;
    bool m_paused = false;
    bool m_showHelp = true;
    bool m_showDebug = true;
    bool m_wasNight = false;

    bool m_warMode = false;
    bool m_warOver = false;
    int m_warWinner = 0;
    int m_warWeapon = 0; // 0 sword, 1 bow
    float m_bowDraw = 0.0f;
    float m_recoil = 0.0f;
    bool m_scoped = false;
    int m_mag[3] = {12, 30, 5};
    int m_reserveAmmo[3] = {48, 90, 10};
    int m_reloadGun = -1;
    float m_reloadTimer = 0.0f;
    bool m_showInventory = false;
    std::vector<Shell> m_shells;
    float m_warRespawnTimer = 4.0f;
    bool m_warDeathCredited = false;
    glm::vec3 m_warCenter{0.0f};

    float m_fps = 0.0f;
    float m_breakCooldown = 0.0f;
    float m_attackCooldown = 0.0f;
    float m_hitMarker = 0.0f;
    float m_shake = 0.0f;
    float m_swingTime = 0.0f;
    float m_welcomeTimer = 8.0f;
    float m_elapsed = 0.0f;
};
