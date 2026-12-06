// power_profiles — the handheld's power profile (Quiet, Balanced, Performance) and its share of the
// processor's power limit. Where the ASUS armoury firmware attributes are (the ROG Ally), Painted
// Wall's root helper sets the platform profile and the limits itself once it is installed; until
// then, and on other handhelds, PowerStation (ShadowBlip's power daemon on Bazzite, ChimeraOS and
// the like) does, without root. A machine with neither has no power profile row.
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "root_helper.hpp"
#include "runner.hpp"

namespace paintedwall::host {

/// One power limit in force, as the firmware or the power daemon holds it now.
struct PowerLimit {
    /// What it limits: "sustained", "slow", "fast", or "limit" for a daemon's one figure.
    std::string name;
    int watts{};

    bool operator==(const PowerLimit&) const = default;
};

struct PowerProfileState {
    /// The profile in force and the ones to choose from (`quiet`, `balanced`, `performance`).
    std::string profile;
    std::vector<std::string> profiles;
    /// Whether the root helper sets them: not on this machine, wanted and not installed, or
    /// installed.
    enum class Helper : std::uint8_t { Unused, Wanted, Installed } helper{Helper::Unused};
    /// The limits in force, whoever set them; one the machine does not have is left out.
    std::vector<PowerLimit> limits;
};

class PowerProfiles {
  public:
    virtual ~PowerProfiles() = default;

    /// The profiles now, or nothing when they cannot be read.
    [[nodiscard]] virtual std::optional<PowerProfileState> read() = 0;
    /// Puts `profile` in force; empty when done, else why not.
    virtual std::string set(const std::string& profile) = 0;
};

/// The power limit `profile` gives within `minWatts`..`maxWatts`: a third of the most for quiet,
/// half for balanced, all of it for performance.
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

} // namespace paintedwall::host
