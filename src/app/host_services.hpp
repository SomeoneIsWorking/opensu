// host_services — the machine's own services the shell reaches: power (logind), session mode
// (SDDM), Bluetooth (BlueZ), the backlight, the power profile, the stick lights' helper and
// openSU's own polkit agent, the screens, the sleep block, the desktop's idle state and telling it
// of pad input, idle dimming and sleep in openSU's own session, and Wi-Fi (NetworkManager). One
// place decides what a hidden run may touch: it may read the Bluetooth and Wi-Fi state, the
// brightness, whether session mode or the lights' helper is installed, the power profile and the
// screens, and it never sleeps, restarts, shuts down, installs or switches session mode, installs
// or runs the lights' helper, keeps the machine awake, tells the desktop of pads, scans, pairs,
// connects, forgets, changes Wi-Fi, writes a brightness or a power profile, or switches the screen.
#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

#include "config/config.hpp"
#include "host/backlight.hpp"
#include "host/bluetooth.hpp"
#include "host/desktop_activity.hpp"
#include "host/desktop_idle.hpp"
#include "host/desktop_notices.hpp"
#include "host/file_requests.hpp"
#include "host/idle_sleep.hpp"
#include "host/logind_block.hpp"
#include "host/performance_sensors.hpp"
#include "host/polkit_agent.hpp"
#include "host/power.hpp"
#include "host/power_profiles.hpp"
#include "host/root_helper.hpp"
#include "host/runner.hpp"
#include "host/screens.hpp"
#include "host/session_mode.hpp"
#include "host/wifi_networks.hpp"
#include "launch/containment.hpp"
#include "tv/television.hpp"

namespace opensu::app {

/// What a hidden run answers when asked to change the machine or what openSU installs.
inline constexpr std::string_view hiddenRunRefusal = "changes are off in a hidden run";

struct HostServices {
    std::unique_ptr<host::Power> power;
    /// Starts the system's own programs; empty off Linux and in services made `over` fakes.
    host::Spawner spawn;
    /// Installing session mode and switching between it and the desktop.
    std::unique_ptr<host::SessionMode> session;
    std::unique_ptr<host::Bluetooth> bluetooth;
    /// Wi-Fi through NetworkManager; null off Linux.
    std::unique_ptr<host::WifiNetworks> wifi;
    /// Null on a machine without a backlight device.
    std::unique_ptr<host::Backlight> backlight;
    /// What needs root on a handheld: the stick lights' colour and the power limits; null off
    /// Linux.
    std::unique_ptr<host::RootHelper> rootHelper;
    /// The power profile; null on a machine without PowerStation or the armoury limits.
    std::unique_ptr<host::PowerProfiles> powerProfiles;
    /// What the machine runs at now; null off Linux and on a machine without the sensors.
    std::unique_ptr<host::PerformanceSensors> sensors;
    /// The agent polkit asks for what openSU's children start through pkexec; null where
    /// there is no polkit, and in services made `over` fakes.
    std::unique_ptr<host::PolkitAgent> polkit;
    /// The screens openSU can be shown on, through the desktop's display settings; null off
    /// Linux and in services made `over` fakes.
    std::unique_ptr<host::Screens> screens;
    /// The TV reached over the network; null in a hidden run and off Linux.
    std::unique_ptr<tv::Television> television;
    /// Keeps the machine awake while it hosts games for other devices or the player says so; null
    /// off Linux, in a hidden run and in services made `over` fakes.
    std::unique_ptr<host::Block> sleep;
    /// Keeps the system from the power button while a press only lights the screen; null but in
    /// openSU's own session.
    std::unique_ptr<host::Block> powerButton;
    /// Whether the player is away by the desktop's reckoning; null off a Wayland desktop that
    /// tells it, and in services made `over` fakes.
    std::unique_ptr<host::DesktopIdle> idle;
    /// Dims the screen and sleeps when the player is away in openSU's own session, where no
    /// desktop does; null on a desktop, in a hidden run and in services made `over` fakes.
    std::unique_ptr<host::IdleSleep> idleSleep;
    /// Tells the desktop the player is there while they use a pad; null off Linux, without a
    /// session bus, in a hidden run and in services made `over` fakes.
    std::unique_ptr<host::DesktopActivity> activity;
    /// Notifications on the desktop; null off Linux, without a session bus, in openSU's own
    /// session, in a hidden run and in services made `over` fakes.
    std::unique_ptr<host::DesktopNotices> notices;

    /// The files programs ask for: Windows games' on Linux and Android, and on Linux what comes
    /// over the session bus (`session_file_requests`), in a hidden run only when it asks for that
    /// (`Config::testedFileRequests`); null elsewhere.
    std::unique_ptr<host::FileRequests> fileRequests;

    /// The real services for this machine; with `hidden` they can be read but not changed;
    /// `loginSession` when openSU is the login session (`--session`); `containment` holds what
    /// they keep running.
    [[nodiscard]] static HostServices detect(const config::Config& config, bool hidden,
                                             bool loginSession, launch::Containment containment);
    /// Where session mode is for the openSU `config` describes: the program its entry starts,
    /// the root step staged under the runtime dir, pkexec from PATH, a test run's stand-ins for
    /// the root step and for the root session mode is looked for under.
    [[nodiscard]] static host::SessionPaths sessionPaths(const config::Config& config);
    /// `opensu --switch-to-session`: selects openSU's session for the next login and ends the
    /// desktop's. Empty when done, else why not.
    [[nodiscard]] static std::string switchToSession(const config::Config& config);

    /// Where the stick lights' helper is: its root step staged under the runtime dir, pkexec from
    /// PATH and a test run's stand-in for the root step.
    [[nodiscard]] static host::RootHelperPaths rootHelperPaths(const config::Config& config);

    /// The services over `run` and `spawn`, with the backlight under `backlightRoot`, session mode
    /// found by `paths` and the lights' helper by `lights`.
    [[nodiscard]] static HostServices over(const host::Runner& run, const host::Spawner& spawn,
                                           const std::filesystem::path& sysRoot, bool hidden,
                                           host::SessionPaths paths = {},
                                           host::RootHelperPaths helper = {});
};

} // namespace opensu::app
