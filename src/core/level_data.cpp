#include "core/level_data.h"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <system_error>
#include <utility>

namespace gd::core {
namespace {

std::string_view trim(std::string_view value) {
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t' || value.front() == '\r' || value.front() == '\n')) {
        value.remove_prefix(1);
    }
    while (!value.empty() && (value.back() == ' ' || value.back() == '\t' || value.back() == '\r' || value.back() == '\n')) {
        value.remove_suffix(1);
    }
    return value;
}

int parseInteger(std::string_view value, const char* field) {
    int parsed{};
    const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
    if (value.empty() || result.ec != std::errc{} || result.ptr != value.data() + value.size()) {
        throw LevelParseError(std::string("invalid integer in field ") + field);
    }
    return parsed;
}

float parseFloat(std::string_view value, const char* field) {
    std::string owned(value);
    char* end = nullptr;
    const float parsed = std::strtof(owned.c_str(), &end);
    if (owned.empty() || end != owned.c_str() + owned.size() || !std::isfinite(parsed)) {
        throw LevelParseError(std::string("invalid finite number in field ") + field);
    }
    return parsed;
}

}  // namespace

std::optional<int> nativeTypeCodeForObjectId(int object_id) noexcept {
    switch (object_id) {
        // The native setup fallback assigns type 7 to non-editor frame names.
        case 1: case 2: case 3: case 4: case 6: case 7: case 40: return 7;
        // edit_e* frame names take the other customSetup fallback (type 0).
        case 22: case 23: case 24: case 25: case 26: case 27: case 28:
        case 29: case 30: case 31: case 32: case 33: case 34:
        case 42: case 43: return 0;
        case 8: case 9: case 39: return 2;
        case 10: return 4;
        case 11: return 3;
        case 12: return 6;
        case 13: return 5;
        case 5: case 15: case 16: case 17: case 18: case 19: case 20: case 21:
        case 38: case 41: case 44: return 7;
        case 37: return 8;
        case 35: return 9;
        case 36: return 10;
        case 45: return 11;
        case 46: return 12;
        case 47: return 13;
        default: return std::nullopt;
    }
}

namespace {

std::optional<std::array<std::uint8_t, 3>> parseRgbSettings(
    const std::map<std::string, std::string, std::less<>>& fields,
    const char* red_key, const char* green_key, const char* blue_key) {
    const auto red = fields.find(red_key);
    const auto green = fields.find(green_key);
    const auto blue = fields.find(blue_key);
    if (red == fields.end() || green == fields.end() || blue == fields.end()) {
        return std::nullopt;
    }
    return std::array<std::uint8_t, 3>{
        static_cast<std::uint8_t>(parseInteger(red->second, red_key)),
        static_cast<std::uint8_t>(parseInteger(green->second, green_key)),
        static_cast<std::uint8_t>(parseInteger(blue->second, blue_key)),
    };
}

}  // namespace

std::optional<std::string_view> frameNameForObjectId(int object_id) noexcept {
    switch (object_id) {
        case 1: return "square_01_001.png";
        case 2: return "square_02_001.png";
        case 3: return "square_03_001.png";
        case 4: return "square_04_001.png";
        case 5: return "square_05_001.png";
        case 6: return "square_06_001.png";
        case 7: return "square_07_001.png";
        case 8: return "spike_01_001.png";
        case 9: return "pit_01_001.png";
        case 10: return "portal_01_front_001.png";
        case 11: return "portal_02_front_001.png";
        case 12: return "portal_03_front_001.png";
        case 13: return "portal_04_front_001.png";
        case 15: return "rod_01_001.png";
        case 16: return "rod_02_001.png";
        case 17: return "rod_03_001.png";
        case 18: return "d_spikes_01_001.png";
        case 19: return "d_spikes_02_001.png";
        case 20: return "d_spikes_03_001.png";
        case 21: return "d_spikes_04_001.png";
        case 22: return "edit_eeNone_001.png";
        case 23: return "edit_eeFB_001.png";
        case 24: return "edit_eeFT_001.png";
        case 25: return "edit_eeFL_001.png";
        case 26: return "edit_eeFR_001.png";
        case 27: return "edit_eeSU_001.png";
        case 28: return "edit_eeSD_001.png";
        case 29: return "edit_eTintBG_001.png";
        case 30: return "edit_eTintG_001.png";
        case 31: return "edit_eStartPos_001.png";
        case 32: return "edit_eGhostE_001.png";
        case 33: return "edit_eGhostD_001.png";
        case 34: return "edit_eLevelEnd_001.png";
        case 35: return "bump_01_001.png";
        case 36: return "ring_01_001.png";
        case 39: return "spike_02_001.png";
        case 40: return "plank_01_001.png";
        case 41: return "chain_01_001.png";
        case 42: return "edit_eBGEOn_001.png";
        case 43: return "edit_eBGEOff_001.png";
        case 45: return "portal_05_front_001.png";
        case 46: return "portal_06_front_001.png";
        case 47: return "portal_07_front_001.png";
        default: return std::nullopt;
    }
}

