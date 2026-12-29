// epic_plugin — the program as an openSU program plugin: the account's games listed, and the
// player signed in and out.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "hosts.hpp"
#include "web_client.hpp"

namespace opensu::epic {

struct Folders {
    /// Where the plugin keeps what it knows.
    std::filesystem::path data;
    /// legendary's, whose games it takes over; it need not be there.
    std::filesystem::path legendary;
    /// Another program's legendary folder, whose sign-in the player can go on with.
    struct Other {
        std::string program;
        std::filesystem::path legendary;
    };
    std::vector<Other> others{};
};

/// Answers openSU on stdin and stdout until it leaves; the exit status.
[[nodiscard]] int answerOpensu(const Hosts& hosts, const net::WebClient& web,
                               const Folders& folders);

} // namespace opensu::epic
