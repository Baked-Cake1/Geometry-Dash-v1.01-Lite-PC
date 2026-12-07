#include "core/checkpoint_routes.h"
#include "core/level_catalog.h"
#include "core/level_data.h"
#include "core/native_motion.h"
#include "core/player_physics.h"
#include "core/standard_cube_physics.h"
#include "core/standard_ship_physics.h"
#include "core/run_progress.h"
#include "core/section_scan.h"
#include "platform/mobile_stubs.h"

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

template <typename Callable>
void checkThrows(Callable&& callable, const char* message) {
    try {
        callable();
        check(false, message);
    } catch (const gd::core::LevelParseError&) {
    }
}

void testLevelParser() {
    const auto objects = gd::core::parseLevelObjects(
        "1,1,2,100,3,80,4,1,5,0,6,0,7,0,8,0,9,0,10,0.75; 1,8,2,200,3,96; ");
    check(objects.size() == 2, "semicolon separates object records and trailing separators are ignored");
    if (objects.size() == 2) {
        check(objects[0].object_id == 1, "field 1 is the object ID");
        check(objects[0].x == 100.0F && objects[0].y == 80.0F, "fields 2 and 3 map to coordinates");
        check(objects[0].flip_x == true && objects[0].flip_y == false, "keys 4 and 5 decode as horizontal and vertical flips");
        check(objects[0].rotation_degrees == 0, "key 6 decodes as integer rotation");
        check(objects[0].tint_rgb == std::array<std::uint8_t, 3>{0, 0, 0}, "keys 7, 8, and 9 decode as tint RGB bytes");
        check(objects[0].tint_duration == 0.75F, "key 10 decodes as tint duration");
        const auto placement = gd::core::spritePlacementForObject(objects[0]);
        check(placement && placement->frame_name == "square_01_001.png" &&
                  placement->x == 100.0F && placement->y == 80.0F &&
                  placement->flip_x && !placement->flip_y &&
                  placement->rotation_degrees == 0.0F &&
                  placement->tint_rgb == std::array<std::uint8_t, 3>{0, 0, 0} &&
                  placement->tint_duration == 0.75F,
              "core exposes recovered frame, placement, transforms, tint, and duration as sprite data");
        check(objects[0].fields.at("4") == "1", "recognized fields are also preserved verbatim");
        check(objects[0].fields.at("10") == "0.75", "extended fields retain their original text");
        check(objects[1].object_id == 8 && objects[1].x == 200.0F, "second object parsed independently");
        check(objects[1].native_type_code == 2, "ID 8 receives the recovered customSetup type code 2");
    }
    check(gd::core::parseLevelObjects("").empty(), "empty level parses as no objects");
    checkThrows([] { gd::core::parseObjectRecord("1,1,2,3,3"); }, "missing value is rejected");
    checkThrows([] { gd::core::parseObjectRecord("1,1,2,3,3,4,"); }, "trailing key/value separator is rejected");
    checkThrows([] { gd::core::parseObjectRecord("1,1,1,2,2,3,3,4"); }, "duplicate field is rejected");
    checkThrows([] { gd::core::parseObjectRecord("1,1,2,nan,3,4"); }, "non-finite coordinates are rejected");
    checkThrows([] { gd::core::parseObjectRecord("1,not-an-id,2,3,3,4"); }, "invalid object ID is rejected");
    checkThrows([] { gd::core::parseObjectRecord("1,1,2,3,3,4,4,nope"); }, "invalid flip flag is rejected");
    checkThrows([] { gd::core::parseObjectRecord("1,1,2,3,3,4,6,90.5"); }, "rotation follows the recovered integer conversion");
    checkThrows([] { gd::core::parseObjectRecord("1,1,2,3,3,4,7,1,8,2,9,3,10,inf"); }, "non-finite tint duration is rejected");
    const auto wrapped_color = gd::core::parseObjectRecord("1,1,2,3,3,4,7,256,8,-1,9,3");
    check(wrapped_color.tint_rgb == std::array<std::uint8_t, 3>{0, 255, 3}, "RGB values truncate to the native unsigned-byte representation");
    check(gd::core::nativeTypeCodeForObjectId(35) == 9 && gd::core::nativeTypeCodeForObjectId(36) == 10,
          "bump and ring frame IDs receive recovered native type codes");
    for (const int id : {1, 2, 3, 4, 6, 7, 40}) {
        check(gd::core::nativeTypeCodeForObjectId(id) == 7,
              "non-editor fallback frame names receive native setup type 7");
    }
    for (const int id : {22, 23, 24, 26, 27, 29, 30, 32, 33}) {
        check(gd::core::nativeTypeCodeForObjectId(id) == 0,
              "observed edit_e frame names receive native setup type 0");
    }
    check(gd::core::nativeTypeCodeForObjectId(10) == 4 && gd::core::nativeTypeCodeForObjectId(11) == 3 &&
          gd::core::nativeTypeCodeForObjectId(12) == 6 && gd::core::nativeTypeCodeForObjectId(13) == 5 &&
          gd::core::nativeTypeCodeForObjectId(45) == 11 && gd::core::nativeTypeCodeForObjectId(46) == 12 &&
          gd::core::nativeTypeCodeForObjectId(47) == 13,
          "portal object IDs receive their directly observed customSetup type codes");
    check(!gd::core::nativeTypeCodeForObjectId(14),
          "unobserved fallback frame IDs without a recovered setup key remain unmapped");

    const auto setting_records = gd::core::parseLevelObjects(
        "kS1,40,kS2,62,kS3,255,kS4,0,kS5,19,kS6,200,kA1,0;1,8,2,525,3,15");
    check(setting_records.size() == 2 && setting_records[0].is_level_settings &&
              !setting_records[0].has_position && setting_records[0].object_id == 0 &&
              !setting_records[0].native_type_code && setting_records[0].fields.at("kA1") == "0" &&
              setting_records[0].level_settings &&
              setting_records[0].level_settings->start_background_rgb ==
                  std::array<std::uint8_t, 3>{40, 62, 255} &&
              setting_records[0].level_settings->start_ground_rgb ==
                  std::array<std::uint8_t, 3>{0, 19, 200} &&
              setting_records[0].level_settings->audio_track == 0,
          "settings headers expose native start colors and audio track without inventing an object ID");
    check(setting_records.size() == 2 && setting_records[1].has_position &&
              setting_records[1].native_type_code == 2,
          "embedded object records retain world positions and recovered native type codes");
    const auto partial_settings = gd::core::parseObjectRecord("kS1,10,kS2,20,kA1,1");
    check(partial_settings.level_settings &&
              !partial_settings.level_settings->start_background_rgb &&
              !partial_settings.level_settings->start_ground_rgb &&
              partial_settings.level_settings->audio_track == 1,
          "incomplete settings color triples stay raw while a present audio key is typed");
    const auto wrapped_settings = gd::core::parseObjectRecord(
        "kS1,256,kS2,-1,kS3,3,kS4,4,kS5,5,kS6,6");
    check(wrapped_settings.level_settings &&
              wrapped_settings.level_settings->start_background_rgb ==
                  std::array<std::uint8_t, 3>{0, 255, 3} &&
              wrapped_settings.level_settings->start_ground_rgb ==
                  std::array<std::uint8_t, 3>{4, 5, 6},
          "native start colors retain the low byte of integer component values");
    checkThrows([] { gd::core::parseObjectRecord("1,8,2,10"); },
                "position fields must be supplied as a pair");

    check(gd::core::builtInLevels().size() == 1 &&
              gd::core::builtInLevel(1)->title == std::string_view("Stereo Madness") &&
              std::string_view(gd::core::builtInLevel(1)->object_data_filename) ==
                  "embedded_levels/level_01_stereo_madness.txt",
          "active built-in catalog contains only the APK-derived Stereo Madness level");
    check(!gd::core::builtInLevel(0) && !gd::core::builtInLevel(2) &&
              !gd::core::builtInLevel(10),
          "built-in catalog rejects every level number except Stereo Madness");
    check(gd::core::builtInAudioFilename(0) == "StereoMadness.mp3" &&
              !gd::core::builtInAudioFilename(1) && !gd::core::builtInAudioFilename(9),
          "active level audio catalog exposes only the Stereo Madness kA1=0 track");
    const auto preferred_audio = gd::core::selectAudioTrack("StereoMadness.mp3", true, true);
    const auto fallback_audio = gd::core::selectAudioTrack("StereoMadness.mp3", false, true);
    const auto silent_audio = gd::core::selectAudioTrack("StereoMadness.mp3", false, false);
    check(preferred_audio.status == gd::core::AudioSelectionStatus::RequestedTrack &&
              preferred_audio.filename == "StereoMadness.mp3",
          "audio selection prefers the available Stereo Madness track");
    check(fallback_audio.status == gd::core::AudioSelectionStatus::MenuLoopFallback &&
              fallback_audio.filename == "menuLoop.mp3",
          "missing Stereo Madness music falls back to the menu loop when present");
    check(silent_audio.status == gd::core::AudioSelectionStatus::Silent &&
              silent_audio.filename.empty(),
          "audio selection degrades to silence when both tracks are absent");

    constexpr int observed_ids[] = {1,2,3,4,5,6,7,8,9,10,11,12,13,15,16,17,18,19,20,21,
        22,23,24,26,27,29,30,32,33,35,36,39,40,41,45,46,47};
    for (const int id : observed_ids) {
        check(gd::core::frameNameForObjectId(id).has_value(),
              "analyzed native object IDs retain their recovered frame-name mapping");
    }
    check(gd::core::frameNameForObjectId(22) == std::string_view("edit_eeNone_001.png") &&
              gd::core::frameNameForObjectId(47) == std::string_view("portal_07_front_001.png"),
          "frame metadata includes editor-family and final portal keys");
    check(!gd::core::frameNameForObjectId(14) && !gd::core::frameNameForObjectId(37) &&
              !gd::core::frameNameForObjectId(38) && !gd::core::frameNameForObjectId(44),
          "keyToFrame fallback IDs remain unmapped instead of guessed");
}

