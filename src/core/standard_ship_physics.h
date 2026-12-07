#pragma once

#include <cstdint>
#include <optional>

namespace gd::core {

inline constexpr double kStandardShipGravity = 0.95819902420043945;
inline constexpr double kStandardShipMinimumVelocity = -6.4;
inline constexpr double kStandardShipMaximumVelocity = 8.0;
inline constexpr float kStandardShipVerticalMargin = 15.0F;

struct StandardShipState {
    double y{};
    double vertical_velocity{};  // native PlayerObject +0x370 units
    bool thrust_held{};          // native input byte +0x35f
    bool input_active{};         // native related input byte +0x363
    bool on_ground{};            // native byte +0x428
    bool input_locked{};         // native byte +0x429
    bool alive{true};
};

enum class ShipUpdateResult : std::uint8_t {
    Skipped,
    Integrated,
};

// Ship pushButton only records the held-input bytes; updateJump's Ship branch
// consumes them on the scheduled PlayerObject update (no immediate jump call).
bool pushStandardShipButton(StandardShipState& state, int button) noexcept;
void releaseStandardShipButton(StandardShipState& state, int button) noexcept;

// One standard, non-flipped Ship updateJump branch plus PlayerObject vertical
// position integration. Delta is the native internal 0.9*substep value.
ShipUpdateResult updateStandardShip(StandardShipState& state,
                                    double player_integrated_delta) noexcept;

// toggleFlyMode changes mode by halving the stored velocity and clearing the
// on-ground byte. Call only when the mode actually changes.
void applyStandardShipModeTransition(StandardShipState& state) noexcept;

struct StandardShipVerticalBounds {
    float lower{};  // PlayLayer +0x144
    float upper{};  // PlayLayer +0x148
};

// switchToFlyMode computes B=min(90,30*floor((portalY-160+10)/30)), with no
// lower clamp, then stores +0x144=B and +0x148=B+300.
std::optional<StandardShipVerticalBounds> standardShipBoundsForPortalY(float portal_y) noexcept;

enum class ShipBoundSide : std::uint8_t { Upper, Lower };
struct ShipBoundContact {
    ShipBoundSide side{};
    float snapped_y{};
    bool hit_ground_argument{};
};

// The native dynamic-bound block is conditional on opaque PlayerObject vtable
// gates. The caller passes their combined result; comparisons are strict and
// upper is tested first. Standard Ship hitGround arguments are false at upper,
// true at lower. This helper models only that local boundary route.
std::optional<ShipBoundContact> applyStandardShipBounds(
    StandardShipState& state, StandardShipVerticalBounds bounds,
    bool dynamic_bounds_enabled) noexcept;

// playerIsFalling() on the non-flipped Fly/Ship route is velocity < +0x350.
bool standardShipPlayerIsFalling(double vertical_velocity) noexcept;

// updateShipRotation reads +0x3fc/+0x400 as an anchor. The class sweep found
// no writer/initializer, so the caller must supply an anchor and choose its
// lifecycle; this helper does not invent one. delta is PlayLayer's 60*dt value.
bool updateStandardShipRotation(float current_x, float current_y,
                                float anchor_x, float anchor_y,
                                float play_layer_delta,
                                float& rotation_degrees) noexcept;

}  // namespace gd::core
