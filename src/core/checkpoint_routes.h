#pragma once

#include <cstddef>
#include <optional>

namespace gd::core {

// PlayLayer::loadLastCheckpoint returns early for an empty checkpoint collection;
// otherwise it selects the final entry and passes that CheckpointObject to
// PlayerObject::loadFromCheckpoint. This helper mirrors only that branch/index
// decision, not snapshot contents, runtime activation IDs, or respawn side effects.
std::optional<std::size_t> checkpointIndexToLoad(std::size_t checkpoint_count) noexcept;

}  // namespace gd::core
