#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "engine/Window.h"
#include "player/Player.h"
#include "render/EntityRenderer.h"
#include "render/Frustum.h"
#include "render/Hud.h"
#include "render/Renderer.h"
#include "sim/Entity.h"
#include "sim/GameTime.h"
#include "sim/Survival.h"
#include "world/World.h"

// 一句话：游戏总控，串起窗口、玩家、世界、渲染、实体和界面，跑主循环和对战编排
class Game {
public:
    int run(); // 启动主循环，退出时返回状态码

private:
    // 一条屏幕提示（右上角/顶部小消息）
    struct Toast {
        std::string text;
        float timer = 0.0f;
        glm::vec4 color{1.0f};
    };

    // 飘在敌人头上的伤害数字
    struct DamageNumber {
        glm::vec3 position{0.0f};
        float life = 0.0f;
        float maxLife = 0.9f;
        std::string text;
        glm::vec4 color{1.0f};
        float scale = 1.7f;
    };

    // 一枚抛出的弹壳
    struct Shell {
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f};
        float life = 0.0f;
    };

    bool init();   // 初始化全部子系统
    void shutdown(); // 释放全部资源

    void handleInput(float deltaSeconds); // 处理全局按键
    void handleWarInput(float deltaSeconds); // 处理对战里的武器操作
    void update(float deltaSeconds); // 更新逻辑
    void render(); // 渲染一帧
    void drawHud(); // 画界面

    void buildArena();    // 平整场地、砌墙和掩体
    void startBattle();   // 开战
    void restartBattle();  // 重开一局
    void spawnPlayerAtWar(); // 把玩家放到出生点
    void resetAmmo();     // 重置弹药
    void reloadWeapon();  // 开始换弹
    void spawnShell();    // 生成一枚弹壳

    void drawWarHud(float width, float height);        // 对战比分/血条/弹药界面
    void drawWarDeathOverlay(float width, float height); // 死亡遮罩
    void drawWarResult(float width, float height);    // 胜负结算
    void drawCrosshair(float width, float height);    // 准星
    void drawDamageNumbers(float width, float height); // 伤害数字
    void drawViewmodel(const glm::mat4& view);         // 第一人称武器
    void drawToasts(float width, float height);         // 提示消息
    void drawInfoPanel(); // 调试信息面板

    void addToast(const std::string& text, const glm::vec4& color = glm::vec4(1.0f)); // 加提示
    void addDamageNumber(const glm::vec3& position, float amount, const glm::vec4& color,
                         bool critical); // 加伤害数字

    Window m_window;            // 窗口和输入
    Renderer m_renderer;        // 世界渲染器
    EntityRenderer m_entityRenderer; // 实体渲染器
    Hud m_hud;                  // 界面渲染器
    World m_world;              // 世界
    Player m_player;            // 玩家
    GameTime m_time;            // 昼夜时间
    Frustum m_frustum;          // 视锥剔除

    Survival m_survival;        // 玩家生存状态
    EntitySystem m_entities;    // 士兵和箭系统

    std::string m_error;
    std::vector<Toast> m_toasts;
    std::vector<DamageNumber> m_damageNumbers;
    glm::mat4 m_viewProjection{1.0f};

    bool m_paused = false;    // 是否暂停
    bool m_showHelp = true;  // 是否显示帮助
    bool m_showDebug = true; // 是否显示调试信息

    bool m_warOver = false; // 对战是否结束
    int m_warWinner = 0;     // 胜方
    int m_warWeapon = 0;     // 当前武器：0 剑、1 弓、2 手枪、3 AK、4 狙击
    float m_bowDraw = 0.0f;  // 拉弓力度
    float m_recoil = 0.0f;   // 后坐力
    bool m_scoped = false;    // 是否开镜
    int m_mag[3] = {12, 30, 5};      // 三把枪弹匣弹药
    int m_reserveAmmo[3] = {48, 90, 10}; // 备弹
    int m_reloadGun = -1;    // 正在换弹的枪
    float m_reloadTimer = 0.0f; // 换弹倒计时
    std::vector<Shell> m_shells; // 弹壳
    float m_warRespawnTimer = 4.0f; // 玩家复活倒计时
    bool m_warDeathCredited = false; // 玩家死亡是否已记负
    glm::vec3 m_warCenter{0.0f};    // 战场中心

    float m_fps = 0.0f;
    float m_attackCooldown = 0.0f; // 攻击冷却
    float m_hitMarker = 0.0f;      // 命中标记计时
    float m_shake = 0.0f;          // 镜头震动
    float m_swingTime = 0.0f;      // 武器摆动计时
    float m_welcomeTimer = 0.0f;   // 开场提示计时
    float m_elapsed = 0.0f;        // 已运行时间
};
