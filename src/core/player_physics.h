#pragma once

namespace gd::core {

enum class PlayerMode { Cube, Fly, Roll };

// Direct-call effects recovered from PlayLayer::checkCollisions' native-type dispatch;
// geometric eligibility and full collision handling are intentionally outside this enum.
enum class CollisionRoute {
    NoObservedTypeRoute,
    CollidedWithObject,
    GravityFlipOn,
    GravityFlipOff,
    FlyModePortal,
    ExitFlyAndRollModes,
    BumpPropel,
    RingJump,
    LayerFlipOn,
    LayerFlipOff,
    RollModePortal,
};

CollisionRoute collisionRouteForNativeType(int native_type_code) noexcept;

// Flag-only transcription of ringJump's verified guards/stores. It deliberately
// does not model the unresolved velocity impulse or ring collision geometry.
struct RingJumpFlags {
    bool touched_ring_object{};
    bool byte_0x363{};
    bool byte_0x35f{};
    bool byte_0x35d{};
    bool byte_0x428{};
    bool byte_0x35e{};
    bool byte_0x455{};
};

bool applyRingJumpBranchFlags(RingJumpFlags& flags) noexcept;

struct AxisAlignedRect {
    float left{};
    float bottom{};
    float right{};
    float top{};
};

// Cocos2d-x 2.2.6 CCRect::intersectsRect semantics: rectangles that only touch
// at an edge are considered intersecting. Per-mode hitbox construction remains unknown.
bool overlaps(const AxisAlignedRect& a, const AxisAlignedRect& b) noexcept;

enum class CollisionRectBranch { ContinueRemainingChecks, DestroyPlayer };

// In collidedWithObject, a scaled player rect is compared with the object's rect
// at 0x146920; a true CCRectIntersectsRect result branches to destroyPlayer.
// False only continues the remaining checks; it does NOT by itself prove landing.
CollisionRectBranch collisionRectBranch(const AxisAlignedRect& scaled_player_rect,
                                        const AxisAlignedRect& object_rect) noexcept;

// The ARM routine separately tests the stored velocity-like double against 0.0
// with dcmplt and dcmpgt. These are only the raw sign predicates, not full
// landing/death classifiers (which also depend on unresolved position thresholds).
bool verticalVelocityIsNegative(double velocity) noexcept;
bool verticalVelocityIsPositive(double velocity) noexcept;

// Branch-only transcription of the four boundary comparisons in
// PlayerObject::collidedWithObject. The thresholds are opaque derived values;
// these helpers make no physical/gameplay interpretation of them.
bool firstThresholdAtOrAboveObjectMaxY(double threshold, double object_max_y) noexcept;
bool secondThresholdAtOrAboveObjectMaxY(double threshold, double object_max_y) noexcept;
bool firstThresholdAtOrBelowObjectMinY(double threshold, double object_min_y) noexcept;
bool secondThresholdAtOrBelowObjectMinY(double threshold, double object_min_y) noexcept;

// One branch-local updateJump bound only: when the gravity-flip flag at
// this+0x3e2 is clear, the computed velocity-like double at this+0x370 is
// conditionally bounded below by promoted -6.4f and above by 8.0. This does
// not model updateJump's other mode/state paths or identify a global physics cap.
double updateJumpFlyGravityClearBranchBound(double computed_velocity) noexcept;

// Recovered in propellPlayer: flipMod() is converted to float and multiplied by 16.0f
// before being stored as a velocity-like double; Roll mode applies a further ~0.7 factor.
float propelBaseVelocity(int flip_mod) noexcept;
float propelVelocity(int flip_mod, PlayerMode mode) noexcept;

// Provisional desktop integrator. The original ARM game constants are still under
// analysis, so callers must supply calibrated parameters instead of inheriting guesses.
struct PhysicsConfig {
    float gravity_acceleration{};  // positive magnitude, world units / second^2
    float jump_impulse{};          // positive magnitude, world units / second
    float terminal_velocity{};     // positive magnitude, world units / second
};

struct PlayerState {
    float y{};
    float velocity_y{};
    bool grounded{true};
    bool gravity_flipped{false};
    PlayerMode mode{PlayerMode::Cube};
    bool alive{true};
};

class PlayerPhysics final {
public:
    explicit PlayerPhysics(PhysicsConfig config);

    // Returns false when dead or airborne; otherwise starts a jump away from gravity.
    bool jump(PlayerState& state) const noexcept;
    void setGravityFlipped(PlayerState& state, bool flipped) const noexcept;
    void setMode(PlayerState& state, PlayerMode mode) const noexcept;
    void kill(PlayerState& state) const noexcept;
    void land(PlayerState& state, float surface_y) const noexcept;
    void advance(PlayerState& state, float delta_seconds) const;

private:
    PhysicsConfig config_;
};

}  // namespace gd::core
