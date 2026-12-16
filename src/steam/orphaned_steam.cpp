#include "orphaned_steam.hpp"

#include <optional>
#include <thread>
#include <utility>

#include "launch/command.hpp"
#include "launch/procfs.hpp"
#include "launch/session_scopes.hpp"
#include "lucent/log.h"

namespace opensu::steam {
namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

/// The client's scope, then Isolated's Secret Service relay, in the order they are ended.
constexpr std::string_view suffixes[] = {"-steam.scope", "-steam-bus.scope"};
constexpr auto systemctlWait = std::chrono::seconds{30};
constexpr auto shutdownCommandWait = std::chrono::seconds{30};
constexpr auto scopePoll = std::chrono::milliseconds{200};

bool scopeActive(const std::string& unit) {
    return launch::runCommand("systemctl", {"--user", "is-active", "--quiet", unit},
                              systemctlWait) == 0;
}

} // namespace

OrphanedSteam::OrphanedSteam(const fs::path& home, std::string family)
    : desktop_{home}, scopes_{std::move(family)} {
}

std::vector<std::string> OrphanedSteam::find() const {
    std::vector<std::string> orphans;
    for (const std::string_view suffix : suffixes) {
        const std::vector<std::string> found = scopes_.find(suffix);
        orphans.insert(orphans.end(), found.begin(), found.end());
    }
    return orphans;
}

int OrphanedSteam::stop(const fs::path& steam, std::chrono::milliseconds wait) const {
    const std::vector<std::string> orphans = find();
    for (const std::string& unit : orphans) {
        lucent::warn("steam",
                     "ending {}, left behind by an earlier " OPENSU_DISPLAY_NAME " that died",
                     unit);
        const std::optional<launch::ProcessId> steamPid = desktop_.running();
        if (steamPid && launch::procfs::inUnit(*steamPid, unit)) {
            const auto asked =
                launch::runCommand(steam.string(), {"-shutdown"}, shutdownCommandWait);
            const Clock::time_point until = Clock::now() + wait;
            while (asked && scopeActive(unit) && Clock::now() < until) {
                std::this_thread::sleep_for(scopePoll);
            }
        }
        static_cast<void>(launch::stopScope(unit));
    }
    return static_cast<int>(orphans.size());
}

} // namespace opensu::steam
