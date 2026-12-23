// achievement — one of a game's achievements, the same whichever store or service lists it.
#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace opensu::achievements {

struct Achievement {
    /// Its list's own name for it.
    std::string id;
    std::string title;
    std::string text;
    /// Its text is kept from the player until it is unlocked.
    bool secret{false};
    /// Its picture's address, unlocked and locked; empty when it has none.
    std::string picture;
    std::string lockedPicture;
    /// When it was unlocked, in seconds since 1970, 0 when that is not known; nothing while
    /// locked.
    std::optional<std::int64_t> unlocked;

    bool operator==(const Achievement&) const = default;
};

} // namespace opensu::achievements