void testProvisionalPhysics() {
    // Chosen test parameters validate the integrator only; they are not game constants.
    const gd::core::PlayerPhysics physics({10.0F, 20.0F, 30.0F});
    gd::core::PlayerState state{};
    check(physics.jump(state), "grounded living player can jump");
    check(state.velocity_y == 20.0F && !state.grounded, "jump impulse points away from normal gravity");
    physics.advance(state, 0.5F);
    check(std::abs(state.velocity_y - 15.0F) < 0.001F, "normal gravity reduces upward velocity");
    check(std::abs(state.y - 7.5F) < 0.001F, "semi-implicit Euler updates position");
    physics.setGravityFlipped(state, true);
    physics.advance(state, 1.0F);
    check(state.velocity_y == 25.0F, "flipped gravity accelerates upward");
    physics.land(state, 42.0F);
    check(state.grounded && state.y == 42.0F && state.velocity_y == 0.0F && state.alive,
          "ground landing resets velocity without marking the player dead");
    check(physics.jump(state), "grounded player remains jump-capable after landing");
    check(gd::core::collisionRouteForNativeType(3) == gd::core::CollisionRoute::GravityFlipOn &&
          gd::core::collisionRouteForNativeType(4) == gd::core::CollisionRoute::GravityFlipOff,
          "native types 3 and 4 call flipGravity(true) and flipGravity(false)");
    check(gd::core::collisionRouteForNativeType(5) == gd::core::CollisionRoute::FlyModePortal &&
          gd::core::collisionRouteForNativeType(13) == gd::core::CollisionRoute::RollModePortal,
          "native types 5 and 13 switch to fly and roll modes");
    check(gd::core::collisionRouteForNativeType(6) == gd::core::CollisionRoute::ExitFlyAndRollModes,
          "native type 6 exits both fly and roll modes");
    check(gd::core::collisionRouteForNativeType(9) == gd::core::CollisionRoute::BumpPropel &&
          gd::core::collisionRouteForNativeType(10) == gd::core::CollisionRoute::RingJump,
          "native types 9 and 10 call propellPlayer and ringJump respectively");
    check(gd::core::collisionRouteForNativeType(11) == gd::core::CollisionRoute::LayerFlipOn &&
          gd::core::collisionRouteForNativeType(12) == gd::core::CollisionRoute::LayerFlipOff,
          "native types 11 and 12 call toggleFlipped with true and false first arguments");
    physics.setMode(state, gd::core::PlayerMode::Fly);
    check(state.mode == gd::core::PlayerMode::Fly, "fly-mode transition is represented");
    physics.setMode(state, gd::core::PlayerMode::Roll);
    check(state.mode == gd::core::PlayerMode::Roll, "roll-mode transition is represented");
    physics.setGravityFlipped(state, true);
    check(state.gravity_flipped, "gravity-flip state can be toggled");
    physics.setGravityFlipped(state, false);
    check(!state.gravity_flipped, "gravity can be restored to its original direction");
    check(gd::core::collisionRouteForNativeType(2) == gd::core::CollisionRoute::Type2RectDestroyCandidate &&
          gd::core::collisionRouteForNativeType(7) == gd::core::CollisionRoute::CollidedWithObject &&
          gd::core::collisionRouteForNativeType(8) == gd::core::CollisionRoute::CollidedWithObject,
          "native type 2 uses the separate rect-destroy candidate path; types 7 and 8 use collidedWithObject");

    check(gd::core::sectionIndexForX(0.0F) == 0 &&
              gd::core::sectionIndexForX(99.99F) == 0 &&
              gd::core::sectionIndexForX(100.0F) == 1 &&
              gd::core::sectionIndexForX(-0.01F) == -1 &&
              gd::core::sectionIndexForX(-100.01F) == -2,
          "native sectionForPos floors X divided by 100, including negative coordinates");
    const auto first_sections = gd::core::neighboringSections(0, 4);
    const auto middle_sections = gd::core::neighboringSections(2, 4);
    const auto last_sections = gd::core::neighboringSections(3, 4);
    const auto negative_edge_sections = gd::core::neighboringSections(-1, 4);
    const auto past_end_sections = gd::core::neighboringSections(4, 4);
    check(first_sections && first_sections->first == 0 && first_sections->last == 1 &&
              middle_sections && middle_sections->first == 1 && middle_sections->last == 3 &&
              last_sections && last_sections->first == 2 && last_sections->last == 3 &&
              negative_edge_sections && negative_edge_sections->first == 0 && negative_edge_sections->last == 0 &&
              past_end_sections && past_end_sections->first == 3 && past_end_sections->last == 3 &&
              !gd::core::neighboringSections(-3, 4) && !gd::core::neighboringSections(0, 0),
          "first collision section pass clamps center plus/minus one to valid vector buckets");
    check(!gd::core::withinNativeCollisionYBounds(104.99F) &&
              gd::core::withinNativeCollisionYBounds(105.0F) &&
              gd::core::withinNativeCollisionYBounds(1590.0F) &&
              !gd::core::withinNativeCollisionYBounds(1590.01F),
          "native collision scan excludes strict Y outliers and includes both boundary planes");
    const gd::core::AxisAlignedRect type2Player{0, 0, 10, 10};
    const gd::core::AxisAlignedRect type2Object{9, 9, 12, 12};
    check(gd::core::overlaps(type2Player, type2Object) &&
              gd::core::collisionRouteForNativeType(2) == gd::core::CollisionRoute::Type2RectDestroyCandidate,
          "overlap qualifies native type 2 for its separate rect-destroy candidate path");
    check(!gd::core::overlaps(type2Player, {10.01F, 0, 12, 10}),
          "second-pass overlap filter rejects strictly separated rectangles before type dispatch");

    gd::core::RingJumpFlags ring_flags{};
    check(!gd::core::applyRingJumpBranchFlags(ring_flags), "ringJump returns when no ring object is touched");
    ring_flags.touched_ring_object = true;
    ring_flags.byte_0x35f = true;
    check(!gd::core::applyRingJumpBranchFlags(ring_flags) && ring_flags.touched_ring_object,
          "ringJump does not proceed without byte 0x363 set");
    gd::core::RingJumpFlags no_input_flag{};
    no_input_flag.touched_ring_object = true;
    no_input_flag.byte_0x363 = true;
    check(!gd::core::applyRingJumpBranchFlags(no_input_flag), "ringJump returns when byte 0x35f is clear");
    ring_flags.byte_0x363 = true;
    check(gd::core::applyRingJumpBranchFlags(ring_flags), "ringJump proceeds when touched-ring and both byte guards are set");
    check(ring_flags.byte_0x35d && !ring_flags.byte_0x428 && !ring_flags.byte_0x35e &&
          !ring_flags.byte_0x363 && !ring_flags.touched_ring_object && ring_flags.byte_0x455,
          "successful ringJump reproduces the observed flag stores and clears");
    check(gd::core::propelBaseVelocity(1) == 16.0F && gd::core::propelBaseVelocity(-1) == -16.0F,
          "propel base velocity uses the recovered 16.0 scale and gravity direction");
    check(gd::core::propelVelocity(1, gd::core::PlayerMode::Cube) == 16.0F &&
          std::abs(gd::core::propelVelocity(1, gd::core::PlayerMode::Roll) - 11.2F) < 0.001F,
          "propell path applies the recovered 0.7 multiplier only in roll mode");
    check(gd::core::overlaps({0, 0, 10, 10}, {9, 9, 12, 12}), "overlapping AABBs intersect");
    check(gd::core::overlaps({0, 0, 10, 10}, {10, 0, 12, 10}), "CCRect edge contact counts as intersection");
    check(gd::core::collisionRectBranch({0, 0, 10, 10}, {10, 2, 12, 8}) ==
              gd::core::CollisionRectBranch::DestroyPlayer,
          "the scaled-player/object intersecting-rect branch routes to destroyPlayer, including edge contact");
    check(gd::core::collisionRectBranch({0, 0, 10, 10}, {10.01F, 2, 12, 8}) ==
              gd::core::CollisionRectBranch::ContinueRemainingChecks,
          "strict rectangle separation continues to remaining predicates, not a presumed landing route");
    check(gd::core::verticalVelocityIsNegative(-0.25) &&
              !gd::core::verticalVelocityIsNegative(0.0) &&
              !gd::core::verticalVelocityIsNegative(0.25),
          "the recovered dcmplt branch tests vertical velocity against exactly zero");
    check(gd::core::verticalVelocityIsPositive(0.25) &&
              !gd::core::verticalVelocityIsPositive(0.0) &&
              !gd::core::verticalVelocityIsPositive(-0.25),
          "the recovered dcmpgt branch tests vertical velocity against exactly zero");
    check(gd::core::firstThresholdAtOrAboveObjectMaxY(4.0, 4.0) &&
              gd::core::secondThresholdAtOrAboveObjectMaxY(4.0, 4.0) &&
              gd::core::firstThresholdAtOrBelowObjectMinY(4.0, 4.0) &&
              gd::core::secondThresholdAtOrBelowObjectMinY(4.0, 4.0),
          "the four branch-confirmed T1/T2 comparisons include equality");
    check(!gd::core::firstThresholdAtOrAboveObjectMaxY(3.9, 4.0) &&
              !gd::core::secondThresholdAtOrAboveObjectMaxY(3.9, 4.0) &&
              !gd::core::firstThresholdAtOrBelowObjectMinY(4.1, 4.0) &&
              !gd::core::secondThresholdAtOrBelowObjectMinY(4.1, 4.0),
          "the T1/T2 helpers preserve the comparison direction around unequal values");
    physics.kill(state);
    check(!state.alive && !physics.jump(state), "fatal collision response marks the player dead and blocks jumping");
    try {
        physics.advance(state, -0.1F);
        check(false, "negative time step should throw");
    } catch (const std::invalid_argument&) {
    }
}

