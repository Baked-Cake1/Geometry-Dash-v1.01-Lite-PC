#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gd::core {

enum class RuntimeAssetKind { AtlasPair, Texture, FontPair, Music, SoundEffect };

struct RuntimeAssetRecord {
    std::string key;
    RuntimeAssetKind kind{RuntimeAssetKind::Texture};
    std::string expected_path;
    std::filesystem::path resolved_path;
    bool available{false};
    bool required_for_visuals{false};
};

struct RuntimeAssetInventory {
    std::filesystem::path asset_root;
    std::vector<RuntimeAssetRecord> records;
    bool gameplay_atlas_available{false};

    std::optional<std::filesystem::path> builtInTrack(int track_id) const;
    std::optional<std::filesystem::path> packagedEffect(std::string_view filename) const;
};

// Inspect a flat APK assets directory or an extraction parent containing an
// `assets/` child. Missing files are ordinary inventory states, not errors.
RuntimeAssetInventory inspectRuntimeAssets(const std::filesystem::path& root);

}  // namespace gd::core
