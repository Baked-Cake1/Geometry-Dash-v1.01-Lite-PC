#include "core/checkpoint_routes.h"

namespace gd::core {

std::optional<std::size_t> checkpointIndexToLoad(std::size_t checkpoint_count) noexcept {
    if (checkpoint_count == 0) {
        return std::nullopt;
    }
    return checkpoint_count - 1;
}

}  // namespace gd::core
