#include "engine/AssetPath.h"

#include <fstream>

std::string assetPath(const std::string& relative) {
    static const char* prefixes[] = {"", "../", "../../", "../../../", "../../../../"};

    for (const char* prefix : prefixes) {
        std::string candidate = std::string(prefix) + "assets/" + relative;
        std::ifstream file(candidate, std::ios::binary);
        if (file.good()) return candidate;
    }

    return "assets/" + relative;
}
