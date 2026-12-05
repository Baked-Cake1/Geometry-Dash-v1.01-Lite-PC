#include "core/level_catalog.h"

namespace gd::core {
namespace {

constexpr std::array<BuiltInLevelMetadata, 10> kBuiltInLevels{{
    {1, "Stereo Madness", 0, "StereoMadness.mp3", "embedded_levels/level_01_stereo_madness.txt"},
    {2, "Back On Track", 1, "BackOnTrack.mp3", "embedded_levels/level_02_back_on_track.txt"},
    {3, "Polargeist", 2, "Polargeist.mp3", "embedded_levels/level_03_polargeist.txt"},
    {4, "Dry Out", 3, "DryOut.mp3", "embedded_levels/level_04_dry_out.txt"},
    {5, "Base After Base", 4, "BaseAfterBase.mp3", "embedded_levels/level_05_base_after_base.txt"},
    {6, "Cant Let Go", 5, "CantLetGo.mp3", "embedded_levels/level_06_cant_let_go.txt"},
    {7, "Jumper", 6, "Jumper.mp3", "embedded_levels/level_07_jumper.txt"},
    {8, "Time Machine", 7, "TimeMachine.mp3", "embedded_levels/level_08_time_machine.txt"},
    {9, "Cycles", 8, "Cycles.mp3", "embedded_levels/level_09_cycles.txt"},
    {10, "xStep", 9, "xStep.mp3", "embedded_levels/level_10_xstep.txt"},
}};

}  // namespace

const std::array<BuiltInLevelMetadata, 10>& builtInLevels() noexcept {
    return kBuiltInLevels;
}

std::optional<BuiltInLevelMetadata> builtInLevel(int level_number) noexcept {
    if (level_number < 1 || level_number > static_cast<int>(kBuiltInLevels.size())) {
        return std::nullopt;
    }
    return kBuiltInLevels[static_cast<std::size_t>(level_number - 1)];
}

std::optional<std::string_view> builtInAudioFilename(int audio_track) noexcept {
    for (const auto& level : kBuiltInLevels) {
        if (level.audio_track == audio_track) {
            return level.audio_filename;
        }
    }
    return std::nullopt;
}

AudioSelection selectAudioTrack(std::string_view requested_track,
                                bool requested_track_available,
                                bool menu_loop_available) noexcept {
    if (!requested_track.empty() && requested_track_available) {
        return {requested_track, AudioSelectionStatus::RequestedTrack};
    }
    if (menu_loop_available) {
        return {"menuLoop.mp3", AudioSelectionStatus::MenuLoopFallback};
    }
    return {{}, AudioSelectionStatus::Silent};
}

}  // namespace gd::core
