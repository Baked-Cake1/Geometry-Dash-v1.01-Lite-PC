#include "core/standard_ship_physics.h"

#include <algorithm>
#include <cmath>

namespace gd::core {
namespace {

float slerpAngle(float from_radians, float to_radians, float weight) noexcept {
    const float half_from = from_radians * 0.5F;
    const float half_to = to_radians * 0.5F;
    float from_x = std::cos(half_from);
    float from_y = std::sin(half_from);
    float to_x = std::cos(half_to);
    float to_y = std::sin(half_to);

    float dot = from_x * to_x + from_y * to_y;
    if (dot < 0.0F) {
        dot = -dot;
        to_x = -to_x;
        to_y = -to_y;
    }

    float from_weight{};
    float to_weight{};
    if (1.0F - dot > 0.0001F) {
        const float omega = std::acos(std::clamp(dot, -1.0F, 1.0F));
        const float sin_omega = std::sin(omega);
        if (sin_omega == 0.0F) {
            from_weight = 1.0F - weight;
            to_weight = weight;
        } else {
            from_weight = std::sin((1.0F - weight) * omega) / sin_omega;
            to_weight = std::sin(weight * omega) / sin_omega;
        }
    } else {
        from_weight = 1.0F - weight;
        to_weight = weight;
    }

    const float x = from_weight * from_x + to_weight * to_x;
    const float y = from_weight * from_y + to_weight * to_y;
    return 2.0F * std::atan2(y, x);
}

}  // namespace

bool pushStandardShipButton(StandardShipState& state, int button) noexcept {
    if (state.input_locked || button != 1) return false;
    state.thrust_held = true;
    state.input_active = true;
    return true;
}

void releaseStandardShipButton(StandardShipState& state, int button) noexcept {
    if (button != 1) return;
    state.thrust_held = false;
    state.input_active = false;
}

ShipUpdateResult updateStandardShip(StandardShipState& state,
                                    double player_integrated_delta) noexcept {
    if (!state.alive || state.input_locked || !std::isfinite(player_integrated_delta) ||
        player_integrated_delta < 0.0 || !std::isfinite(state.vertical_velocity) ||
        !std::isfinite(state.y)) {
        return ShipUpdateResult::Skipped;
    }

    const bool falling = standardShipPlayerIsFalling(state.vertical_velocity);
    double first_factor{};
    double second_factor{};
    if (state.thrust_held) {
        first_factor = -1.0;
        second_factor = falling ? 0.5 : 0.4;
    } else {
        first_factor = falling ? 0.8 : 1.2;
        second_factor = 0.4;
    }

    double velocity = state.vertical_velocity - player_integrated_delta *
        kStandardShipGravity * first_factor * second_factor;
    // These are strict stores in the gravity-clear Ship branch; equality remains
    // unchanged. The interval is asymmetric and is not a rotation-angle clamp.
    if (velocity < kStandardShipMinimumVelocity) velocity = kStandardShipMinimumVelocity;
    if (velocity > kStandardShipMaximumVelocity) velocity = kStandardShipMaximumVelocity;
    state.vertical_velocity = velocity;
    state.y += velocity * player_integrated_delta;
    if (state.thrust_held) state.on_ground = false;
    return ShipUpdateResult::Integrated;
}

void applyStandardShipModeTransition(StandardShipState& state) noexcept {
    state.vertical_velocity *= 0.5;
    state.on_ground = false;
}

std::optional<StandardShipVerticalBounds> standardShipBoundsForPortalY(float portal_y) noexcept {
    if (!std::isfinite(portal_y)) return std::nullopt;
    const float quotient = ((portal_y - 160.0F) + 10.0F) / 30.0F;
    float lower = std::floor(quotient) * 30.0F;
    if (lower > 90.0F) lower = 90.0F;
    const float upper = lower + 300.0F;
    if (!std::isfinite(lower) || !std::isfinite(upper)) return std::nullopt;
    return StandardShipVerticalBounds{lower, upper};
}

std::optional<ShipBoundContact> applyStandardShipBounds(
    StandardShipState& state, StandardShipVerticalBounds bounds,
    bool dynamic_bounds_enabled) noexcept {
    if (!dynamic_bounds_enabled || !std::isfinite(state.y) ||
        !std::isfinite(bounds.lower) || !std::isfinite(bounds.upper)) {
        return std::nullopt;
    }

    const float upper_limit = bounds.upper - kStandardShipVerticalMargin;
    if (state.y > upper_limit) {
        state.y = upper_limit;
        state.vertical_velocity = 0.0;
        state.on_ground = true;
        return ShipBoundContact{ShipBoundSide::Upper, upper_limit, false};
    }

    const float lower_limit = bounds.lower + kStandardShipVerticalMargin;
    if (state.y < lower_limit) {
        state.y = lower_limit;
        state.vertical_velocity = 0.0;
        state.on_ground = true;
        return ShipBoundContact{ShipBoundSide::Lower, lower_limit, true};
    }
    return std::nullopt;
}

bool standardShipPlayerIsFalling(double vertical_velocity) noexcept {
    return vertical_velocity < kStandardShipGravity;
}

bool updateStandardShipRotation(float current_x, float current_y,
                                float anchor_x, float anchor_y,
                                float play_layer_delta,
                                float& rotation_degrees) noexcept {
    if (!std::isfinite(current_x) || !std::isfinite(current_y) ||
        !std::isfinite(anchor_x) || !std::isfinite(anchor_y) ||
        !std::isfinite(play_layer_delta) || !std::isfinite(rotation_degrees)) {
        return false;
    }

    const float dx = current_x - anchor_x;
    const float dy = current_y - anchor_y;
    const float squared_displacement = dx * dx + dy * dy;
    if (squared_displacement < 1.2F) return false;

    const float target_radians = std::atan2(dy, dx);
    constexpr float kDegreesToRadians = 0.01745329238474369F;
    constexpr float kRadiansToDegrees = 57.295780181884766F;
    const float current_radians = rotation_degrees * kDegreesToRadians;
    float weight = play_layer_delta * 0.15F;
    if (!(weight < 1.0F)) weight = 1.0F;
    rotation_degrees = slerpAngle(current_radians, target_radians, weight) * kRadiansToDegrees;
    return true;
}

}  // namespace gd::core
