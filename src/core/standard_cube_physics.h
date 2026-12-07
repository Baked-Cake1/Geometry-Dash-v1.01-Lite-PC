#pragma once

#include <cstdint>

namespace gd::core {

// Hash-matched v1.01 PlayerObject literals. The native float passed to
// PlayerObject::updateJump is already 0.9f * PlayLayer step_dt.
inline constexpr double kStandardCubeJumpVelocity = 11.180031776428223;
inline constexpr double kStandardCubeGravity = 0.95819902420043945;
inline constexpr double kStandardCubeDownwardVelocityLimit = -6.4;  // active +0x35d route
inline constexpr double kStandardCubeUpwardVelocityLimit = 8.0;      // active +0x35d route
inline constexpr double kStandardCubeUnroutedDownwardLimit = -15.0;  // +0x35d clear path
// playerIsFalling builds 2*the double at +0x350 before its strict comparison.
inline constexpr double kStandardCubeFallingThreshold =
    2.0 * kStandardCubeGravity;
inline constexpr double kStandardCubeFloorY = 105.0;
inline constexpr double kStandardCubeCeilingY = 1590.0;
inline constexpr double kStandardCubeRotationDuration = 0.4333333373069763;
inline constexpr double kStandardCubeRotationDeltaDegrees = 180.0;

struct StandardCubeState {
    double y{};                         // PlayerObject position Y, native local units
    double vertical_velocity{};        // double at +0x370
    bool on_ground{};                  // byte +0x428
    bool jump_held{};                  // byte +0x35f
    bool jump_input_active{};          // byte +0x363
    bool jump_gate{};                  // byte +0x35e
    bool jump_route_active{};          // byte +0x35d
    bool byte_0x360{};
    bool byte_0x361{};
    bool byte_0x38c{};
    bool input_locked{};               // byte +0x429
    bool update_guard_byte{};           // byte +0x3e3: PlayerObject::update early return
    bool alive{true};                  // PlayLayer/client life gate, distinct from +0x3e3
    bool ring_contact_pending{};       // +0x44c non-null routes pushButton to ringJump
    bool ground_particle_state{};       // byte +0x3cc toggled by first-contact particle path
    bool rotation_tag_zero_active{};    // hitGround selects stopRotation vs runRotateAction
    double last_jump_timestamp{};      // float seconds written at +0x388, widened here
    std::uint64_t jump_count{};
    std::uint64_t rotation_action_requests{};
    std::uint64_t rotation_stop_requests{};
    std::uint64_t streak_deactivation_requests{};
    std::uint64_t checkpoint_attempt_requests{};
    std::uint64_t particle_reset_requests{};
};

enum class CubeUpdateResult : std::uint8_t {
    Skipped,
    JumpStarted,
    GravityIntegrated,
};

enum class CubeOuterBoundaryResult : std::uint8_t {
    NoContact,
    GroundedAtFloor,
    DestroyPlayer,
};

// button 1 sets +0x35f/+0x363 unless +0x429 is set. It calls updateJump(0)
// only for a normal Cube with no +0x44c ring pointer and +0x35e armed.
bool pushStandardCubeButton(StandardCubeState& state, int button,
                            double timestamp_seconds = 0.0) noexcept;
void releaseStandardCubeButton(StandardCubeState& state, int button) noexcept;

// One ordinary non-flipped Cube PlayerObject::update step. Input is the
// already-0.9-scaled native delta; gravity and position use that same delta.
CubeUpdateResult updateStandardCube(StandardCubeState& state,
                                    double player_integrated_delta,
                                    double timestamp_seconds = 0.0) noexcept;

// Transcribes the Y<105 outer-floor branch in PlayLayer::checkCollisions.
// The caller passes the resolved virtual results: +0x2a8 getObjectParent
// (non-null bypasses the low-floor correction) and +0x2b0 getFlyMode (true
// destroys at the low boundary). Standard Cube passes false/false, snaps to 105,
// then calls hitGround(false). The strict Y>1590 ceiling death is checked first.
CubeOuterBoundaryResult applyStandardCubeOuterBoundary(
    StandardCubeState& state, bool has_object_parent,
    bool player_is_flying) noexcept;

// Standard non-flipped hitGround stores and branch-local side-effect requests.
void hitStandardCubeGround(StandardCubeState& state,
                           bool hit_ground_argument = false) noexcept;

// playerIsFalling: strict +0x370 < (+0x350 + +0x350) when +0x3e2 is clear.
bool standardCubePlayerIsFalling(double vertical_velocity) noexcept;

// Existing local one-unit snap primitive used by the standard collision model.
double nudgeStandardCubeSnapX(double player_x, double target_x) noexcept;

}  // namespace gd::core