std::optional<SpritePlacement> spritePlacementForObject(const ObjectRecord& object) noexcept {
    if (!object.has_position) {
        return std::nullopt;
    }
    const auto frame_name = frameNameForObjectId(object.object_id);
    if (!frame_name) {
        return std::nullopt;
    }
    return SpritePlacement{
        *frame_name,
        object.x,
        object.y,
        object.flip_x.value_or(false),
        object.flip_y.value_or(false),
        static_cast<float>(object.rotation_degrees.value_or(0)),
        object.tint_rgb,
        object.tint_duration,
    };
}

ObjectRecord parseObjectRecord(std::string_view encoded_object) {
    encoded_object = trim(encoded_object);
    if (encoded_object.empty()) {
        throw LevelParseError("empty object record");
    }

    ObjectRecord object;
    std::size_t cursor = 0;
    std::size_t pair_count = 0;
    while (cursor < encoded_object.size()) {
        const auto key_end = encoded_object.find(',', cursor);
        if (key_end == std::string_view::npos) {
            throw LevelParseError("object record has a key without a value");
        }
        const auto value_end = encoded_object.find(',', key_end + 1);
        const auto key = trim(encoded_object.substr(cursor, key_end - cursor));
        const auto value = trim(encoded_object.substr(
            key_end + 1,
            value_end == std::string_view::npos ? encoded_object.size() - key_end - 1 : value_end - key_end - 1));
        if (key.empty() || value.empty() || (value_end != std::string_view::npos && value_end + 1 == encoded_object.size())) {
            throw LevelParseError("object record contains an empty key or value");
        }
        const auto [it, inserted] = object.fields.emplace(std::string(key), std::string(value));
        if (!inserted) {
            throw LevelParseError("object record contains a duplicate key: " + it->first);
        }
        ++pair_count;
        if (value_end == std::string_view::npos) {
            cursor = encoded_object.size();
        } else {
            cursor = value_end + 1;
        }
    }
    if (pair_count == 0) {
        throw LevelParseError("object record contains no fields");
    }

    auto id = object.fields.find("1");
    const auto settings_id = object.fields.find("kS1");
    if (id != object.fields.end() && settings_id != object.fields.end()) {
        throw LevelParseError("object record has conflicting numeric and settings ID keys");
    }
    if (id == object.fields.end()) {
        id = settings_id;
    }
    const auto x = object.fields.find("2");
    const auto y = object.fields.find("3");
    if (id == object.fields.end()) {
        throw LevelParseError("object record requires field 1 (id) or kS1 (level-settings id)");
    }
    if ((x == object.fields.end()) != (y == object.fields.end())) {
        throw LevelParseError("object record must provide both position fields 2 (x) and 3 (y), or neither");
    }
    object.is_level_settings = id == settings_id;
    if (object.is_level_settings) {
        // kS1 is the red channel of the start background color, not an object ID.
        object.object_id = 0;
        LevelSettings settings;
        settings.start_background_rgb = parseRgbSettings(object.fields, "kS1", "kS2", "kS3");
        settings.start_ground_rgb = parseRgbSettings(object.fields, "kS4", "kS5", "kS6");
        if (const auto track = object.fields.find("kA1"); track != object.fields.end()) {
            settings.audio_track = parseInteger(track->second, "kA1");
        }
        object.level_settings = std::move(settings);
    } else {
        object.object_id = parseInteger(id->second, "1");
        object.native_type_code = nativeTypeCodeForObjectId(object.object_id);
    }
    if (x != object.fields.end()) {
        object.x = parseFloat(x->second, "2");
        object.y = parseFloat(y->second, "3");
        object.has_position = true;
    }

    const auto parseFlag = [&](const char* key) -> std::optional<bool> {
        const auto it = object.fields.find(key);
        if (it == object.fields.end()) return std::nullopt;
        return parseInteger(it->second, key) != 0;
    };
    object.flip_x = parseFlag("4");
    object.flip_y = parseFlag("5");
    if (const auto it = object.fields.find("6"); it != object.fields.end()) {
        object.rotation_degrees = parseInteger(it->second, "6");
    }
    if (const auto red = object.fields.find("7"); red != object.fields.end()) {
        const auto green = object.fields.find("8");
        const auto blue = object.fields.find("9");
        if (green != object.fields.end() && blue != object.fields.end()) {
            // The ARM code writes these integer values into three unsigned bytes.
            object.tint_rgb = std::array<std::uint8_t, 3>{
                static_cast<std::uint8_t>(parseInteger(red->second, "7")),
                static_cast<std::uint8_t>(parseInteger(green->second, "8")),
                static_cast<std::uint8_t>(parseInteger(blue->second, "9")),
            };
        }
    }
    if (const auto it = object.fields.find("10"); it != object.fields.end()) {
        object.tint_duration = parseFloat(it->second, "10");
    }
    return object;
}

std::vector<ObjectRecord> parseLevelObjects(std::string_view encoded) {
    std::vector<ObjectRecord> objects;
    std::size_t cursor = 0;
    while (cursor <= encoded.size()) {
        const auto separator = encoded.find(';', cursor);
        const auto end = separator == std::string_view::npos ? encoded.size() : separator;
        const auto record = trim(encoded.substr(cursor, end - cursor));
        if (!record.empty()) {
            objects.push_back(parseObjectRecord(record));
        }
        if (separator == std::string_view::npos) {
            break;
        }
        cursor = separator + 1;
    }
    return objects;
}

}  // namespace gd::core