void testStandardCollisionGeometryAndRouting() {
    const auto native_rect = gd::core::standardGameObjectRect(
        50.0F, 40.0F, 20.0F, 10.0F, 0.5F, 0.3F, false);
    check(native_rect && native_rect->left == 45.0F && native_rect->right == 55.0F &&
              native_rect->bottom == 38.5F && native_rect->top == 41.5F,
          "GameObject rectangle scales stored width/height then centers on getRealPosition");
    const auto swapped_rect = gd::core::standardGameObjectRect(
        50.0F, 40.0F, 20.0F, 10.0F, 0.5F, 0.3F, true);
    check(swapped_rect && swapped_rect->left == 48.5F && swapped_rect->right == 51.5F &&
              swapped_rect->bottom == 35.0F && swapped_rect->top == 45.0F,
          "GameObject +0x2ac dimension swap occurs after applying independent scales");
    check(!gd::core::standardGameObjectRect(
              0.0F, 0.0F, -1.0F, 2.0F, 1.0F, 1.0F, false),
          "invalid negative native dimensions fail closed in the positive-scale helper");

    const gd::core::AxisAlignedRect full_player{0.0F, 0.0F, 20.0F, 40.0F};
    const auto narrow_player = gd::core::scaleCollisionRect(full_player, 0.3F, 0.3F);
    check(narrow_player && std::abs(narrow_player->left - 7.0F) < 0.0001F &&
              std::abs(narrow_player->right - 13.0F) < 0.0001F &&
              std::abs(narrow_player->bottom - 14.0F) < 0.0001F &&
              std::abs(narrow_player->top - 26.0F) < 0.0001F,
          "type 7/8 narrow player rectangle scales about the same center using 0.3 by 0.3");
    check(narrow_player && gd::core::collisionRectBranch(
              *narrow_player, {13.0F, 20.0F, 15.0F, 24.0F}) ==
              gd::core::CollisionRectBranch::DestroyPlayer &&
              gd::core::collisionRectBranch(
                  *narrow_player, {13.01F, 20.0F, 15.0F, 24.0F}) ==
              gd::core::CollisionRectBranch::ContinueRemainingChecks,
          "type 7/8 scaled intersection destroys with inclusive edge contact and rejects strict separation");

    for (const auto mode : {gd::core::PlayerMode::Cube, gd::core::PlayerMode::Fly}) {
        gd::core::AxisAlignedRect player{0.0F, 0.0F, 10.0F, 10.0F};
        const std::vector<gd::core::StandardCollisionObject> objects{
            {2, {0.0F, 0.0F, 2.0F, 2.0F}},  // deferred, no longer overlaps later
            {7, {0.0F, 0.0F, 10.0F, 10.0F}},
            {8, {30.0F, 30.0F, 40.0F, 40.0F}},
            {5, {30.0F, 30.0F, 40.0F, 40.0F}},
            {6, {30.0F, 30.0F, 40.0F, 40.0F}},
            {2, {30.0F, 30.0F, 32.0F, 32.0F}},  // overlaps after handlers
            {9, {30.0F, 30.0F, 40.0F, 40.0F}},  // excluded pad route
        };
        std::vector<std::string> order;
        std::vector<std::size_t> type2_deaths;
        gd::core::runStandardCollisionPass(
            mode, objects, [&]() { return player; },
            [&](std::size_t index, int type) {
                order.push_back(std::to_string(type) + ":" + std::to_string(index));
                if (index == 1) player = {30.0F, 30.0F, 40.0F, 40.0F};
            },
            [&](std::size_t index) {
                order.push_back("2:" + std::to_string(index));
                type2_deaths.push_back(index);
            });
        check(order == std::vector<std::string>{"7:1", "8:2", "5:3", "6:4", "2:5"} &&
                  type2_deaths == std::vector<std::size_t>{5},
              "Cube and Ship scan types 7/8 and portals in order, then test queued type 2 candidates against fresh rects");
    }
    int roll_dispatch_count = 0;
    gd::core::runStandardCollisionPass(
        gd::core::PlayerMode::Roll, {{7, {0.0F, 0.0F, 10.0F, 10.0F}}},
        []() { return gd::core::AxisAlignedRect{0.0F, 0.0F, 10.0F, 10.0F}; },
        [&](std::size_t, int) { ++roll_dispatch_count; },
        [&](std::size_t) { ++roll_dispatch_count; });
    check(roll_dispatch_count == 0,
          "standard collision helper deliberately excludes Ball/Roll routing");

    gd::core::StandardSnapState snap_state{};
    snap_state.previous_object_identity = 1;
    snap_state.player_minus_previous_object_x = 2.0;
    auto snap = gd::core::checkStandardNonFlippedSnap(
        snap_state, 2, {100.0F, 100.0F}, 99.0F,
        gd::core::StandardSnapPoint{220.0F, 130.0F}, false);
    check(snap.coordinate_pattern_matched && snap.nudged && snap.player_x == 100.0F &&
              snap_state.previous_object_identity == 2 &&
              snap_state.player_minus_previous_object_x == 0.0,
          "native (120,+30) prior-object alignment gates a single +1 X nudge and refreshes saved delta");
    snap_state.previous_object_identity = 4;
    snap_state.player_minus_previous_object_x = 3.0;
    snap = gd::core::checkStandardNonFlippedSnap(
        snap_state, 5, {100.0F, 100.0F}, 100.0F,
        gd::core::StandardSnapPoint{250.0F, 70.0F}, false);
    check(snap.coordinate_pattern_matched && snap.nudged && snap.player_x == 101.0F,
          "native (150,-30) alignment uses the same strict one-unit correction");
    snap_state.previous_object_identity = 6;
    snap_state.player_minus_previous_object_x = -3.0;
    snap = gd::core::checkStandardNonFlippedSnap(
        snap_state, 7, {100.0F, 100.0F}, 100.0F,
        gd::core::StandardSnapPoint{190.0F, 160.0F}, false);
    check(snap.coordinate_pattern_matched && snap.nudged && snap.player_x == 99.0F,
          "native (90,+60) alignment can nudge X by exactly -1");
    snap_state.previous_object_identity = 8;
    snap_state.player_minus_previous_object_x = 0.5;
    snap = gd::core::checkStandardNonFlippedSnap(
        snap_state, 9, {100.0F, 100.0F}, 100.0F,
        gd::core::StandardSnapPoint{220.0F, 130.0F}, false);
    check(snap.coordinate_pattern_matched && !snap.nudged && snap.player_x == 100.0F,
          "snap does not correct a desired displacement of at most one unit");
    snap_state.previous_object_identity = 10;
    snap_state.player_minus_previous_object_x = 3.0;
    snap = gd::core::checkStandardNonFlippedSnap(
        snap_state, 11, {100.0F, 100.0F}, 100.0F,
        gd::core::StandardSnapPoint{220.0F, 130.0F}, true);
    check(!snap.coordinate_pattern_matched && !snap.nudged,
          "native previous-object +0x210 exemption gate suppresses snap correction");
    snap_state.previous_object_identity = 12;
    snap = gd::core::checkStandardNonFlippedSnap(
        snap_state, 12, {100.0F, 100.0F}, 100.0F,
        gd::core::StandardSnapPoint{220.0F, 130.0F}, false);
    check(!snap.coordinate_pattern_matched && !snap.nudged,
          "snap correction is skipped when the previous and current objects are identical");
}

