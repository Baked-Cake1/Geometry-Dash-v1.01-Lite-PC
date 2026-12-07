#include "core/standard_cube_physics.h"

#include <cmath>

namespace gd::core {
namespace {

void startJump(StandardCubeState& state, double timestamp_seconds) noexcept {
    state.jump_route_active = true;       // +0x35d = 1
    state.on_ground = false;              // jump-start block clears +0x428
    state.jump_gate = false;              // +0x35e = 0
    state.jump_input_active = false;      // +0x363 = 0
    state.vertical_velocity = kStandardCubeJumpVelocity; // +0x370 = +0x348 * flipMod(+1)
    state.byte_0x361 = true;
    state.last_jump_timestamp = timestamp_seconds;
    ++state.jump_count;
    ++state.rotation_action_requests;     // runRotateAction -> runNormalRotation for Cube
}

void integrateNormalCubeVelocity(StandardCubeState& state, double delta,
                                 bool active_jump_route) noexcept {
    double next_velocity = state.vertical_velocity - delta * kStandardCubeGravity;
    if (active_jump_route) {
        // The +0x35d path uses strict -6.4/+8 clamps.
        if (next_velocity < kStandardCubeDownwardVelocityLimit) {
            next_velocity = kStandardCubeDownwardVelocityLimit;
        } else if (next_velocity > kStandardCubeUpwardVelocityLimit) {
            next_velocity = kStandardCubeUpwardVelocityLimit;
        }
    } else if (next_velocity < kStandardCubeUnroutedDownwardLimit) {
        // The +0x35d-clear non-flipped path has only a strict lower -15 clamp;
        // it does not share the active route's +8 upper bound.
        next_velocity = kStandardCubeUnroutedDownwardLimit;
    }
    state.vertical_velocity = next_velocity;
}

}  // namespace

bool pushStandardCubeButton(StandardCubeState& state, int button,
                            double timestamp_seconds) noexcept {
    if (state.input_locked || button != 1) return false;

    state.jump_held = true;
    state.jump_input_active = true;
    // A touched RingObject diverts pushButton into ringJump; that excluded
    // mechanic is not simulated here. Do not prevent later updateJump calls.
    if (!state.alive || state.ring_contact_pending || !state.jump_gate) return true;
    startJump(state, timestamp_seconds);  // pushButton's updateJump(0), no position step
    return true;
}

void releaseStandardCubeButton(StandardCubeState& state, int button) noexcept {
    if (button != 1) return;
    state.jump_held = false;
    state.jump_input_active = false;
}

CubeUpdateResult updateStandardCube(StandardCubeState& state,
                                    double player_integrated_delta,
                                    double timestamp_seconds) noexcept {
    if (!state.alive || state.input_locked || state.update_guard_byte ||
        !std::isfinite(player_integrated_delta) ||
        player_integrated_delta < 0.0 || !std::isfinite(state.y) ||
        !std::isfinite(state.vertical_velocity)) {
        return CubeUpdateResult::Skipped;
    }

    bool jump_started = false;
    // updateJump tests +0x35f and +0x35e directly. +0x44c is checked by
    // pushButton's event route, not by this per-frame updateJump branch.
    if (state.jump_held && state.jump_gate) {
        startJump(state, timestamp_seconds);
        jump_started = true;
    } else {
        const bool active_jump_route = state.jump_route_active;
        if (!active_jump_route && standardCubePlayerIsFalling(state.vertical_velocity)) {
            // The non-route branch copies +0x35d (zero here) into +0x35e.
            state.jump_gate = false;
        }
        integrateNormalCubeVelocity(state, player_integrated_delta,
                                    active_jump_route);

        if (active_jump_route &&
            standardCubePlayerIsFalling(state.vertical_velocity)) {
            // updateJump's active-route falling transition at 0x145534–0x145364.
            state.jump_route_active = false;
            state.byte_0x360 = true;
            state.on_ground = false;
        }
        if (state.jump_held) {
            // The common post-clamp path clears +0x428 for held input.
            state.on_ground = false;
        }
    }

    // PlayerObject::update integrates position after updateJump, including on a
    // substep that started a held/buffered jump. Direct pushButton uses dt=0.
    state.y += state.vertical_velocity * player_integrated_delta;
    return jump_started ? CubeUpdateResult::JumpStarted : CubeUpdateResult::GravityIntegrated;
}

CubeOuterBoundaryResult applyStandardCubeOuterBoundary(
    StandardCubeState& state, bool has_object_parent,
    bool player_is_flying) noexcept {
    if (!std::isfinite(state.y)) return CubeOuterBoundaryResult::NoContact;
    if (state.y > kStandardCubeCeilingY) return CubeOuterBoundaryResult::DestroyPlayer;
    if (state.y >= kStandardCubeFloorY || has_object_parent) {
        return CubeOuterBoundaryResult::NoContact;
    }
    if (player_is_flying) return CubeOuterBoundaryResult::DestroyPlayer;
    state.y = kStandardCubeFloorY;
    hitStandardCubeGround(state, false);
    return CubeOuterBoundaryResult::GroundedAtFloor;
}

void hitStandardCubeGround(StandardCubeState& state,
                           bool hit_ground_argument) noexcept {
    const bool was_on_ground = state.on_ground;
    state.vertical_velocity = 0.0;     // +0x370 = 0
    state.on_ground = true;            // +0x428 = 1
    state.jump_gate = true;            // +0x35e = 1
    state.byte_0x38c = true;

    // For standard Cube, fly and level-flipping are both false. The particle
    // branch requires old +0x428==0 and hitGround(false), then toggles +0x3cc.
    if (!was_on_ground && !hit_ground_argument) {
        state.ground_particle_state = !state.ground_particle_state;
        ++state.particle_reset_requests;
    }

    // Standard non-fly hitGround reaches streak/checkpoint work and clears
    // +0x361. Rotation uses tag 0 to choose stopRotation or runRotateAction.
    ++state.streak_deactivation_requests;
    ++state.checkpoint_attempt_requests;
    state.byte_0x361 = false;
    if (state.rotation_tag_zero_active) {
        ++state.rotation_stop_requests;
    } else {
        ++state.rotation_action_requests;
    }
    // +0x35d is not written by hitGround; preserve the jump-route byte.
}

bool standardCubePlayerIsFalling(double vertical_velocity) noexcept {
    return vertical_velocity < kStandardCubeFallingThreshold;
}

double nudgeStandardCubeSnapX(double player_x, double target_x) noexcept {
    if (!std::isfinite(player_x) || !std::isfinite(target_x)) return player_x;
    const double difference = target_x - player_x;
    if (std::abs(difference) <= 1.0) return player_x;
    return player_x + (difference > 0.0 ? 1.0 : -1.0);
}

}  // namespace gd::core
