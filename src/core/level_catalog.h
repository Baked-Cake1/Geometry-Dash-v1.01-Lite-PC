#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

namespace gd::core {

// Direct LevelTools::getLevel and audio dispatch metadata recovered from the
// v1.01 ARM binary. Filenames identify the corresponding strings extracted by
// scripts/extract_assets.py; they are not checked-in level data.
struct BuiltInLevelMetadata {
    int level_number{};
    const char* title{};
    int audio_track{};
    const char* audio_filename{};
    const char* object_data_filename{};
};

const std::array<BuiltInLevelMetadata, 10>& builtInLevels() noexcept;
std::optional<BuiltInLevelMetadata> builtInLevel(int level_number) noexcept;
std::optional<std::string_view> builtInAudioFilename(int audio_track) noexcept;

enum class AudioSelectionStatus { RequestedTrack, MenuLoopFallback, Silent };
struct AudioSelection {
    std::string_view filename;
    AudioSelectionStatus status{AudioSelectionStatus::Silent};
};

// Select a requested track or degrade to menuLoop.mp3 / silence. Availability
// is supplied by the platform layer so gd101_core stays filesystem-independent.
AudioSelection selectAudioTrack(std::string_view requested_track,
                                bool requested_track_available,
                                bool menu_loop_available) noexcept;

}  // namespace gd::core
