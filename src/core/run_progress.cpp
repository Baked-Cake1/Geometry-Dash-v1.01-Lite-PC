#include "core/run_progress.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace gd::core {

void beginAttempt(RunProgress& progress) noexcept {
    if (progress.attempts != std::numeric_limits<std::uint32_t>::max()) {
        ++progress.attempts;
    }
    progress.estimated_percent = 0;
    progress.alive = true;
    progress.completed = false;
}

void updateEstimatedProgress(RunProgress& progress, float distance, float level_length) noexcept {
    if (!progress.alive || progress.completed || !std::isfinite(distance) ||
        !std::isfinite(level_length) || level_length <= 0.0f) {
        return;
    }
    const double ratio = static_cast<double>(std::max(0.0f, distance)) /
                         static_cast<double>(level_length);
    const double percent = std::floor(std::clamp(ratio, 0.0, 1.0) * 100.0);
    progress.estimated_percent = static_cast<int>(percent);
}

void markAttemptDead(RunProgress& progress) noexcept {
    if (!progress.completed) progress.alive = false;
}

void markAttemptCompleted(RunProgress& progress) noexcept {
    if (progress.alive) {
        progress.alive = false;
        progress.completed = true;
    }
}

}  // namespace gd::core
