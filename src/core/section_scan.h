#pragma once

#include <cstddef>
#include <optional>

namespace gd::core {

struct SectionWindow {
    std::size_t first{};
    std::size_t last{};
};

// Verified PlayLayer::sectionForPos behavior for ordinary finite game-world X:
// floorf(x / 100.0f), then convert to an integer section index. Values outside
// the host int range are rejected rather than relying on ARM conversion overflow.
std::optional<int> sectionIndexForX(float x) noexcept;

// The first collision section pass visits center-1 through center+1, skipping
// negative/out-of-range vector indices. This returns the valid intersection.
std::optional<SectionWindow> neighboringSections(int center,
                                                  std::size_t section_count) noexcept;

// PlayLayer::checkCollisions returns early when player Y < 105 or Y > 1590.
// Boundary values are included, matching the native strict comparisons.
bool withinNativeCollisionYBounds(float y) noexcept;

}  // namespace gd::core