void testStandardCubePhysicsAndInput() {
    using namespace gd::core;

    StandardCubeState state{};
    state.y = 25.0;
    check(!state.on_ground && !state.jump_gate,
          "zero-initialized PlayerObject state begins with +0x428 and +0x35e clear");
    check(!pushStandardCubeButton(state, 0) && !state.jump_held,
          "pushButton ignores non-jump PlayerButton values");

    state.input_locked = true;
    check(!pushStandardCubeButton(state, 1) && !state.jump_held,
          "pushButton returns without setting input bytes while locked");
    state.input_locked = false;
    check(pushStandardCubeButton(state, 1) && state.jump_held && state.jump_input_active,
          "ordinary jump press sets the held and related input bytes");
    check(state.vertical_velocity == 0.0 && !state.on_ground,
          "a held press cannot jump until the native +0x35e gate is armed");

    state.byte_0x361 = true;
    state.jump_route_active = true;
    hitStandardCubeGround(state);
    check(state.vertical_velocity == 0.0 && state.on_ground && state.jump_gate &&
              state.byte_0x38c && !state.byte_0x361 && state.jump_route_active &&
              state.rotation_action_requests == 1 && state.streak_deactivation_requests == 1 &&
              state.checkpoint_attempt_requests == 1 && state.particle_reset_requests == 1 &&
              state.ground_particle_state,
          "standard hitGround zeroes +0x370, sets +0x428/+0x35e/+0x38c, preserves +0x35d, clears +0x361, and takes first-contact particle/streak/checkpoint/rotation effects");
    check(updateStandardCube(state, 0.0, 123.25) == CubeUpdateResult::JumpStarted &&
              state.vertical_velocity == kStandardCubeJumpVelocity && !state.on_ground &&
              !state.jump_gate && state.jump_route_active && !state.jump_input_active &&
              state.byte_0x361 && state.last_jump_timestamp == 123.25 && state.jump_count == 1,
          "held input starts a gated Cube jump, stores +11.1800318, clears +0x363/+0x35e/+0x428, sets +0x35d/+0x361, and timestamps +0x388");
    check(updateStandardCube(state, 0.0) == CubeUpdateResult::GravityIntegrated &&
              state.vertical_velocity == kStandardCubeUpwardVelocityLimit,
          "the next normal update applies the strict +8 cap to the +11.1800318 jump impulse even at zero delta");

    StandardCubeState immediate_jump{};
    hitStandardCubeGround(immediate_jump);
    check(pushStandardCubeButton(immediate_jump, 1, 456.5) &&
              immediate_jump.vertical_velocity == kStandardCubeJumpVelocity &&
              !immediate_jump.jump_gate && !immediate_jump.on_ground &&
              immediate_jump.last_jump_timestamp == 456.5 &&
              immediate_jump.rotation_action_requests == 2,
          "pushButton immediately calls updateJump(0), records timestamp, requests Cube rotation, and jump-start clears +0x428");
    hitStandardCubeGround(immediate_jump);
    check(immediate_jump.particle_reset_requests == 2 &&
              !immediate_jump.ground_particle_state && immediate_jump.on_ground,
          "after jump-start clears +0x428, hitGround(false) toggles +0x3cc and resets the particle system again");
    StandardCubeState repeated_ground{};
    hitStandardCubeGround(repeated_ground);
    hitStandardCubeGround(repeated_ground);
    check(repeated_ground.particle_reset_requests == 1 &&
              repeated_ground.ground_particle_state && repeated_ground.on_ground,
          "repeat hitGround while +0x428 remains set skips another particle reset");
    StandardCubeState no_particle{};
    hitStandardCubeGround(no_particle, true);
    check(no_particle.on_ground && no_particle.particle_reset_requests == 0 &&
              no_particle.rotation_action_requests == 1,
          "hitGround(true) suppresses the false-argument particle branch");
    StandardCubeState active_rotation{};
    active_rotation.rotation_tag_zero_active = true;
    hitStandardCubeGround(active_rotation);
    check(active_rotation.rotation_stop_requests == 1 &&
              active_rotation.rotation_action_requests == 0,
          "hitGround stops an existing tag-0 rotation instead of requesting a new rotation action");

    const bool jump_input_before_ignored_release = state.jump_input_active;
    releaseStandardCubeButton(state, 0);
    check(state.jump_held &&
              state.jump_input_active == jump_input_before_ignored_release,
          "releaseButton ignores non-jump PlayerButton values without changing either input byte");
    releaseStandardCubeButton(state, 1);
    check(!state.jump_held && !state.jump_input_active,
          "releaseButton clears both observed jump input bytes");

    const double v0 = state.vertical_velocity;
    const double expected_after_gravity = std::min(
        kStandardCubeUpwardVelocityLimit, v0 - 0.5 * kStandardCubeGravity);
    check(updateStandardCube(state, 0.5) == CubeUpdateResult::GravityIntegrated &&
              std::abs(state.vertical_velocity - expected_after_gravity) < 1e-12 &&
              std::abs(state.y - (25.0 + expected_after_gravity * 0.5)) < 1e-12,
          "standard Cube applies 0.9581990242 gravity, strict [-6.4,+8] caps, then semi-implicit position integration");
    const auto native_plan = makeNativeSubstepPlan(1.0F / 60.0F);
    StandardCubeState scaled_step{};
    const float integrated_native_delta =
        0.9F * native_plan->play_layer_substep_delta;
    updateStandardCube(scaled_step, static_cast<double>(integrated_native_delta));
    check(std::abs(static_cast<double>(integrated_native_delta) - 0.225) < 1e-7 &&
              std::abs(scaled_step.vertical_velocity +
                       kStandardCubeGravity * static_cast<double>(integrated_native_delta)) < 1e-12 &&
              std::abs(scaled_step.y - scaled_step.vertical_velocity *
                       static_cast<double>(integrated_native_delta)) < 1e-12,
          "Cube uses 0.9f*(60*dt/N) with N=4, not desktop seconds integration");
    check(standardCubePlayerIsFalling(kStandardCubeFallingThreshold - 1e-9) &&
              !standardCubePlayerIsFalling(kStandardCubeFallingThreshold) &&
              !standardCubePlayerIsFalling(kStandardCubeFallingThreshold + 1e-9),
          "playerIsFalling uses the strict velocity < 2*(+0x350) threshold from the helper's adddf3 sequence");
    StandardCubeState held_latch{};
    held_latch.jump_held = true;
    held_latch.on_ground = true;
    updateStandardCube(held_latch, 0.0);
    check(!held_latch.on_ground,
          "the common non-start update path clears +0x428 while jump input remains held");

    state.vertical_velocity = -6.0;
    check(updateStandardCube(state, 1.0) == CubeUpdateResult::GravityIntegrated &&
              state.vertical_velocity == kStandardCubeDownwardVelocityLimit,
          "active +0x35d Cube route clamps a result below -6.4 exactly to -6.4");
    state.jump_route_active = true;
    state.vertical_velocity = -6.4;
    updateStandardCube(state, 0.0);
    check(state.vertical_velocity == -6.4,
          "the active-route strict lower clamp leaves velocity exactly -6.4 unchanged");
    state.jump_route_active = true;
    state.vertical_velocity = 8.0;
    updateStandardCube(state, 0.0);
    check(state.vertical_velocity == 8.0,
          "strict Cube upper velocity comparison leaves exactly +8 unchanged");
    state.jump_route_active = true;
    state.vertical_velocity = 100.0;
    updateStandardCube(state, 0.0);
    check(state.vertical_velocity == kStandardCubeUpwardVelocityLimit &&
              state.vertical_velocity != 15.0,
          "active +0x35d route clamps strictly above +8");
    StandardCubeState unrouted_velocity{};
    unrouted_velocity.vertical_velocity = -14.5;
    updateStandardCube(unrouted_velocity, 1.0);
    check(unrouted_velocity.vertical_velocity == kStandardCubeUnroutedDownwardLimit,
          "the +0x35d-clear non-flipped route uses the strict -15 lower clamp");
    unrouted_velocity.vertical_velocity = -15.0;
    updateStandardCube(unrouted_velocity, 0.0);
    check(unrouted_velocity.vertical_velocity == -15.0,
          "the unrouted strict lower clamp leaves velocity exactly -15 unchanged");
    unrouted_velocity.vertical_velocity = 100.0;
    updateStandardCube(unrouted_velocity, 0.0);
    check(unrouted_velocity.vertical_velocity == 100.0,
          "the +0x35d-clear route has no +8 upper clamp");

    StandardCubeState arc_transition{};
    arc_transition.jump_route_active = true;
    arc_transition.vertical_velocity = kStandardCubeFallingThreshold;
    updateStandardCube(arc_transition, 0.0);
    check(arc_transition.jump_route_active && !arc_transition.byte_0x360,
          "the active jump route remains set at the strict playerIsFalling threshold");
    arc_transition.vertical_velocity = kStandardCubeFallingThreshold - 1e-9;
    updateStandardCube(arc_transition, 0.0);
    check(!arc_transition.jump_route_active && arc_transition.byte_0x360 &&
              !arc_transition.on_ground,
          "once velocity is strictly below 2*gravity, +0x35d clears, +0x360 sets, and +0x428 clears");
    state.ring_contact_pending = true;
    state.jump_gate = true;
    state.vertical_velocity = 0.0;
    check(pushStandardCubeButton(state, 1) && state.jump_held &&
              state.vertical_velocity == 0.0 && state.jump_gate &&
              updateStandardCube(state, 0.0) == CubeUpdateResult::JumpStarted &&
              state.vertical_velocity == kStandardCubeJumpVelocity,
          "+0x44c diverts the immediate pushButton call to ringJump, but updateJump's held/+0x35e branch does not consult +0x44c");
    state.ring_contact_pending = false;

    StandardCubeState buffered{};
    buffered.y = kStandardCubeFloorY;
    pushStandardCubeButton(buffered, 1, 777.0);  // airborne press is buffered in +0x35f/+0x363
    check(updateStandardCube(buffered, integrated_native_delta) ==
                  CubeUpdateResult::GravityIntegrated && !buffered.jump_gate &&
              buffered.jump_held && buffered.jump_input_active &&
              buffered.vertical_velocity < 0.0,
          "held airborne input remains buffered without launching while +0x35e is clear");
    check(applyStandardCubeOuterBoundary(buffered, false, false) ==
                  CubeOuterBoundaryResult::GroundedAtFloor && buffered.y == 105.0 &&
              buffered.on_ground && buffered.jump_gate && buffered.byte_0x38c,
          "strict native Y<105 floor path snaps to 105 and applies hitGround(false) stores");
    const double y_before_buffered_hop = buffered.y;
    check(updateStandardCube(buffered, integrated_native_delta, 778.0) ==
                  CubeUpdateResult::JumpStarted && buffered.vertical_velocity ==
                  kStandardCubeJumpVelocity && buffered.y > y_before_buffered_hop,
          "held input auto-rejumps on the next update after outer-floor hitGround arms +0x35e");

    StandardCubeState released_buffer{};
    released_buffer.y = 104.9;
    pushStandardCubeButton(released_buffer, 1);
    releaseStandardCubeButton(released_buffer, 1);
    check(applyStandardCubeOuterBoundary(released_buffer, false, false) ==
                  CubeOuterBoundaryResult::GroundedAtFloor &&
              updateStandardCube(released_buffer, 0.0) ==
                  CubeUpdateResult::GravityIntegrated &&
              released_buffer.vertical_velocity == 0.0 && released_buffer.on_ground,
          "release clears the held buffer so a later floor gate does not produce an automatic hop");

    StandardCubeState exact_floor{};
    exact_floor.y = kStandardCubeFloorY;
    check(applyStandardCubeOuterBoundary(exact_floor, false, false) ==
                  CubeOuterBoundaryResult::NoContact,
          "floor comparison is strict: Y exactly 105 does not call hitGround");
    exact_floor.y = 104.9;
    check(applyStandardCubeOuterBoundary(exact_floor, true, false) ==
                  CubeOuterBoundaryResult::NoContact && exact_floor.y == 104.9,
          "non-null +0x2a8 getObjectParent bypasses the low-floor correction");
    check(applyStandardCubeOuterBoundary(exact_floor, false, true) ==
                  CubeOuterBoundaryResult::DestroyPlayer,
          "+0x2b0 getFlyMode true takes the low-floor death path");
    exact_floor.y = kStandardCubeCeilingY;
    check(applyStandardCubeOuterBoundary(exact_floor, false, false) ==
                  CubeOuterBoundaryResult::NoContact,
          "upper bound is strict at Y=1590");
    exact_floor.y += 0.01;
    check(applyStandardCubeOuterBoundary(exact_floor, false, false) ==
                  CubeOuterBoundaryResult::DestroyPlayer,
          "outer upper-bound branch destroys only when Y>1590");

    state.alive = false;
    check(updateStandardCube(state, 0.25) == CubeUpdateResult::Skipped,
          "dead-player updates are skipped");
    state.alive = true;
    state.input_locked = true;
    check(updateStandardCube(state, 0.25) == CubeUpdateResult::Skipped,
          "locked-player updates are skipped");
    state.input_locked = false;
    state.update_guard_byte = true;
    check(updateStandardCube(state, 0.25) == CubeUpdateResult::Skipped,
          "PlayerObject::update returns immediately when byte +0x3e3 is set");
    state.update_guard_byte = false;
    check(updateStandardCube(state, -0.1) == CubeUpdateResult::Skipped &&
              updateStandardCube(state, std::numeric_limits<double>::quiet_NaN()) ==
                  CubeUpdateResult::Skipped,
          "negative and non-finite native deltas are rejected without mutating through an update");

    check(nudgeStandardCubeSnapX(10.0, 10.0) == 10.0 &&
              nudgeStandardCubeSnapX(10.0, 11.0) == 10.0 &&
              nudgeStandardCubeSnapX(10.0, 9.5) == 10.0,
          "snap correction leaves aligned positions and gaps of at most one unit unchanged");
    check(nudgeStandardCubeSnapX(10.0, 13.0) == 11.0 &&
              nudgeStandardCubeSnapX(10.0, 7.0) == 9.0,
          "snap correction nudges exactly one unit toward a target when the gap exceeds one");
    check(nudgeStandardCubeSnapX(10.0, std::numeric_limits<double>::infinity()) == 10.0,
          "snap coordinate helper ignores non-finite coordinates");
}

