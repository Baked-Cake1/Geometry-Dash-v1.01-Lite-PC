#pragma once

#include <cstdint>

namespace gd::core {

// Lightweight desktop/core run bookkeeping. Attempt increment and integer
// percent storage are branch-confirmed surfaces; the distance-to-percent
// conversion is intentionally a provisional approximation, not the game's formula.
// Completion is only set by an explicit caller event; distance reaching 100% is not completion.
struct RunProgress {
    std::uint32_t attempts{};
    int estimated_percent{};
    bool alive{true};
    bool completed{false};
};

void beginAttempt(RunProgress& progress) noexcept;
void updateEstimatedProgress(RunProgress& progress, float distance, float level_length) noexcept;
void markAttemptDead(RunProgress& progress) noexcept;
// Set only when an actual completion signal has been established by a caller.
void markAttemptCompleted(RunProgress& progress) noexcept;

}  // namespace gd::core
