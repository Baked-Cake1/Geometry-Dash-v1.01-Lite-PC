#include "core/section_scan.h"

#include <cmath>
#include <cstdint>
#include <limits>

namespace gd::core {

std::optional<int> sectionIndexForX(float x) noexcept {
    if (!std::isfinite(x)) return std::nullopt;
    const float section = std::floor(x / 100.0F);
    const double widened = static_cast<double>(section);
    if (widened < static_cast<double>(std::numeric_limits<int>::min()) ||
        widened > static_cast<double>(std::numeric_limits<int>::max())) {
        return std::nullopt;
    }
    return static_cast<int>(section);
}

std::optional<SectionWindow> neighboringSections(int center,
                                                  std::size_t section_count) noexcept {
    if (section_count == 0) return std::nullopt;
    if constexpr (sizeof(std::size_t) > sizeof(std::int64_t)) {
        if (section_count > static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max())) {
            return std::nullopt;
        }
    }
    const auto middle = static_cast<std::int64_t>(center);
    const auto low = middle - 1;
    const auto high = middle + 1;
    if (high < 0 || low >= static_cast<std::int64_t>(section_count)) return std::nullopt;

    const auto first = low < 0 ? std::size_t{0} : static_cast<std::size_t>(low);
    const auto last = high >= static_cast<std::int64_t>(section_count)
        ? section_count - 1
        : static_cast<std::size_t>(high);
    if (first > last) return std::nullopt;
    return SectionWindow{first, last};
}

bool withinNativeCollisionYBounds(float y) noexcept {
    return !(y < 105.0F || y > 1590.0F);
}

}  // namespace gd::core
