// epic_plugin — the program as an openSU program plugin: the account's games listed, and the
// player signed in and out.
#pragma once

#include <filesystem>

#include "hosts.hpp"
#include "web_client.hpp"

namespace opensu::epic {

/// Answers openSU on stdin and stdout until it leaves, keeping what it knows in `data`; the exit
/// status.
[[nodiscard]] int answerOpensu(const Hosts& hosts, const net::WebClient& web,
                               const std::filesystem::path& data);

} // namespace opensu::epic
