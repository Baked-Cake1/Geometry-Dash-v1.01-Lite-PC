#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace gd::core {

struct LevelSettings {
    // Native LevelSettingsObject::objectFromString groups kS1-kS3 into its
    // start background color and kS4-kS6 into its start ground color.
    std::optional<std::array<std::uint8_t, 3>> start_background_rgb;
    std::optional<std::array<std::uint8_t, 3>> start_ground_rgb;
    std::optional<int> audio_track;
};

struct ObjectRecord {
    int object_id{};
    float x{};
    float y{};
    // kS1 settings records are not GameObjects and have no world position.
    bool is_level_settings{false};
    bool has_position{false};
    std::optional<LevelSettings> level_settings;
    // Native GameObject::customSetup type from the switch or its proven
    // edit_e/non-edit_e fallback. nullopt means no type was recovered.
    std::optional<int> native_type_code;
    // Confirmed native setup fields, exposed only when present in the source record.
    std::optional<bool> flip_x;
    std::optional<bool> flip_y;
    std::optional<int> rotation_degrees;
    std::optional<std::array<std::uint8_t, 3>> tint_rgb;
    std::optional<float> tint_duration;
    // Preserve unrecognized or partially understood fields verbatim.
    std::map<std::string, std::string, std::less<>> fields;
};

class LevelParseError final : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Recovered v1.01 grammar: key,value,key,value,... pairs separated by commas,
// with object records separated by semicolons. Empty records are ignored.
// Numeric key 1 is the normal object ID; kS1 is accepted for the embedded
// LevelSettingsObject header. Position keys 2/3 may both be absent on headers.
std::vector<ObjectRecord> parseLevelObjects(std::string_view encoded);
ObjectRecord parseObjectRecord(std::string_view encoded_object);
std::optional<int> nativeTypeCodeForObjectId(int object_id) noexcept;
// Exact frame keys recovered from GameObject::keyToFrame; nullopt means the
// switch returns the original key string rather than a mapped frame.
std::optional<std::string_view> frameNameForObjectId(int object_id) noexcept;

struct SpritePlacement {
    std::string_view frame_name;
    float x{};
    float y{};
    bool flip_x{};
    bool flip_y{};
    float rotation_degrees{};
    std::optional<std::array<std::uint8_t, 3>> tint_rgb;
    std::optional<float> tint_duration;
};

// Core placement data for positioned records with a recovered frame mapping.
// This does not imply that frame geometry or native hitboxes are recovered.
std::optional<SpritePlacement> spritePlacementForObject(const ObjectRecord& object) noexcept;

}  // namespace gd::core
