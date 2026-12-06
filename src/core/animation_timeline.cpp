#include "core/animation_timeline.h"

#include <cmath>
#include <utility>

namespace gd::core {

bool AnimationTimeline::setSequence(AnimationSequence sequence) {
    if (sequence.name.empty() || sequence.frames.empty()) return false;
    double total_duration = 0.0;
    for (const auto& frame : sequence.frames) {
        if (frame.frame_name.empty() || !std::isfinite(frame.duration_seconds) ||
            frame.duration_seconds <= 0.0) return false;
        total_duration += frame.duration_seconds;
        if (!std::isfinite(total_duration)) return false;
    }
    sequence_ = std::move(sequence);
    reset();
    return true;
}

bool AnimationTimeline::advance(double delta_seconds) noexcept {
    if (sequence_.frames.empty() || !std::isfinite(delta_seconds) || delta_seconds < 0.0) {
        return false;
    }
    if (delta_seconds == 0.0) return true;

    double position = elapsed_in_frame_;
    for (std::size_t index = 0; index < current_index_; ++index) {
        position += sequence_.frames[index].duration_seconds;
    }
    position += delta_seconds;
    if (!std::isfinite(position)) return false;

    double duration = 0.0;
    for (const auto& frame : sequence_.frames) duration += frame.duration_seconds;
    if (sequence_.loops) {
        position = std::fmod(position, duration);
    } else if (position >= duration) {
        current_index_ = sequence_.frames.size() - 1;
        elapsed_in_frame_ = sequence_.frames.back().duration_seconds;
        return true;
    }

    std::size_t index = 0;
    while (index + 1 < sequence_.frames.size() &&
           position >= sequence_.frames[index].duration_seconds) {
        position -= sequence_.frames[index].duration_seconds;
        ++index;
    }
    current_index_ = index;
    elapsed_in_frame_ = position;
    return true;
}

void AnimationTimeline::reset() noexcept {
    current_index_ = 0;
    elapsed_in_frame_ = 0.0;
}

std::optional<std::string_view> AnimationTimeline::currentFrame() const noexcept {
    if (sequence_.frames.empty() || current_index_ >= sequence_.frames.size()) return std::nullopt;
    return sequence_.frames[current_index_].frame_name;
}

}  // namespace gd::core