void testStandardShipPhysicsBoundsAndRotation() {
    using namespace gd::core;

    StandardShipState input{};
    input.input_locked = true;
    check(!pushStandardShipButton(input, 1) && !input.thrust_held,
          "locked Ship input is ignored");
    input.input_locked = false;
    check(!pushStandardShipButton(input, 0) && pushStandardShipButton(input, 1) &&
              input.thrust_held && input.input_active,
          "Ship jump-button press records held and related input bytes without an immediate impulse");
    releaseStandardShipButton(input, 0);
    check(input.thrust_held && input.input_active,
          "Ship release ignores non-jump button enums");
    releaseStandardShipButton(input, 1);
    check(!input.thrust_held && !input.input_active,
          "Ship jump-button release clears both input bytes");

    StandardShipState unheld_falling{};
    unheld_falling.y = 10.0;
    check(standardShipPlayerIsFalling(0.0) &&
              !standardShipPlayerIsFalling(kStandardShipGravity),
          "Ship falling predicate is the strict velocity-below-gravity comparison");
    check(updateStandardShip(unheld_falling, 1.0) == ShipUpdateResult::Integrated &&
              std::abs(unheld_falling.vertical_velocity -
                       (-kStandardShipGravity * 0.8 * 0.4)) < 1e-12 &&
              std::abs(unheld_falling.y - (10.0 + unheld_falling.vertical_velocity)) < 1e-12,
          "unheld falling Ship uses the 0.8-by-0.4 descent coefficient then integrates position");

    StandardShipState held_falling{};
    held_falling.thrust_held = true;
    held_falling.on_ground = true;
    updateStandardShip(held_falling, 1.0);
    check(std::abs(held_falling.vertical_velocity - kStandardShipGravity * 0.5) < 1e-12 &&
              held_falling.y > 0.0 && !held_falling.on_ground,
          "held Ship while falling applies the 0.5 thrust coefficient and clears on-ground");

    StandardShipState unheld_rising{};
    unheld_rising.vertical_velocity = 2.0;
    updateStandardShip(unheld_rising, 1.0);
    check(std::abs(unheld_rising.vertical_velocity -
                   (2.0 - kStandardShipGravity * 1.2 * 0.4)) < 1e-12,
          "unheld Ship above the falling threshold uses the 1.2-by-0.4 coefficient");

    StandardShipState held_rising{};
    held_rising.vertical_velocity = 2.0;
    held_rising.thrust_held = true;
    updateStandardShip(held_rising, 1.0);
    check(std::abs(held_rising.vertical_velocity -
                   (2.0 + kStandardShipGravity * 0.4)) < 1e-12,
          "held Ship above the falling threshold uses the 0.4 thrust coefficient");

    StandardShipState lower_clamp{};
    lower_clamp.vertical_velocity = -6.2;
    updateStandardShip(lower_clamp, 1.0);
    check(lower_clamp.vertical_velocity == kStandardShipMinimumVelocity,
          "Ship velocity below -6.4 is strictly clamped to the native lower bound");
    StandardShipState upper_clamp{};
    upper_clamp.vertical_velocity = 7.8;
    upper_clamp.thrust_held = true;
    updateStandardShip(upper_clamp, 1.0);
    check(upper_clamp.vertical_velocity == kStandardShipMaximumVelocity,
          "Ship velocity above 8.0 is strictly clamped to the native upper bound");
    StandardShipState exact_clamp_edges{};
    exact_clamp_edges.vertical_velocity = kStandardShipMinimumVelocity;
    updateStandardShip(exact_clamp_edges, 0.0);
    check(exact_clamp_edges.vertical_velocity == kStandardShipMinimumVelocity,
          "Ship clamp leaves velocity exactly -6.4 unchanged");
    exact_clamp_edges.vertical_velocity = kStandardShipMaximumVelocity;
    exact_clamp_edges.thrust_held = true;
    updateStandardShip(exact_clamp_edges, 0.0);
    check(exact_clamp_edges.vertical_velocity == kStandardShipMaximumVelocity,
          "Ship clamp leaves velocity exactly +8.0 unchanged");

    StandardShipState transition{};
    transition.vertical_velocity = 4.0;
    transition.on_ground = true;
    applyStandardShipModeTransition(transition);
    check(transition.vertical_velocity == 2.0 && !transition.on_ground,
          "toggleFlyMode transition halves vertical velocity and clears on-ground");

    const auto baseline_bounds = standardShipBoundsForPortalY(200.0F);
    const auto capped_bounds = standardShipBoundsForPortalY(250.0F);
    const auto negative_bounds = standardShipBoundsForPortalY(100.0F);
    check(baseline_bounds && baseline_bounds->lower == 30.0F &&
              baseline_bounds->upper == 330.0F,
          "portal bound formula stores B and B+300");
    check(capped_bounds && capped_bounds->lower == 90.0F && capped_bounds->upper == 390.0F,
          "portal lower bound is upper-clamped to 90");
    check(negative_bounds && negative_bounds->lower == -60.0F &&
              negative_bounds->upper == 240.0F,
          "portal bound calculation has no lower clamp");
    check(!standardShipBoundsForPortalY(std::numeric_limits<float>::infinity()),
          "non-finite portal Y is rejected");

    StandardShipState boundary{};
    boundary.y = 315.0;
    boundary.vertical_velocity = 2.0;
    check(!applyStandardShipBounds(boundary, *baseline_bounds, true) &&
              boundary.y == 315.0 && boundary.vertical_velocity == 2.0,
          "Ship upper margin comparison is strict at upper minus 15");
    boundary.y = 315.01;
    const auto upper_contact = applyStandardShipBounds(boundary, *baseline_bounds, true);
    check(upper_contact && upper_contact->side == ShipBoundSide::Upper &&
              upper_contact->snapped_y == 315.0F && !upper_contact->hit_ground_argument &&
              boundary.y == 315.0 && boundary.vertical_velocity == 0.0 && boundary.on_ground,
          "upper Ship contact snaps to upper minus 15 and calls hitGround(false)");
    boundary.y = 45.0;
    boundary.vertical_velocity = -2.0;
    check(!applyStandardShipBounds(boundary, *baseline_bounds, true) && boundary.y == 45.0,
          "Ship lower margin comparison is strict at lower plus 15");
    boundary.y = 44.99;
    const auto lower_contact = applyStandardShipBounds(boundary, *baseline_bounds, true);
    check(lower_contact && lower_contact->side == ShipBoundSide::Lower &&
              lower_contact->snapped_y == 45.0F && lower_contact->hit_ground_argument &&
              boundary.vertical_velocity == 0.0 && boundary.on_ground,
          "lower Ship contact snaps to lower plus 15 and calls hitGround(true)");
    boundary.y = 500.0;
    check(!applyStandardShipBounds(boundary, *baseline_bounds, false) && boundary.y == 500.0,
          "Ship dynamic bounds do nothing while the native mode gate is closed");

    float rotation = 90.0F;
    check(!updateStandardShipRotation(1.0F, 0.0F, 0.0F, 0.0F, 1.0F, rotation) &&
              rotation == 90.0F,
          "Ship rotation does not update below the squared-displacement threshold");
    check(updateStandardShipRotation(1.0F, 0.5F, 0.0F, 0.0F, 1.0F, rotation) &&
              std::abs(rotation - 80.485F) < 0.03F,
          "Ship rotation follows the Slerp2D target with the dt-times-0.15 weight");
    float capped_rotation = 45.0F;
    check(updateStandardShipRotation(1.0F, 0.5F, 0.0F, 0.0F, 20.0F, capped_rotation) &&
              std::abs(capped_rotation - std::atan2(0.5F, 1.0F) * 57.29578F) < 0.01F,
          "Ship rotation caps interpolation weight at one");
    float unchanged_rotation = 45.0F;
    check(updateStandardShipRotation(0.0F, 2.0F, 0.0F, 0.0F, 0.0F, unchanged_rotation) &&
              unchanged_rotation == 45.0F,
          "Ship rotation accepts a movement sample but zero delta yields zero interpolation");
}

