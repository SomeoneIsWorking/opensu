// proton_wait — tells when a game under Proton has ended though Proton still waits. Proton's
// umu.exe (steam.exe without umu) waits for the prefix's last program, not for the game, so in a
// prefix whose session openSU holds it would wait for as long as the session is up.
#pragma once

#include <chrono>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace opensu::launch {

/// Whether `program` (`table::programOf`) is the one Proton waits in.
[[nodiscard]] bool isProtonWaiter(std::string_view program);

class ProtonWait {
  public:
    using Clock = std::chrono::steady_clock;

    /// How long the game's programs are gone before it has ended: a launcher may end before what
    /// it started shows.
    static constexpr std::chrono::seconds grace{3};

    /// Whether the game has ended and only Proton's waiter is left, by `programs`, the names of
    /// what runs in its group at `now`. Never before a Windows program of the game's was seen.
    [[nodiscard]] bool ended(std::span<const std::string> programs, Clock::time_point now);

  private:
    bool seen_{false};
    std::optional<Clock::time_point> aloneSince_;
};

} // namespace opensu::launch
