#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace gd::core {

struct TimedFrame {
    std::string frame_name;
    double duration_seconds{};
};

// Generic, data-driven sequence only. The project does not supply native Cube
// or Ship frame ordering/rates until those are verified from v1.01 evidence.
struct AnimationSequence {
    std::string name;
    std::vector<TimedFrame> frames;
    bool loops{false};
    bool timing_verified{false};
};

class AnimationTimeline {
public:
    bool setSequence(AnimationSequence sequence);
    bool advance(double delta_seconds) noexcept;
    void reset() noexcept;
    std::optional<std::string_view> currentFrame() const noexcept;
    std::size_t currentIndex() const noexcept { return current_index_; }
    bool timingVerified() const noexcept { return sequence_.timing_verified; }

private:
    AnimationSequence sequence_;
    std::size_t current_index_{0};
    double elapsed_in_frame_{0.0};
};

}  // namespace gd::core