void testUpdateJumpBranchBound() {
    const double lower = static_cast<double>(-6.4F);
    check(gd::core::updateJumpFlyGravityClearBranchBound(-9.0) == lower,
          "updateJump fly/gravity-clear branch stores its promoted -6.4f lower bound");
    check(gd::core::updateJumpFlyGravityClearBranchBound(lower) == lower &&
              gd::core::updateJumpFlyGravityClearBranchBound(8.0) == 8.0,
          "strict updateJump bound branches leave exact threshold values unchanged");
    check(gd::core::updateJumpFlyGravityClearBranchBound(10.0) == 8.0,
          "updateJump fly/gravity-clear branch stores its 8.0 upper bound");
    check(gd::core::updateJumpFlyGravityClearBranchBound(1.25) == 1.25,
          "updateJump branch bound leaves an in-range computed value unchanged");
}

void testNativeBaseHorizontalProgressRate() {
    constexpr double native_rate = gd::core::nativeBaseHorizontalProgressRate();
    check(std::abs(native_rate - 311.5801019668579) < 1e-12,
          "Stereo Madness base horizontal progress rate is 5.7700018882751465 times the native 54x dt factor");
    check(std::abs(static_cast<double>(static_cast<float>(native_rate)) - native_rate) < 1e-5,
          "desktop float scroll rate preserves the native baseline within float precision");

    const double base = gd::core::kNativeInitialHorizontalVelocity;
    check(gd::core::nativeSpeedUp(base) - base == gd::core::kNativeHorizontalSpeedAdjustment &&
              base - gd::core::nativeSpeedDown(base) ==
                  gd::core::kNativeHorizontalSpeedAdjustment &&
              std::abs(gd::core::nativeSpeedDown(gd::core::nativeSpeedUp(base)) - base) < 1e-15,
          "PlayerObject speedUp/speedDown adjust double +0x340 by promoted 0.0005f and reverse exactly");
}

void testNativePlayLayerGateTransitions() {
    gd::core::NativePlayLayerGates gates{};
    check(gd::core::nativeSubstepGateOpen(gates) && gd::core::nativePauseGateOpen(gates),
          "fresh/reset PlayLayer state opens independent death-stop and completion gates");
    check(!gd::core::nativeDestroyPlayer(gates, true) &&
              gd::core::nativeSubstepGateOpen(gates),
          "destroyPlayer returns without setting +0x1c0 when PlayerObject is locked");
    check(gd::core::nativeDestroyPlayer(gates, false) &&
              !gd::core::nativeSubstepGateOpen(gates) &&
              !gd::core::nativeDestroyPlayer(gates, false),
          "unlocked destroyPlayer closes +0x1c0 once and a duplicate death call is gated");
    check(gd::core::nativePauseGateOpen(gates),
          "death-stop +0x1c0 does not alias the completion/pause gate +0x1ec");
    check(!gd::core::nativePostSubstepPositionOffset(true, 0.25F, 0.0F) &&
              !gd::core::nativePostSubstepPositionOffset(false, 0.0F, 0.0F) &&
              !gd::core::nativePostSubstepPositionOffset(false, 1.0F, 0.0F) &&
              gd::core::nativePostSubstepPositionOffset(false, 0.25F, 0.0F) == 37.5F &&
              gd::core::nativePostSubstepPositionOffset(false, 0.25F, -1.0F) == 112.5F,
          "PlayLayer final optional setPosition obeys unlocked/interior-weight gates and -1 side selector");

    gd::core::resetNativePlayLayerGates(gates);
    gd::core::nativeLevelComplete(gates);
    check(gd::core::nativeSubstepGateOpen(gates) &&
              !gd::core::nativePauseGateOpen(gates),
          "levelComplete sets +0x1ec without closing the +0x1c0 substep stop gate");

    float audio_elapsed = 0.0F;
    std::vector<float> audio_steps;
    check(!gd::core::runNativeAudioStep(
              1.0F / 60.0F, gates, audio_elapsed,
              [&](float dt) { audio_steps.push_back(dt); }) &&
              audio_elapsed == 0.0F && audio_steps.empty(),
          "completion byte suppresses both audio accumulator and post-loop audioStep call");
    gd::core::resetNativePlayLayerGates(gates);
    gd::core::nativeDestroyPlayer(gates, false);
    check(gd::core::runNativeAudioStep(
              1.0F / 60.0F, gates, audio_elapsed,
              [&](float dt) { audio_steps.push_back(dt); }) &&
              audio_steps == std::vector<float>{1.0F / 60.0F} &&
              std::abs(audio_elapsed - 1.0F / 60.0F) < 1e-8F,
          "death-stop does not suppress the distinct +0x1ec audio tail; it accumulates and passes raw scheduler dt");
    gd::core::resetNativePlayLayerGates(gates);
    check(gd::core::nativeSubstepGateOpen(gates) &&
              gd::core::nativePauseGateOpen(gates),
          "resetLevel clears both PlayLayer gates for retry/practice reset routes");
}

