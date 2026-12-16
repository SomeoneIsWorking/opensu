#include "release_version.hpp"

#include <charconv>
#include <system_error>

namespace opensu::update {
namespace {

/// The number at the front of `text`, which it is moved past; nothing when it starts with none.
std::optional<int> takeNumber(std::string_view& text) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || value < 0) {
        return std::nullopt;
    }
    text.remove_prefix(static_cast<std::size_t>(end - text.data()));
    return value;
}

bool takeChar(std::string_view& text, char wanted) {
    if (!text.starts_with(wanted)) {
        return false;
    }
    text.remove_prefix(1);
    return true;
}

} // namespace

std::optional<ReleaseVersion> releaseVersionOf(std::string_view text) {
    takeChar(text, 'v');
    ReleaseVersion version;
    const std::optional<int> major = takeNumber(text);
    if (!major || !takeChar(text, '.')) {
        return std::nullopt;
    }
    const std::optional<int> minor = takeNumber(text);
    if (!minor || !takeChar(text, '.')) {
        return std::nullopt;
    }
    const std::optional<int> patch = takeNumber(text);
    if (!patch) {
        return std::nullopt;
    }
    version.major = *major;
    version.minor = *minor;
    version.patch = *patch;
    if (text.empty()) {
        return version;
    }
    if (!takeChar(text, '-')) {
        return std::nullopt;
    }
    // `-dirty` alone, or `-N-gHASH`.
    if (const std::optional<int> after = takeNumber(text)) {
        version.after = *after;
    }
    return version;
}

} // namespace opensu::update
