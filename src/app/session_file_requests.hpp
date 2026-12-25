// session_file_requests — the desktop portal where openSU answers it: openSU's side on the session
// bus (`host::serveFileRequests`) and the portal programs ask (`session::PortalFrontend`), started
// once openSU's side is there. Linux only.
#pragma once

#include <memory>

#include "config/config.hpp"
#include "host/file_requests.hpp"
#include "launch/containment.hpp"

namespace opensu::app {

/// Both sides; null, with the reason logged, without a session bus or an installed
/// xdg-desktop-portal. `replaces` as `session::PortalFrontend::Options` has it.
[[nodiscard]] std::unique_ptr<host::FileRequests>
openSessionFileRequests(const config::Config& config, launch::Containment containment,
                        bool replaces);

} // namespace opensu::app
