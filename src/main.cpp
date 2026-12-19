#include "game/Game.h"

// 程序入口：创建游戏对象并启动主循环
int main() {
    Game game;          // 创建游戏
    return game.run();  // 运行，结束后把状态码返回给系统
}
