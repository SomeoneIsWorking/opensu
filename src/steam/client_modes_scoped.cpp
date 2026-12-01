#include "client_modes.hpp"

#include <array>

namespace paintedwall::steam {
namespace {

constexpr std::array modes{Client::Mode::Normal, Client::Mode::Managed, Client::Mode::Isolated};

} // namespace

std::span<const Client::Mode> clientModes() noexcept {
    return modes;
}

} // namespace paintedwall::steam
