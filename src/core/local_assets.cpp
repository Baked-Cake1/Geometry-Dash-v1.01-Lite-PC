#include "core/local_assets.h"

#include "core/level_catalog.h"

#include <array>
#include <system_error>
#include <utility>

namespace gd::core {
namespace {

constexpr std::array<std::string_view, 4> kAtlasStems{
    "GJ_GameSheet", "GJ_LaunchSheet", "GJ_popup", "CCControlColourPickerSpriteSheet"};
constexpr std::array<std::string_view, 4> kStandaloneTextures{
    "game_bg_01_001.png", "groundSquare_001.png", "floor.png", "GJ_gradientBG.png"};
constexpr std::array<std::string_view, 3> kFontStems{"bigFont", "goldFont", "chatFont"};
constexpr std::array<std::string_view, 5> kEffects{
    "achievement_01.ogg", "endStart_02.ogg", "explode_11.ogg",
    "playSound_01.ogg", "quitSound_01.ogg"};

bool isFile(const std::filesystem::path& path) noexcept {
    std::error_code error;
    return std::filesystem::is_regular_file(path, error) && !error;
}

std::filesystem::path normalizeRoot(const std::filesystem::path& supplied) {
    const auto nested = supplied / "assets";
    if (std::filesystem::is_directory(nested)) return nested;
    return supplied;
}

std::optional<std::filesystem::path> resolvePair(const std::filesystem::path& root,
                                                 std::string_view stem,
                                                 std::string_view first_extension,
                                                 std::string_view second_extension) {
    for (const std::string_view suffix : {"-hd", ""}) {
        const std::string name = std::string(stem) + std::string(suffix);
        const auto descriptor = root / (name + std::string(first_extension));
        const auto texture = root / (name + std::string(second_extension));
        if (isFile(descriptor) && isFile(texture)) return descriptor;
    }
    return std::nullopt;
}

std::optional<std::filesystem::path> resolveImage(const std::filesystem::path& root,
                                                  std::string_view filename) {
    const std::filesystem::path original(filename);
    const auto stem = original.stem().string();
    const auto extension = original.extension().string();
    const auto hd = root / (stem + "-hd" + extension);
    if (isFile(hd)) return hd;
    const auto sd = root / original;
    if (isFile(sd)) return sd;
    return std::nullopt;
}

std::optional<std::filesystem::path> resolveExact(const std::filesystem::path& root,
                                                  std::string_view filename) {
    const auto path = root / std::filesystem::path(filename);
    if (isFile(path)) return path;
    return std::nullopt;
}

void addRecord(RuntimeAssetInventory& inventory, std::string key,
               RuntimeAssetKind kind, std::string expected,
               std::optional<std::filesystem::path> resolved,
               bool required_for_visuals = false) {
    inventory.records.push_back({std::move(key), kind, std::move(expected),
                                 resolved.value_or(std::filesystem::path{}),
                                 resolved.has_value(), required_for_visuals});
}

const RuntimeAssetRecord* findRecord(const RuntimeAssetInventory& inventory,
                                     std::string_view key) noexcept {
    for (const auto& record : inventory.records) {
        if (record.key == key) return &record;
    }
    return nullptr;
}

}  // namespace

std::optional<std::filesystem::path> RuntimeAssetInventory::builtInTrack(int track_id) const {
    const auto filename = builtInAudioFilename(track_id);
    if (!filename) return std::nullopt;
    const std::string key = "kA1:" + std::to_string(track_id);
    const auto* record = findRecord(*this, key);
    if (record == nullptr || !record->available) return std::nullopt;
    return record->resolved_path;
}

std::optional<std::filesystem::path> RuntimeAssetInventory::packagedEffect(
    std::string_view filename) const {
    for (const auto effect : kEffects) {
        if (effect == filename) {
            const auto* record = findRecord(*this, filename);
            if (record != nullptr && record->available) return record->resolved_path;
            return std::nullopt;
        }
    }
    return std::nullopt;
}

RuntimeAssetInventory inspectRuntimeAssets(const std::filesystem::path& root) {
    RuntimeAssetInventory inventory;
    inventory.asset_root = normalizeRoot(root);

    for (const auto stem : kAtlasStems) {
        const auto resolved = resolvePair(inventory.asset_root, stem, ".plist", ".png");
        const std::string key = stem == "GJ_GameSheet" ? "gameplay_atlas" : std::string(stem);
        addRecord(inventory, key, RuntimeAssetKind::AtlasPair,
                  std::string(stem) + ".plist + .png", resolved,
                  stem == "GJ_GameSheet");
        if (stem == "GJ_GameSheet" && resolved) inventory.gameplay_atlas_available = true;
    }

    for (const auto filename : kStandaloneTextures) {
        addRecord(inventory, std::string(filename), RuntimeAssetKind::Texture,
                  std::string(filename), resolveImage(inventory.asset_root, filename), false);
    }
    for (const auto stem : kFontStems) {
        const auto resolved = resolvePair(inventory.asset_root, stem, ".fnt", ".png");
        addRecord(inventory, std::string(stem), RuntimeAssetKind::FontPair,
                  std::string(stem) + ".fnt + .png", resolved, false);
    }

    for (const auto& level : builtInLevels()) {
        const auto resolved = resolveExact(inventory.asset_root, level.audio_filename);
        addRecord(inventory, "kA1:" + std::to_string(level.audio_track),
                  RuntimeAssetKind::Music, level.audio_filename, resolved, false);
    }
    for (const auto filename : {"menuLoop.mp3", "StayInsideMe.mp3"}) {
        addRecord(inventory, filename, RuntimeAssetKind::Music, filename,
                  resolveExact(inventory.asset_root, filename), false);
    }
    for (const auto filename : kEffects) {
        addRecord(inventory, std::string(filename), RuntimeAssetKind::SoundEffect,
                  std::string(filename), resolveExact(inventory.asset_root, filename), false);
    }
    return inventory;
}

}  // namespace gd::core
