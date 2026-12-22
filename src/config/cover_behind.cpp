#include "cover_behind.hpp"

namespace opensu::config {

std::string_view key(CoverBehind behind) noexcept {
    return behind == CoverBehind::Blurred ? "blurred" : "plain";
}

std::optional<CoverBehind> coverBehindOf(std::string_view text) noexcept {
    for (const CoverBehind behind : allCoverBehinds) {
        if (key(behind) == text) {
            return behind;
        }
    }
    return std::nullopt;
}

std::string_view label(CoverBehind behind) noexcept {
    return behind == CoverBehind::Blurred ? "Blurred cover" : "Plain";
}

} // namespace opensu::config
