#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace gd::client {

// Finds the extracted APK assets, preferring GD101_ASSET_ROOT and then paths
// beside the executable / checkout. The returned directory is the flat assets/
// directory that Cocos FileUtils should search.
std::optional<std::filesystem::path> findAssetDirectory() noexcept;
std::vector<std::string> makeCocosSearchPaths();

}  // namespace gd::client
