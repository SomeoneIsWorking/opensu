// portal_frontend — the desktop portal of openSU's own session. Programs ask
// `org.freedesktop.portal.Desktop` for a file; the system's xdg-desktop-portal serves that name but
// starts by itself only on a desktop, so openSU starts it, told that the desktop is openSU
// (`assets/portal`), and starts it again when it ends. Its answers come from openSU
// (`host::FileRequests`).
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "kept_program.hpp"

namespace opensu::session {

/// The system's xdg-desktop-portal, as its D-Bus service file in one of `dataDirs` names it; empty
/// when it is not installed.
[[nodiscard]] std::filesystem::path
installedPortal(const std::vector<std::filesystem::path>& dataDirs);

class PortalFrontend {
  public:
    struct Options {
        std::filesystem::path program;
        /// The folder whose `xdg-desktop-portal` names openSU as the one that answers.
        std::filesystem::path configuration;
        /// The system's data folders, read after it.
        std::vector<std::filesystem::path> dataDirs;
        /// The group it runs in.
        std::string group;
        launch::Containment containment{};
        /// Takes the name from a portal the last desktop left running; only the login session may.
        bool replaces{false};
        std::filesystem::path output;
    };

    explicit PortalFrontend(const Options& options);

    /// Starts it, and starts it again once it has ended; each turn of the loop.
    void service(KeptProgram::Clock::time_point now) {
        kept_.service(now);
    }

  private:
    KeptProgram kept_;
};

} // namespace opensu::session
