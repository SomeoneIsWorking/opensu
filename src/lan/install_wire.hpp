// install_wire — the LAN protocol's messages about installing a game on a paired openSU from this
// one (`InstallDesk`, `RemoteInstalls`), as the JSON bodies both sides send. Every route is for a
// peer let control games there (`Peer::control`).
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::lan::wire {

/// `GET /lan/installs`: a `Listing` of the store games the host could install and has not. Its
/// `Listing::installs` in `/lan/library` says when it changed.
inline constexpr std::string_view installListRoute = "/lan/installs";
/// `POST /lan/install`, a `GameRef`: the host installs that game. How it goes is `/status`'s to
/// say.
inline constexpr std::string_view installRoute = "/lan/install";
/// `POST /lan/install/status`, an `InstallsSeen`: every install the caller asked for.
inline constexpr std::string_view installStatusRoute = "/lan/install/status";
/// `POST /lan/install/cancel`, a `GameRef`.
inline constexpr std::string_view installCancelRoute = "/lan/install/cancel";
/// `POST /lan/install/licence`, a `LicenceAnswer`.
inline constexpr std::string_view installLicenceRoute = "/lan/install/licence";

enum class InstallStage : std::uint8_t {
    /// Asked for; the host has not looked at it yet.
    Asked,
    Queued,
    Downloading,
    Paused,
    Installing,
    /// Waits for the asking player's answer to the game's licence agreement.
    Licence,
    Finished,
    Failed,
    Cancelled,
};
[[nodiscard]] std::string_view key(InstallStage stage) noexcept;
[[nodiscard]] bool isOver(InstallStage stage) noexcept;

/// How one install stands on the host.
struct InstallStatus {
    /// The game's id and title there.
    std::string game;
    std::string title{};
    InstallStage stage{InstallStage::Asked};
    /// 0 to 100, once measured.
    std::optional<int> percent{};
    /// Bytes moved and to move; 0 when not known.
    std::uint64_t done{0};
    std::uint64_t total{0};
    std::optional<std::uint64_t> perSecond{};
    std::optional<int> secondsLeft{};
    /// The host's own line on it, or why it failed.
    std::string note{};

    bool operator==(const InstallStatus&) const = default;
};
[[nodiscard]] std::string write(const std::vector<InstallStatus>& installs);
/// Installs without a game or with an unknown stage are left out.
[[nodiscard]] std::optional<std::vector<InstallStatus>> readInstalls(std::string_view body);

/// The games whose ended installs the caller has been told of; the host lets those go.
struct InstallsSeen {
    std::vector<std::string> games;
};
[[nodiscard]] std::string write(const InstallsSeen& seen);
[[nodiscard]] std::optional<InstallsSeen> readInstallsSeen(std::string_view body);

struct LicenceAnswer {
    std::string game;
    bool accept{false};
};
[[nodiscard]] std::string write(const LicenceAnswer& answer);
[[nodiscard]] std::optional<LicenceAnswer> readLicenceAnswer(std::string_view body);

} // namespace opensu::lan::wire
