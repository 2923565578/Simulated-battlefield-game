#include "engine/AssetPath.h"

#include <fstream>

// 核心：逐级向上试父目录，直到能打开 assets/ 下的目标文件
std::string assetPath(const std::string& relative) {
    static const char* prefixes[] = {"", "../", "../../", "../../../", "../../../../"}; // 可能的目录前缀
    for (const char* prefix : prefixes) {                          // 逐个前缀试
        std::string candidate = std::string(prefix) + "assets/" + relative; // 拼出完整路径
        std::ifstream file(candidate, std::ios::binary);           // 尝试打开文件
        if (file.good()) return candidate;                       // 能打开就返回这个路径
    }
    return "assets/" + relative; // 都找不到时，返回默认相对路径
}
