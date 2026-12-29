// game_bus — the session bus the games openSU starts on a desktop are given: the desktop's own
// through openSU's xdg-dbus-proxy, which sends what they ask the desktop portal's file chooser to
// openSU instead (`host::serveGameFileRequests`) and passes everything else. The desktop's portal
// and the programs openSU did not start are untouched, and with openSU's side gone the desktop
// answers.
#pragma once

#include <filesystem>
#include <string>

#include "kept_program.hpp"

namespace opensu::session {

class GameBus {
  public:
    struct Options {
        /// openSU's xdg-dbus-proxy.
        std::filesystem::path proxy;
        /// The desktop's bus, a D-Bus address.
        std::string desktopBus;
        /// Where games reach theirs.
        std::filesystem::path socket;
        /// The bus name that answers for files.
        std::string files;
        std::string group;
        launch::Containment containment{};
        std::filesystem::path output;
    };

    explicit GameBus(const Options& options);

    /// Keeps it running; each turn of the loop.
    void service(KeptProgram::Clock::time_point now) {
        kept_.service(now);
    }
    /// Its D-Bus address; empty while it does not run.
    [[nodiscard]] std::string address() const;

  private:
    std::filesystem::path socket_;
    KeptProgram kept_;
};

} // namespace opensu::session
