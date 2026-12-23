#include "player_profiles.hpp"

#include <array>
#include <chrono>
#include <system_error>
#include <utility>

#include "library/save_copy.hpp"
#include "lucent/log.h"
#include "profiles/save_move.hpp"
#include "retro/save_paths.hpp"

namespace opensu::app {

PlayerProfiles::PlayerProfiles(const PlayerFiles& files, std::filesystem::path runnerSaves)
    : book_{files.profilesFile()}, runnerSaves_{std::move(runnerSaves)},
      stateDir_{files.stateDir()}, seen_{book_.changes()}, kept_{book_.kept()} {
    try {
        static_cast<void>(
            profiles::moveIntoProfile(profiles::SaveMove{.saves = runnerSaves_,
                                                         .state = files.stateDir(),
                                                         .versions = files.saveVersionsFile()},
                                      book_.first().id, std::chrono::system_clock::now()));
    } catch (const std::filesystem::filesystem_error& failure) {
        moveProblem_ = failure.what();
        lucent::error("profiles",
                      "the saves from before profiles cannot all be moved into {}'s: {}",
                      book_.first().name, moveProblem_);
    }
}

bool PlayerProfiles::become(const std::string& id, const std::string& theirs,
                            const std::string& peer, std::string& error) {
    const std::array<std::pair<std::filesystem::path, std::filesystem::path>, 2> folders{{
        {retro::profileSaveFolder(runnerSaves_, id),
         retro::profileSaveFolder(runnerSaves_, theirs)},
        {library::saves::profileBackups(stateDir_, id),
         library::saves::profileBackups(stateDir_, theirs)},
    }};
    std::size_t moved = 0;
    std::error_code failed;
    for (const auto& [from, to] : folders) {
        std::error_code missing;
        if (std::filesystem::exists(from, missing)) {
            if (std::filesystem::exists(to, missing)) {
                failed = std::make_error_code(std::errc::file_exists);
            } else {
                std::filesystem::rename(from, to, failed);
            }
        }
        if (failed) {
            break;
        }
        ++moved;
    }
    if (!failed && book_.become(id, {.id = theirs, .peer = peer}, error)) {
        return true;
    }
    if (failed) {
        error = "its saves cannot be moved: " + failed.message();
    }
    for (std::size_t i = moved; i-- > 0;) {
        std::error_code back;
        if (std::filesystem::exists(folders.at(i).second, back)) {
            std::filesystem::rename(folders.at(i).second, folders.at(i).first, back);
        }
        if (back) {
            lucent::error("profiles", "{} cannot go back to {}: {}", folders.at(i).second.string(),
                          folders.at(i).first.string(), back.message());
        }
    }
    return false;
}

void PlayerProfiles::service() {
    const std::uint64_t changes = book_.changes();
    if (changes != seen_) {
        seen_ = changes;
        kept_.set(book_.kept());
    }
}

} // namespace opensu::app
