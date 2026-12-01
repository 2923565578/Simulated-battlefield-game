#pragma once

#include <string>

// Resolves a path relative to the assets folder. The game may be launched from
// the project root (Visual Studio default) or from bin/<Config>, so several
// parent folders are probed.
std::string assetPath(const std::string& relative);
