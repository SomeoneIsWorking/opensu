// power_profiles — the handheld's power profile (Quiet, Balanced, Balanced+, Performance) and its
// share of the processor's power limit. Balanced+ is openSU's own step: the platform's Balanced,
// its fan curve included, with a higher limit, told apart from Balanced by the limit in force.
// Where the ASUS armoury firmware attributes are (the ROG Ally), openSU's root helper sets the
// platform profile and the limits itself once it is installed; until then, and on other handhelds,
// PowerStation (ShadowBlip's power daemon on Bazzite, ChimeraOS and the like) does, without root. A
// machine with neither has no power profile row.
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "power_governor.hpp"
#include "root_helper.hpp"
#include "runner.hpp"

namespace opensu::host {

/// The step between balanced and performance, by the kernel's name for such a one.
inline constexpr const char* balancedPlus = "balanced-performance";

/// One power limit in force, as the firmware or the power daemon holds it now.
struct PowerLimit {
    /// What it limits: "sustained", "slow", "fast", or "limit" for a daemon's one figure.
    std::string name;
    int watts{};

    bool operator==(const PowerLimit&) const = default;
};

struct PowerProfileState {
    /// The profile in force and the ones to choose from (`quiet`, `balanced`, `balancedPlus`,
    /// `performance`).
    std::string profile;
    std::vector<std::string> profiles;
    /// Whether the root helper sets them: not on this machine, wanted and not installed, from an
    /// openSU before this one, which cannot hold the boosts by themselves, or this openSU's.
    enum class Helper : std::uint8_t { Unused, Wanted, Older, Installed } helper{Helper::Unused};
    /// The limits in force, whoever set them; one the machine does not have is left out.
    std::vector<PowerLimit> limits;
    /// What `PowerProfiles::hold` takes now; nothing where the machine gives no range.
    std::optional<PowerRange> range;

    bool operator==(const PowerProfileState&) const = default;
};

class PowerProfiles {
  public:
    virtual ~PowerProfiles() = default;

    /// The profiles now, or nothing when they cannot be read.
    [[nodiscard]] virtual std::optional<PowerProfileState> read() = 0;
    /// Puts `profile` in force; empty when done, else why not.
    virtual std::string set(const std::string& profile) = 0;
    /// Puts `profile`, the player's pick, back in force where the firmware dropped its limits;
    /// empty when it holds or the machine keeps it by itself, else why not.
    virtual std::string keep(const std::string& /*profile*/) {
        return {};
    }
    /// Holds the chip at `watts`, boosts included where the machine can, kept within
    /// `PowerProfileState::range`, on the platform's Balanced. Changes nothing while it already
    /// holds. Empty when done, else why not.
    virtual std::string hold(int watts) = 0;
    /// Puts `profile` in force with its boosts, and its sustained limit where that is higher, held
    /// to `most` watts. Changes nothing while it already holds. Empty when done, else why not.
    virtual std::string limit(const std::string& profile, int most) = 0;
};

/// The power limit `profile` gives within `minWatts`..`maxWatts`: a third of the most for quiet,
/// half for balanced, three quarters for `balancedPlus`, all of it for performance.
[[nodiscard]] int profileWatts(const std::string& profile, int minWatts, int maxWatts);

/// PowerStation's profiles for the first GPU that has a power limit, or null when it has none.
[[nodiscard]] std::unique_ptr<PowerProfiles> makePowerStationProfiles(Runner run);

/// The platform profile and ASUS armoury limits under `sysRoot` (`/sys`) through `helper` once it
/// is installed, `fallback` (PowerStation's, or null) until then; `fallback` itself where `sysRoot`
/// has no armoury limits. `helper` outlives it.
[[nodiscard]] std::unique_ptr<PowerProfiles>
withArmouryLimits(RootHelper& helper, const std::filesystem::path& sysRoot,
                  std::unique_ptr<PowerProfiles> fallback);

/// Wraps `inner` so reads pass and changes are refused with `reason`; for hidden runs.
[[nodiscard]] std::unique_ptr<PowerProfiles>
makeReadOnlyPowerProfiles(std::unique_ptr<PowerProfiles> inner, std::string reason);

} // namespace opensu::host
