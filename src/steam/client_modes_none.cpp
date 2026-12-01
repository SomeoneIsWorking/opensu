#include "client_modes.hpp"

namespace paintedwall::steam {

/// No Steam client runs here (Android).
std::span<const Client::Mode> clientModes() noexcept {
    return {};
}

} // namespace paintedwall::steam
