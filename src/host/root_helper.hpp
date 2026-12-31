// root_helper — what openSU does as root on a handheld, through one root-owned helper
// (`packaging/opensu-root-helper.sh`): the stick lights' colour where the kernel's LED class
// cannot carry it (the ROG Ally's driver caps each packed zone at 255), the platform profile and
// ASUS armoury power limits, whether the machine takes remote logins, and whether its Wi-Fi looks
// for other access points while it is connected. One root step installs it with a sudoers rule that
// lets the user run that helper and nothing else, and openSU runs it through `sudo -n`.
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "root_install.hpp"
#include "runner.hpp"

namespace opensu::host {

/// Where the installer puts the helper, and what its sudoers rule is called.
inline constexpr const char* rootHelperPath = "/usr/local/libexec/opensu-root-helper";
inline constexpr const char* rootHelperRulePath = "/etc/sudoers.d/zz-opensu-root-helper";

/// Where openSU OS's image carries the helper of its own openSU.
inline constexpr const char* imageRootHelperPath = "/usr/libexec/opensu-root-helper";

struct RootHelperPaths {
    std::filesystem::path helper{rootHelperPath};
    std::filesystem::path imageHelper{imageRootHelperPath};
    /// Where the root step's files are put together: `<runtime dir>/root-helper-install`.
    std::filesystem::path stage;
    /// polkit's pkexec, as found on PATH; empty when there is none.
    std::filesystem::path pkexec;
    /// What pkexec runs in place of the installer, for a test run; empty for the installer.
    std::filesystem::path rootStepStandIn;
};

/// The root step that installs the helper and its sudoers rule, staged in `paths.stage`.
[[nodiscard]] RootStepPlan rootHelperInstallPlan(const RootHelperPaths& paths);

/// Installed when the helper in place is the one this openSU carries; an older one still runs
/// what it knew, and installing again replaces it.
class RootHelper : public RootInstall {
  public:
    /// Whether a helper of any version is in place.
    [[nodiscard]] virtual bool runs() const = 0;
    /// Which helper this openSU carries: another one's text gives another version.
    [[nodiscard]] virtual std::string version() const = 0;
    /// Sets every stick ring to `rgb` (0xRRGGBB; 0 turns them off). Empty when done, else why not.
    virtual std::string ringLights(std::uint32_t rgb) = 0;
    /// The controller's own rainbow at `level`, 1 to 3. Empty when done, else why not.
    virtual std::string rainbow(int level) = 0;
    /// The platform profile `profile` with a sustained power limit of `watts`, its short boosts
    /// no higher than `most` where one is given, which only the helper of this openSU takes.
    /// Empty when done.
    virtual std::string power(const std::string& profile, int watts, std::optional<int> most) = 0;
    /// Lets the machine take remote logins as it did before, or stops them and ends those open.
    /// It waits for the services. Empty when done.
    virtual std::string remoteLogins(bool allowed) = 0;
    /// Lets the Wi-Fi in use look for other access points as it did before, or keeps it on its own
    /// channel. A machine without Wi-Fi has nothing to do. Empty when done.
    virtual std::string wifiScans(bool allowed) = 0;
};

/// The helper over `run`: pkexec to install it, `sudo -n` to run it.
[[nodiscard]] std::unique_ptr<RootHelper> makeSudoRootHelper(Runner run, RootHelperPaths paths);

/// `inner` for reading whether it is installed; installing and running refuse with `reason`, unless
/// the root step is a stand-in, which installs nothing and runs. For hidden runs.
[[nodiscard]] std::unique_ptr<RootHelper>
makeReadOnlyRootHelper(std::unique_ptr<RootHelper> inner, std::string reason, bool standInStep);

} // namespace opensu::host
