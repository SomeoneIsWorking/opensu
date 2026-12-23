// transfer — how far a download is, as its owner says it.
#pragma once

#include <cstdint>
#include <optional>

namespace opensu::library {

/// The bytes a download moves; what its owner does not say stays 0 or empty.
struct Transfer {
    std::uint64_t done{0};
    std::uint64_t total{0};
    std::optional<std::uint64_t> perSecond{};
    std::optional<int> secondsLeft{};

    bool operator==(const Transfer&) const = default;
};

/// An install's download as its program reports it: the share, 0 to 1, and the bytes.
struct InstallProgress {
    double fraction{0.0};
    Transfer transfer{};

    bool operator==(const InstallProgress&) const = default;
};

/// The seconds `transfer` has left at its `perSecond`; nothing while either is not known.
[[nodiscard]] inline std::optional<int> secondsLeftAt(const Transfer& transfer) {
    const std::uint64_t perSecond = transfer.perSecond.value_or(0);
    if (transfer.total <= transfer.done || perSecond == 0) {
        return std::nullopt;
    }
    return static_cast<int>((transfer.total - transfer.done) / perSecond);
}

} // namespace opensu::library
