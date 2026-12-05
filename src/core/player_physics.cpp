#include "core/player_physics.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace gd::core {

CollisionRoute collisionRouteForNativeType(int native_type_code) noexcept {
    switch (native_type_code) {
        case 2: case 7: case 8: return CollisionRoute::CollidedWithObject;
        case 3: return CollisionRoute::GravityFlipOn;
        case 4: return CollisionRoute::GravityFlipOff;
        case 5: return CollisionRoute::FlyModePortal;
        case 6: return CollisionRoute::ExitFlyAndRollModes;
        case 9: return CollisionRoute::BumpPropel;
        case 10: return CollisionRoute::RingJump;
        case 11: return CollisionRoute::LayerFlipOn;
        case 12: return CollisionRoute::LayerFlipOff;
        case 13: return CollisionRoute::RollModePortal;
        default: return CollisionRoute::NoObservedTypeRoute;
    }
}

bool applyRingJumpBranchFlags(RingJumpFlags& flags) noexcept {
    if (!flags.touched_ring_object || !flags.byte_0x363 || !flags.byte_0x35f) {
        return false;
    }
    flags.byte_0x35d = true;
    flags.byte_0x428 = false;
    flags.byte_0x35e = false;
    flags.byte_0x363 = false;
    flags.touched_ring_object = false;
    flags.byte_0x455 = true;
    return true;
}

bool overlaps(const AxisAlignedRect& a, const AxisAlignedRect& b) noexcept {
    // CCRect::intersectsRect (Cocos2d-x 2.2.6) rejects only strict separation.
    return !(a.right < b.left || b.right < a.left ||
             a.top < b.bottom || b.top < a.bottom);
}

CollisionRectBranch collisionRectBranch(const AxisAlignedRect& scaled_player_rect,
                                        const AxisAlignedRect& object_rect) noexcept {
    return overlaps(scaled_player_rect, object_rect)
        ? CollisionRectBranch::DestroyPlayer
        : CollisionRectBranch::ContinueRemainingChecks;
}

bool verticalVelocityIsNegative(double velocity) noexcept {
    return velocity < 0.0;
}

bool verticalVelocityIsPositive(double velocity) noexcept {
    return velocity > 0.0;
}

bool firstThresholdAtOrAboveObjectMaxY(double threshold, double object_max_y) noexcept {
    return threshold >= object_max_y;
}

bool secondThresholdAtOrAboveObjectMaxY(double threshold, double object_max_y) noexcept {
    return threshold >= object_max_y;
}

bool firstThresholdAtOrBelowObjectMinY(double threshold, double object_min_y) noexcept {
    return threshold <= object_min_y;
}

bool secondThresholdAtOrBelowObjectMinY(double threshold, double object_min_y) noexcept {
    return threshold <= object_min_y;
}

double updateJumpFlyGravityClearBranchBound(double computed_velocity) noexcept {
    // Disassembly: the fly path with gravity-flip byte this+0x3e2 clear uses
    // strict dcmplt / dcmpgt comparisons against promoted -6.4f and 8.0.
    return std::clamp(computed_velocity, static_cast<double>(-6.4F), 8.0);
}

float propelBaseVelocity(int flip_mod) noexcept {
    return static_cast<float>(flip_mod) * 16.0F;
}

float propelVelocity(int flip_mod, PlayerMode mode) noexcept {
    const float base = propelBaseVelocity(flip_mod);
    return mode == PlayerMode::Roll ? base * 0.7F : base;
}

PlayerPhysics::PlayerPhysics(PhysicsConfig config) : config_(config) {
    if (!std::isfinite(config_.gravity_acceleration) || config_.gravity_acceleration <= 0.0F ||
        !std::isfinite(config_.jump_impulse) || config_.jump_impulse <= 0.0F ||
        !std::isfinite(config_.terminal_velocity) || config_.terminal_velocity <= 0.0F) {
        throw std::invalid_argument("physics parameters must be finite positive magnitudes");
    }
}

bool PlayerPhysics::jump(PlayerState& state) const noexcept {
    if (!state.alive || !state.grounded) {
        return false;
    }
    state.velocity_y = state.gravity_flipped ? -config_.jump_impulse : config_.jump_impulse;
    state.grounded = false;
    return true;
}

void PlayerPhysics::setGravityFlipped(PlayerState& state, bool flipped) const noexcept {
    state.gravity_flipped = flipped;
}

void PlayerPhysics::setMode(PlayerState& state, PlayerMode mode) const noexcept {
    state.mode = mode;
}

void PlayerPhysics::kill(PlayerState& state) const noexcept {
    state.alive = false;
}

void PlayerPhysics::land(PlayerState& state, float surface_y) const noexcept {
    state.y = surface_y;
    state.velocity_y = 0.0F;
    state.grounded = true;
}

void PlayerPhysics::advance(PlayerState& state, float delta_seconds) const {
    if (!std::isfinite(delta_seconds) || delta_seconds < 0.0F) {
        throw std::invalid_argument("delta_seconds must be finite and non-negative");
    }
    if (!state.alive || state.grounded || delta_seconds == 0.0F) {
        return;
    }
    const float acceleration = state.gravity_flipped ? config_.gravity_acceleration : -config_.gravity_acceleration;
    state.velocity_y = std::clamp(
        state.velocity_y + acceleration * delta_seconds,
        -config_.terminal_velocity,
        config_.terminal_velocity);
    state.y += state.velocity_y * delta_seconds;
}

}  // namespace gd::core