void testNativeSubstepPlanAndOrdering() {
    using gd::core::makeNativeSubstepPlan;
    const auto zero_dt = makeNativeSubstepPlan(0.0F);
    const auto sixty_hz = makeNativeSubstepPlan(1.0F / 60.0F);
    const auto high_fps = makeNativeSubstepPlan(1.0F / 240.0F);
    const auto rounded_tie = makeNativeSubstepPlan(0.01875F);
    const auto low_fps = makeNativeSubstepPlan(1.0F / 30.0F);
    const auto dropped_frame = makeNativeSubstepPlan(0.05F);
    const auto negative_dt = makeNativeSubstepPlan(-0.01F);
    const auto nan_dt = makeNativeSubstepPlan(std::numeric_limits<float>::quiet_NaN());
    const auto positive_inf = makeNativeSubstepPlan(std::numeric_limits<float>::infinity());
    const auto negative_inf = makeNativeSubstepPlan(-std::numeric_limits<float>::infinity());
    const auto huge_dt = makeNativeSubstepPlan(std::numeric_limits<float>::max());
    const float two_to_31 = 0x1.0p31F;
    const float next_after_two_to_31 = std::nextafter(
        two_to_31, std::numeric_limits<float>::infinity());
    const float two_to_32 = 0x1.0p32F;

    check(zero_dt && zero_dt->count == 4 && zero_dt->play_layer_substep_delta == 0.0F &&
              zero_dt->player_integrated_delta == 0.0F,
          "native loop executes four zero-delta iterations for dt=0");
    check(sixty_hz && sixty_hz->scaled_delta == 1.0F && sixty_hz->count == 4 &&
              std::abs(sixty_hz->play_layer_substep_delta - 0.25F) < 1e-6F &&
              std::abs(sixty_hz->player_integrated_delta - 0.225F) < 1e-6F &&
              std::abs(sixty_hz->scheduler_seconds_per_step - 1.0F / 240.0F) < 1e-8F,
          "60 Hz dt scales to 1.0, then uses four 0.25 native steps and 0.225 player-integrated steps");
    check(high_fps && high_fps->count == 4 && high_fps->scaled_delta == 0.25F &&
              high_fps->play_layer_substep_delta == 0.0625F &&
              std::abs(high_fps->player_integrated_delta - 0.05625F) < 1e-7F,
          "240 Hz dt still selects the native minimum of four substeps");
    check(rounded_tie && rounded_tie->count == 5,
          "roundf 4.5 tie rounds away from zero before the N selection");
    check(low_fps && low_fps->count == 8 &&
              std::abs(low_fps->play_layer_substep_delta - 0.25F) < 1e-6F,
          "30 Hz frame selects eight equal native substeps");
    check(dropped_frame && dropped_frame->count == 12 &&
              dropped_frame->scaled_delta == 3.0F &&
              dropped_frame->play_layer_substep_delta == 0.25F &&
              dropped_frame->player_integrated_delta == 0.225F,
          "0.05-second frame selects twelve steps and propagates exact 0.9-scaled delta");
    check(negative_dt && negative_dt->count == 4 && negative_dt->scaled_delta < 0.0F &&
              negative_dt->play_layer_substep_delta < 0.0F &&
              negative_dt->player_integrated_delta < 0.0F,
          "native ordered compare retains four substeps and negative deltas rather than rejecting dt<0");
    check(nan_dt && nan_dt->count == 4 && std::isnan(nan_dt->scaled_delta) &&
              std::isnan(nan_dt->play_layer_substep_delta) &&
              std::isnan(nan_dt->player_integrated_delta),
          "NaN fails the native ordered greater-than branch, selects N=4, and propagates through divisions");
    check(positive_inf && positive_inf->count == std::numeric_limits<std::int32_t>::max() &&
              std::isinf(positive_inf->scaled_delta) &&
              std::isinf(positive_inf->play_layer_substep_delta),
          "positive infinity follows the in-binary __fixsfsi INT_MAX special case");
    check(huge_dt && huge_dt->count == std::numeric_limits<std::int32_t>::max() &&
              std::isinf(huge_dt->scaled_delta),
          "huge finite dt overflows the native float multiply; resulting +infinity converts via ARM helper");
    check(gd::core::armFixsfsi(two_to_31) == std::numeric_limits<std::int32_t>::min() &&
              gd::core::armFixsfsi(next_after_two_to_31) ==
                  std::numeric_limits<std::int32_t>::min() + 256 &&
              gd::core::armFixsfsi(two_to_32) == 0,
          "ARM __fixsfsi exponent-31 finite conversion wraps signed bits, while exponent 32 returns zero");
    check(gd::core::armFixsfsi(std::numeric_limits<float>::infinity()) ==
              std::numeric_limits<std::int32_t>::max() &&
              gd::core::armFixsfsi(-std::numeric_limits<float>::infinity()) ==
              std::numeric_limits<std::int32_t>::min() &&
              gd::core::armFixsfsi(std::numeric_limits<float>::quiet_NaN()) == 0,
          "ARM __fixsfsi maps infinities by sign and NaNs to zero; NaN count is bypassed by PlayLayer's compare");
    check(negative_inf && negative_inf->count == 4 &&
              std::isinf(negative_inf->play_layer_substep_delta) &&
              std::signbit(negative_inf->play_layer_substep_delta),
          "negative infinity fails the ordered N>4 comparison and remains a four-step negative delta");

    std::vector<int> order;
    int gate_calls = 0;
    float native_sum = 0.0F;
    float integrated_sum = 0.0F;
    float seconds_sum = 0.0F;
    const auto completed = gd::core::runNativeSubsteps(
        *sixty_hz,
        [&](float native_delta, float integrated_delta, float seconds_delta) {
            order.push_back(1);
            check(std::abs(integrated_delta - 0.9F * native_delta) < 1e-7F,
                  "PlayerObject's 0.9f delta is applied separately inside each native update");
            native_sum += native_delta;
            integrated_sum += integrated_delta;
            seconds_sum += seconds_delta;
        },
        [&](float native_delta) {
            order.push_back(2);
            check(std::abs(native_delta - sixty_hz->play_layer_substep_delta) < 1e-7F,
                  "checkCollisions receives the same native step_dt as PlayerObject::update");
        },
        [&]() { ++gate_calls; return true; });
    check(completed == 4 && order == std::vector<int>({1, 2, 1, 2, 1, 2, 1, 2}) &&
              gate_calls == 5,
          "each pair orders PlayerObject::update before checkCollisions, with pre/post gate checks");
    check(std::abs(native_sum - sixty_hz->scaled_delta) < 1e-6F &&
              std::abs(integrated_sum - 0.9F * sixty_hz->scaled_delta) < 1e-6F &&
              std::abs(seconds_sum - sixty_hz->scheduler_delta) < 1e-8F,
          "native delta, 0.9 player delta, and desktop scheduler-seconds sum independently");

    order.clear();
    int collision_count = 0;
    constexpr int stop_after_collision = 3;
    const auto gated_completed = gd::core::runNativeSubsteps(
        *sixty_hz,
        [&](float, float, float) { order.push_back(1); },
        [&](float) { order.push_back(2); ++collision_count; },
        [&]() { return collision_count < stop_after_collision; });
    check(gated_completed == stop_after_collision && collision_count == stop_after_collision &&
              order == std::vector<int>({1, 2, 1, 2, 1, 2}),
          "a death/stop set during collision k breaks only after that PlayerObject/collision pair");
    order.clear();
    check(gd::core::runNativeSubsteps(
              *sixty_hz,
              [&](float, float, float) { order.push_back(1); },
              [&](float) { order.push_back(2); },
              []() { return false; }) == 0 && order.empty(),
          "a closed +0x1c0-equivalent death gate skips all substep callbacks");

    int dead_player_updates = 0;
    int dead_player_collisions = 0;
    check(gd::core::runNativeSubsteps(
              *sixty_hz,
              [&](float, float, float) { ++dead_player_updates; },
              [&](float) { ++dead_player_collisions; },
              []() { return false; }) == 0 &&
              dead_player_updates == 0 && dead_player_collisions == 0,
          "closed PlayLayer death gate prevents both PlayerObject and collision calls");

    const bool player_dead = true;
    int dead_player_update_calls = 0;
    int dead_player_inner_updates = 0;
    int dead_state_collisions = 0;
    check(gd::core::runNativeSubsteps(
              *sixty_hz,
              [&](float, float, float) {
                  ++dead_player_update_calls;
                  if (!player_dead) ++dead_player_inner_updates;
              },
              [&](float) { ++dead_state_collisions; },
              []() { return true; }) == 4 &&
              dead_player_update_calls == 4 && dead_player_inner_updates == 0 &&
              dead_state_collisions == 4,
          "PlayerObject dead-byte early return is inside its virtual call; PlayLayer still makes the following collision call while +0x1c0 is open");

    const bool player_locked = true;
    int locked_player_update_calls = 0;
    int locked_collisions = 0;
    check(gd::core::runNativeSubsteps(
              *sixty_hz,
              [&](float, float, float) {
                  (void)player_locked;  // Internal locked-state behavior is not modeled here.
                  ++locked_player_update_calls;
              },
              [&](float) { ++locked_collisions; },
              []() { return true; }) == 4 &&
              locked_player_update_calls == 4 && locked_collisions == 4,
          "a PlayerObject locked-state branch does not close PlayLayer's separate gate or skip the following collision call");
}

