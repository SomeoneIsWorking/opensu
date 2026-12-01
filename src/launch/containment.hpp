// containment — what holds a program a ProcessLauncher starts and everything it starts, chosen
// once per Painted Wall process by its entry point: `containment_linux.cpp` on Linux,
// `containment_platform.cpp` elsewhere.
#pragma once

#include <cstdint>

namespace paintedwall::launch {

enum class Containment : std::uint8_t {
    /// A transient systemd user scope: Linux with a user manager that systemd-run reaches.
    systemdScope,
    /// A keeper process of Painted Wall's per launch, the child subreaper of the program's tree:
    /// Linux without a user manager systemd-run reaches.
    keeper,
    /// The OS's own group: a Job Object on Windows, a process group on macOS, an intent on
    /// Android.
    platform,
};

/// The containment this process's launchers use, logged with the reason it was chosen.
[[nodiscard]] Containment chooseContainment();

} // namespace paintedwall::launch
