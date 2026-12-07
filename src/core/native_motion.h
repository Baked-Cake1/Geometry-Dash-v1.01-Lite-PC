#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <optional>

namespace gd::core {

// Conditional native baseline for Stereo Madness, derived from the ARM binary:
// PlayerObject::init stores this horizontal velocity at +0x340, and the normal
// PlayLayer/PlayerObject update path integrates 54 times the scheduler dt after
// the 60x substep scaling and PlayerObject's 0.9x factor. This rate assumes all
// ordinary substeps execute, timeScale is 1, and +0x340 has not been changed.
inline constexpr double kNativeInitialHorizontalVelocity = 5.7700018882751465;
// speedUp/speedDown promote the binary32 literal 0.0005f to binary64 before
// adding/subtracting it from the double at PlayerObject+0x340.
inline constexpr double kNativeHorizontalSpeedAdjustment = 0.0005000000237487257;
inline constexpr double kNativePlayerIntegratedDeltaScale = 54.0;
inline constexpr double kNativeHorizontalIntegrationDtScale =
    kNativePlayerIntegratedDeltaScale;

inline double nativeSpeedUp(double horizontal_velocity) noexcept {
    return horizontal_velocity + kNativeHorizontalSpeedAdjustment;
}

inline double nativeSpeedDown(double horizontal_velocity) noexcept {
    return horizontal_velocity - kNativeHorizontalSpeedAdjustment;
}

// The two PlayLayer bytes have distinct jobs in the inspected code: +0x1c0
// stops the substep loop after destroyPlayer; +0x1ec marks level completion,
// gates pauseGame, and suppresses the update-tail AudioEffectsLayer::audioStep.
// They are zeroed by PlayLayer allocation/init and resetLevel.
struct NativePlayLayerGates {
    bool death_stop{};
    bool completion_started{};
};

inline void resetNativePlayLayerGates(NativePlayLayerGates& gates) noexcept {
    gates = {};
}

inline bool nativeDestroyPlayer(NativePlayLayerGates& gates,
                                bool player_locked) noexcept {
    if (player_locked || gates.death_stop) return false;
    gates.death_stop = true;
    return true;
}

inline void nativeLevelComplete(NativePlayLayerGates& gates) noexcept {
    gates.completion_started = true;
}

inline bool nativeSubstepGateOpen(const NativePlayLayerGates& gates) noexcept {
    return !gates.death_stop;
}

inline bool nativePauseGateOpen(const NativePlayLayerGates& gates) noexcept {
    return !gates.completion_started;
}

// PlayLayer::update's final optional setPosition uses +0x220 as a weight and
// compares +0x214 to -1.0f to choose weight versus 1-weight. The write occurs
// only when PlayerObject is unlocked and +0x220 is neither exactly 0 nor 1.
// The resulting horizontal offset is applied to current PlayerObject X; Y is
// unchanged. Field semantics are deliberately not inferred from this branch.
inline std::optional<float> nativePostSubstepPositionOffset(bool player_locked,
                                                             float weight,
                                                             float side_flag) noexcept {
    if (player_locked || weight == 0.0F || weight == 1.0F) return std::nullopt;
    const float applied_weight = side_flag == -1.0F ? 1.0F - weight : weight;
    return applied_weight * 150.0F;
}

// Exact post-loop branch shape at PlayLayer::update: only while +0x1ec is zero,
// accumulate the unscaled scheduler dt and call audioStep with that same dt.
template <typename AudioStep>
bool runNativeAudioStep(float scheduler_delta, const NativePlayLayerGates& gates,
                        float& audio_elapsed, AudioStep&& audio_step) {
    if (gates.completion_started) return false;
    audio_elapsed += scheduler_delta;
    audio_step(scheduler_delta);
    return true;
}

constexpr double nativeBaseHorizontalProgressRate() noexcept {
    return kNativeInitialHorizontalVelocity * kNativeHorizontalIntegrationDtScale;
}

// PlayLayer::update receives scheduler-scaled seconds. Thumb-2 multiplies by
// 60.0f, rounds 4*scaled_dt with roundf, compares the result with 4.0f (ordered
// greater-than), and only then calls the ARM EABI __fixsfsi helper. Values that
// fail that ordered comparison (including NaN) select four steps. The helper's
// exceptional conversion is not C++'s out-of-range float cast; armFixsfsi below
// models its inspected bit-level behavior. Both PlayerObject::update and
// checkCollisions receive scaled_dt/count. PlayerObject then uses 0.9f times
// that value for updateJump and position integration. Wall seconds per step is
// a desktop convenience.
// Reproduce the ARM EABI helper used by this binary, including exponent-31
// wrap, exponent >=32 zero, and its Inf/NaN special case. This is intentionally
// separate from a C++ float-to-int cast, whose out-of-range result is undefined.
inline std::int32_t armFixsfsi(float value) noexcept {
    static_assert(sizeof(float) == sizeof(std::uint32_t) &&
                  std::numeric_limits<float>::is_iec559,
                  "ARM input model requires IEEE-754 binary32 float");
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    const std::uint32_t sign = bits & 0x80000000U;
    const std::uint32_t exponent = (bits >> 23U) & 0xffU;
    const std::uint32_t fraction = bits & 0x007fffffU;

    if (exponent == 0xffU) {
        if (fraction != 0U) return 0;  // NaN
        return sign != 0U ? std::numeric_limits<std::int32_t>::min()
                          : std::numeric_limits<std::int32_t>::max();
    }
    if (exponent == 0U) return 0;  // Zero and subnormal values truncate to zero.

    const int unbiased_exponent = static_cast<int>(exponent) - 127;
    if (unbiased_exponent < 0) return 0;
    if (unbiased_exponent >= 32) return 0;

    const std::uint32_t significand = 0x00800000U | fraction;
    std::uint32_t magnitude = 0;
    if (unbiased_exponent <= 23) {
        magnitude = significand >> static_cast<unsigned>(23 - unbiased_exponent);
    } else {
        magnitude = significand << static_cast<unsigned>(unbiased_exponent - 23);
    }
    const std::uint32_t converted = sign != 0U ? 0U - magnitude : magnitude;
    std::int32_t result = 0;
    std::memcpy(&result, &converted, sizeof(result));
    return result;
}

struct NativeSubstepPlan {
    float scheduler_delta{};
    float scaled_delta{};
    int count{};
    float play_layer_substep_delta{};
    float player_integrated_delta{};
    float scheduler_seconds_per_step{};
};

inline std::optional<NativeSubstepPlan> makeNativeSubstepPlan(float scheduler_delta) noexcept {
    const float scaled_delta = scheduler_delta * 60.0F;
    const float rounded_count = std::round(scaled_delta * 4.0F);

    int count = 4;
    // This is the exact branch shape: __aeabi_fcmpgt(rounded_count, 4.0f).
    // In particular, unordered NaN compares false and takes the minimum-four
    // path; negative deltas also take that path rather than being rejected.
    if (rounded_count > 4.0F) {
        // Positive ordered values enter the exact ARM EABI conversion helper.
        // NaN never reaches conversion because the comparison above is false.
        count = armFixsfsi(rounded_count);
    }

    const float count_as_float = static_cast<float>(count);
    const float substep_delta = scaled_delta / count_as_float;
    return NativeSubstepPlan{
        scheduler_delta,
        scaled_delta,
        count,
        substep_delta,
        0.9F * substep_delta,
        scheduler_delta / count_as_float,
    };
}

// PlayerObject::update is entered through the vtable call even when its own
// +0x3e3 dead byte immediately returns before any normal update body work.
template <typename UpdateBody>
bool runNativePlayerUpdate(bool player_dead, UpdateBody&& update_body) {
    if (player_dead) return false;
    update_body();
    return true;
}

// Mirrors the verified loop skeleton: gate before iteration, PlayerObject update
// with both its incoming and internally scaled delta available to the callback,
// checkCollisions with the same incoming native dt, then test the loop gate/break.
// Returns the number of completed player/collision pairs.
template <typename PlayerUpdate, typename CollisionCheck, typename ShouldContinue>
int runNativeSubsteps(const NativeSubstepPlan& plan,
                      PlayerUpdate&& player_update,
                      CollisionCheck&& collision_check,
                      ShouldContinue&& should_continue) {
    if (!should_continue()) {
        return 0;
    }

    int completed = 0;
    for (int index = 0; index < plan.count; ++index) {
        player_update(plan.play_layer_substep_delta, plan.player_integrated_delta,
                      plan.scheduler_seconds_per_step);
        collision_check(plan.play_layer_substep_delta);
        ++completed;
        if (!should_continue()) {
            break;
        }
    }
    return completed;
}

// Portable hook surface for the statically traced PlayLayer::update cadence.
// It deliberately models call order rather than pretending to implement the
// Cocos object arrays or their per-object effects in the desktop client.
struct NativePlayLayerFrameHooks {
    std::function<bool()> player_locked;
    std::function<void()> restore_saved_player_position;
    std::function<void()> clear_touched_ring;
    std::function<void()> set_state_objects_inactive;
    std::function<void(float)> update_active_objects;
    std::function<void()> capture_last_player_position;
    std::function<void()> player_update_entered;
    std::function<bool()> player_dead;
    std::function<void(float, float, float)> update_player_body;
    std::function<void(float)> check_collisions;
    std::function<bool()> player_is_flying;
    std::function<void(float)> update_ship_rotation;
    std::function<void()> update_game_object_state;
    std::function<bool()> apply_position_tail;
    std::function<void(float)> update_camera;
    std::function<void()> update_visibility;
    std::function<void()> check_spawn_objects;
    std::function<void(float)> audio_step;
    std::function<void()> set_player_position_tail;
};

inline void runNativePlayLayerFrame(const NativeSubstepPlan& plan,
                                    NativePlayLayerGates& gates,
                                    float& audio_elapsed,
                                    const NativePlayLayerFrameHooks& hooks) {
    if (!hooks.player_locked()) hooks.restore_saved_player_position();
    hooks.clear_touched_ring();
    hooks.set_state_objects_inactive();
    hooks.update_active_objects(plan.scaled_delta);
    hooks.capture_last_player_position();

    runNativeSubsteps(
        plan,
        [&](float native_delta, float integrated_delta, float scheduler_seconds) {
            hooks.player_update_entered();
            runNativePlayerUpdate(hooks.player_dead(), [&]() {
                hooks.update_player_body(native_delta, integrated_delta, scheduler_seconds);
            });
        },
        hooks.check_collisions,
        [&gates]() { return nativeSubstepGateOpen(gates); });

    if (hooks.player_is_flying()) hooks.update_ship_rotation(plan.scaled_delta);
    hooks.update_game_object_state();
    const bool apply_position_tail = hooks.apply_position_tail();
    if (apply_position_tail) hooks.set_player_position_tail();
    hooks.update_camera(plan.scaled_delta);
    hooks.update_visibility();
    hooks.check_spawn_objects();
    runNativeAudioStep(plan.scheduler_delta, gates, audio_elapsed, hooks.audio_step);
}

}  // namespace gd::core