void testNativePlayLayerFrameCadence() {
    using namespace gd::core;
    const auto plan = makeNativeSubstepPlan(1.0F / 60.0F);
    NativePlayLayerGates gates{};
    float audio_elapsed = 0.0F;
    std::vector<std::string> phases;
    int collisions = 0;
    NativePlayLayerFrameHooks hooks{};
    hooks.player_locked = [&]() { phases.push_back("locked?"); return false; };
    hooks.restore_saved_player_position = [&]() { phases.push_back("restore"); };
    hooks.clear_touched_ring = [&]() { phases.push_back("clear-ring"); };
    hooks.set_state_objects_inactive = [&]() { phases.push_back("state-pre"); };
    hooks.update_active_objects = [&](float dt) {
        phases.push_back("active");
        check(dt == plan->scaled_delta, "active GameObjects receive 60*dt before the player substep loop");
    };
    hooks.capture_last_player_position = [&]() { phases.push_back("capture-last-position"); };
    hooks.player_update_entered = [&]() { phases.push_back("player-virtual-call"); };
    hooks.player_dead = [&]() { return false; };
    hooks.update_player_body = [&](float step, float integrated, float) {
        phases.push_back("player");
        check(std::abs(integrated - 0.9F * step) < 1e-7F,
              "full PlayLayer cadence passes PlayerObject its inner 0.9-scaled delta");
    };
    hooks.check_collisions = [&](float step) {
        phases.push_back("collision");
        check(step == plan->play_layer_substep_delta,
              "full PlayLayer cadence passes the same substep delta to collision");
        if (++collisions == 2) {
            nativeDestroyPlayer(gates, false);
            nativeLevelComplete(gates);
        }
    };
    hooks.player_is_flying = [&]() { phases.push_back("fly?"); return true; };
    hooks.update_ship_rotation = [&](float dt) {
        phases.push_back("ship-rotation");
        check(dt == plan->scaled_delta, "Ship rotation receives full 60*dt after substeps");
    };
    hooks.update_game_object_state = [&]() { phases.push_back("state-post"); };
    hooks.apply_position_tail = [&]() { phases.push_back("position-tail?"); return true; };
    hooks.update_camera = [&](float dt) {
        phases.push_back("camera");
        check(dt == plan->scaled_delta, "camera update receives full 60*dt after object state/Ship rotation");
    };
    hooks.update_visibility = [&]() { phases.push_back("visibility"); };
    hooks.check_spawn_objects = [&]() { phases.push_back("spawn"); };
    hooks.audio_step = [&](float) { phases.push_back("audio"); };
    hooks.set_player_position_tail = [&]() { phases.push_back("set-position-tail"); };

    runNativePlayLayerFrame(*plan, gates, audio_elapsed, hooks);
    const std::vector<std::string> expected{
        "locked?", "restore", "clear-ring", "state-pre", "active", "capture-last-position",
        "player-virtual-call", "player", "collision", "player-virtual-call", "player", "collision", "fly?", "ship-rotation", "state-post",
        "position-tail?", "set-position-tail", "camera", "visibility", "spawn"};
    check(phases == expected && collisions == 2 && audio_elapsed == 0.0F &&
              gates.death_stop && gates.completion_started,
          "death/completion during collision stop only the next pair, then preserve fixed post-loop ordering; completion skips audio tail");

    resetNativePlayLayerGates(gates);
    phases.clear();
    collisions = 10;  // Avoid replaying the first-run death/completion injection.
    hooks.player_locked = [&]() { phases.push_back("locked?"); return true; };
    hooks.player_dead = [&]() { return true; };
    hooks.player_is_flying = [&]() { phases.push_back("fly?"); return false; };
    hooks.apply_position_tail = [&]() { phases.push_back("position-tail?"); return false; };
    hooks.audio_step = [&](float dt) {
        phases.push_back("audio");
        check(dt == plan->scheduler_delta, "AudioEffectsLayer receives unscaled scheduler dt");
    };
    runNativePlayLayerFrame(*plan, gates, audio_elapsed, hooks);
    check(phases.front() == "locked?" && phases[1] == "clear-ring" &&
              std::find(phases.begin(), phases.end(), "restore") == phases.end() &&
              std::count(phases.begin(), phases.end(), "player-virtual-call") == 4 &&
              std::find(phases.begin(), phases.end(), "player") == phases.end() &&
              std::find(phases.begin(), phases.end(), "collision") != phases.end() &&
              std::find(phases.begin(), phases.end(), "state-post") != phases.end() &&
              std::find(phases.begin(), phases.end(), "ship-rotation") == phases.end() &&
              phases[phases.size() - 3] == "visibility" &&
              phases[phases.size() - 2] == "spawn" &&
              phases.back() == "audio" && std::abs(audio_elapsed - plan->scheduler_delta) < 1e-8F,
          "locked pre-loop path, conditional Ship rotation followed by state-object updates, and completion-open audio tail follow native cadence");
}

void testProvisionalRunProgress() {
    gd::core::RunProgress progress{};
    gd::core::beginAttempt(progress);
    check(progress.attempts == 1 && progress.estimated_percent == 0 && progress.alive &&
              !progress.completed,
          "first run attempt starts at one with zero estimated progress and incomplete state");
    gd::core::updateEstimatedProgress(progress, 24.0F, 100.0F);
    check(progress.estimated_percent == 24, "distance progress uses the documented provisional integer estimate");
    gd::core::markAttemptDead(progress);
    gd::core::updateEstimatedProgress(progress, 80.0F, 100.0F);
    check(!progress.alive && progress.estimated_percent == 24,
          "death freezes the last estimate until a new attempt begins");
    gd::core::beginAttempt(progress);
    check(progress.attempts == 2 && progress.estimated_percent == 0 && progress.alive &&
              !progress.completed,
          "retry increments attempts and resets alive/progress/completion state");
    gd::core::updateEstimatedProgress(progress, 150.0F, 100.0F);
    check(progress.estimated_percent == 100, "distance estimate clamps at the level extent");
    gd::core::updateEstimatedProgress(progress, 100.0F, 0.0F);
    check(progress.estimated_percent == 100, "invalid level extent leaves progress unchanged");
    gd::core::markAttemptCompleted(progress);
    check(progress.completed && !progress.alive,
          "explicit completion signal sets completion state without conflating it with distance estimates");
    gd::core::markAttemptDead(progress);
    gd::core::updateEstimatedProgress(progress, 10.0F, 100.0F);
    check(progress.completed && progress.estimated_percent == 100,
          "completed state is terminal against later death/progress updates");
    gd::core::beginAttempt(progress);
    check(progress.alive && !progress.completed && progress.estimated_percent == 0,
          "new retry clears completion state");
}

void testCheckpointLoadDecision() {
    check(!gd::core::checkpointIndexToLoad(0),
          "loadLastCheckpoint takes its empty-list early return when no checkpoint is stored");
    check(gd::core::checkpointIndexToLoad(1) == 0,
          "loadLastCheckpoint selects the sole stored checkpoint");
    check(gd::core::checkpointIndexToLoad(3) == 2,
          "loadLastCheckpoint selects the final stored checkpoint without modeling its payload");
}

void testMobileStubs() {
    check(!gd::platform::MobileStubs::isSignedInGooglePlay(), "Google Play sign-in is disabled");
    check(!gd::platform::MobileStubs::isNetworkAvailable(), "network service is offline");
    check(!gd::platform::MobileStubs::hasCachedInterstitial(), "no ad is cached");
    check(!gd::platform::MobileStubs::purchaseItem("demo"), "desktop never starts billing");
    check(!gd::platform::MobileStubs::restorePurchases(), "desktop never restores mobile purchases");
    check(!gd::platform::MobileStubs::loadAndDecryptFileToString("save", "key"), "encrypted Android saves fail closed");
    check(!gd::platform::MobileStubs::saveAndEncryptStringToFile("data", "save", "key"), "encrypted Android save writes fail closed");
    check(gd::platform::MobileStubs::shouldResumeSound(), "desktop focus-resume policy permits sound");
}

}  // namespace

int main() {
    testLevelParser();
    testProvisionalPhysics();
    testStandardCollisionGeometryAndRouting();
    testStandardCubePhysicsAndInput();
    testUpdateJumpBranchBound();
    testNativeBaseHorizontalProgressRate();
    testNativePlayLayerGateTransitions();
    testNativeSubstepPlanAndOrdering();
    testNativePlayLayerFrameCadence();
    testProvisionalRunProgress();
    testCheckpointLoadDecision();
    testMobileStubs();
    if (failures != 0) {
        std::cerr << failures << " test(s) failed\n";
        return 1;
    }
    std::cout << "All host core tests passed\n";
    return 0;
}
