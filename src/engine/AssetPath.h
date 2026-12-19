#pragma once

#include <string>

// 一句话：根据相对路径，自动找到 assets 资源文件夹里的文件（兼容不同的启动目录）
std::string assetPath(const std::string& relative);
