#include "core/animation_timeline.h"
#include "core/local_assets.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>

namespace {
bool check(bool condition, const char* message) {
    if (!condition) std::cerr << "FAIL: " << message << '\n';
    return condition;
}

bool writeFile(const std::filesystem::path& path, std::string_view bytes) {
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    if (error) return false;
    std::ofstream output(path, std::ios::binary);
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return output.good();
}

const gd::core::RuntimeAssetRecord* findRecord(
    const gd::core::RuntimeAssetInventory& inventory, std::string_view key) {
    for (const auto& record : inventory.records) if (record.key == key) return &record;
    return nullptr;
}
}  // namespace

int main() {
    using namespace gd::core;
    bool ok = true;
    std::error_code error;
    const auto temporary = std::filesystem::temp_directory_path() / "gd101-presentation-assets-test";
    std::filesystem::remove_all(temporary, error);
    error.clear();
    const auto extraction_root = temporary / "extracted";
    const auto assets_root = extraction_root / "assets";
    ok &= check(writeFile(assets_root / "GJ_GameSheet-hd.plist", "plist fixture") &&
                    writeFile(assets_root / "GJ_GameSheet-hd.png", "texture fixture") &&
                    writeFile(assets_root / "GJ_GameSheet.plist", "sd plist") &&
                    writeFile(assets_root / "GJ_GameSheet.png", "sd texture") &&
                    writeFile(assets_root / "GJ_popup-hd.plist", "popup plist") &&
                    writeFile(assets_root / "GJ_popup-hd.png", "popup texture") &&
                    writeFile(assets_root / "StereoMadness.mp3", "music fixture") &&
                    writeFile(assets_root / "playSound_01.ogg", "effect fixture") &&
                    writeFile(assets_root / "menuLoop.mp3", "fallback fixture"),
                "temporary APK-like assets fixture is created");

    const auto inventory = inspectRuntimeAssets(extraction_root);
    const auto* gameplay_atlas = findRecord(inventory, "gameplay_atlas");
    const auto* popup_atlas = findRecord(inventory, "GJ_popup");
    ok &= check(inventory.gameplay_atlas_available && gameplay_atlas != nullptr &&
                    gameplay_atlas->available &&
                    gameplay_atlas->resolved_path.filename() == "GJ_GameSheet-hd.plist" &&
                    popup_atlas != nullptr && popup_atlas->available &&
                    popup_atlas->resolved_path.filename() == "GJ_popup-hd.plist" &&
                    inventory.asset_root == assets_root,
                "inventory recognizes extraction parent, gameplay/UI atlas pairs, and HD-first policy");
    ok &= check(inventory.builtInTrack(0).has_value() && !inventory.builtInTrack(1) &&
                    !inventory.builtInTrack(99),
                "kA1 inventory returns only packaged, catalogued built-in tracks");
    ok &= check(inventory.packagedEffect("playSound_01.ogg").has_value() &&
                    !inventory.packagedEffect("../playSound_01.ogg") &&
                    !inventory.packagedEffect("unmapped.ogg"),
                "SFX inventory is a fixed filename allowlist and cannot escape the root");
    const auto* missing_font = findRecord(inventory, "bigFont");
    const auto* missing_music = findRecord(inventory, "kA1:1");
    ok &= check(missing_font != nullptr && !missing_font->available &&
                    missing_music != nullptr && !missing_music->available,
                "absent fonts and unavailable Lite tracks are reported as optional, not fatal");

    const auto absent = inspectRuntimeAssets(temporary / "not-present");
    ok &= check(!absent.gameplay_atlas_available && !absent.builtInTrack(0) &&
                    !absent.packagedEffect("playSound_01.ogg"),
                "missing extraction root yields clean empty fallbacks");

    AnimationTimeline timeline;
    AnimationSequence provisional{"fixture", {{"frame_a", 0.1}, {"frame_b", 0.2}}, true, false};
    ok &= check(timeline.setSequence(provisional) && timeline.currentFrame() == "frame_a" &&
                    !timeline.timingVerified(),
                "generic animation sequence accepts explicit provisional data without game defaults");
    ok &= check(timeline.advance(0.1) && timeline.currentFrame() == "frame_b" &&
                    timeline.advance(0.2) && timeline.currentFrame() == "frame_a",
                "looping timeline advances and wraps at caller-provided duration boundaries");
    ok &= check(!timeline.setSequence({"invalid", {{"", 0.1}}, true, false}) &&
                    !timeline.advance(-0.1),
                "invalid names/durations and negative deltas are rejected");

    std::filesystem::remove_all(temporary, error);
    if (!ok) return EXIT_FAILURE;
    std::cout << "Local asset inventory fallbacks and generic animation timing checks passed\n";
    return EXIT_SUCCESS;
}
