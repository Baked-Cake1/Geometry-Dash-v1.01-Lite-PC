#include "core/checkpoint_routes.h"
#include "core/level_catalog.h"
#include "core/level_data.h"
#include "core/player_physics.h"
#include "core/run_progress.h"
#include "platform/mobile_stubs.h"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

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

    check(gd::core::builtInLevels().size() == 10 &&
              gd::core::builtInLevel(1)->title == std::string_view("Stereo Madness") &&
              std::string_view(gd::core::builtInLevel(10)->object_data_filename) ==
                  "embedded_levels/level_10_xstep.txt",
          "branch-traced built-in catalog maps all ten embedded level slots and filenames");
    check(!gd::core::builtInLevel(0) && !gd::core::builtInLevel(11),
          "built-in catalog rejects level numbers outside the recovered 1..10 range");
    const auto level_ten = gd::core::builtInLevel(10);
    check(level_ten && level_ten->audio_track == 9 &&
              std::string_view(level_ten->audio_filename) == "xStep.mp3" &&
              gd::core::builtInAudioFilename(0) == "StereoMadness.mp3" &&
              gd::core::builtInAudioFilename(9) == "xStep.mp3" &&
              !gd::core::builtInAudioFilename(10),
          "disassembled level/audio catalog exposes filenames for native audio indices 0 through 9");
    const auto preferred_audio = gd::core::selectAudioTrack("StereoMadness.mp3", true, true);
    const auto fallback_audio = gd::core::selectAudioTrack("BackOnTrack.mp3", false, true);
    const auto silent_audio = gd::core::selectAudioTrack("BackOnTrack.mp3", false, false);
    check(preferred_audio.status == gd::core::AudioSelectionStatus::RequestedTrack &&
              preferred_audio.filename == "StereoMadness.mp3",
          "audio selection prefers an available level track");
    check(fallback_audio.status == gd::core::AudioSelectionStatus::MenuLoopFallback &&
              fallback_audio.filename == "menuLoop.mp3",
          "missing built-in music falls back to the local menu loop");
    check(silent_audio.status == gd::core::AudioSelectionStatus::Silent &&
              silent_audio.filename.empty(),
          "audio selection degrades to silence when both tracks are absent");

    constexpr int observed_ids[] = {1,2,3,4,5,6,7,8,9,10,11,12,13,15,16,17,18,19,20,21,
        22,23,24,26,27,29,30,32,33,35,36,39,40,41,45,46,47};
    for (const int id : observed_ids) {
        check(gd::core::frameNameForObjectId(id).has_value(),
              "every object ID observed in the ten streams has a recovered frame-name mapping");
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
    check(gd::core::collisionRouteForNativeType(2) == gd::core::CollisionRoute::CollidedWithObject &&
          gd::core::collisionRouteForNativeType(7) == gd::core::CollisionRoute::CollidedWithObject &&
          gd::core::collisionRouteForNativeType(8) == gd::core::CollisionRoute::CollidedWithObject,
          "native type 2 falls through to the object-collision handler; types 7 and 8 share it explicitly");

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
    testUpdateJumpBranchBound();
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
