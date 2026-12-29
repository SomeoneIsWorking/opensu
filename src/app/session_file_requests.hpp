// session_file_requests — what programs ask for over the session bus where openSU answers: its side
// on that bus and the program that brings the requests there, kept running. In openSU's own session
// that is the desktop portal, which openSU starts (`session::PortalFrontend`); on a desktop it is
// the bus openSU gives its games (`session::GameBus`). Linux only.
#pragma once

#include <memory>

#include "config/config.hpp"
#include "host/file_requests.hpp"
#include "launch/containment.hpp"

namespace opensu::app {

/// Through the session's portal; null, with the reason logged, without a session bus or an
/// installed xdg-desktop-portal. `replaces` as `session::PortalFrontend::Options` has it.
[[nodiscard]] std::unique_ptr<host::FileRequests>
openSessionFileRequests(const config::Config& config, launch::Containment containment,
                        bool replaces);

/// From the games openSU starts on a desktop; null, with the reason logged, without a session bus
/// or openSU's xdg-dbus-proxy.
[[nodiscard]] std::unique_ptr<host::FileRequests>
openGameFileRequests(const config::Config& config, launch::Containment containment);

} // namespace opensu::app
