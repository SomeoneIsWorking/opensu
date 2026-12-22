// install_shelf — the store games this openSU could install and has not, as a paired peer let
// control games here is given them (`GET /lan/installs`). They are many times the installed ones,
// so they stay out of the shared listing, which carries only their `revision`; their covers are
// looked at when the list is asked for. Safe from any thread.
#pragma once

#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "library/game.hpp"
#include "wire.hpp"

namespace opensu::lan {

class InstallShelf {
  public:
    /// Offers `games` from now on; whether the list changed.
    bool share(const std::vector<library::Game>& games);

    /// Changes whenever the list does; never empty.
    [[nodiscard]] std::string revision() const;
    [[nodiscard]] wire::Listing listing();
    /// The cover `token` of the last `listing` stands for; nothing for another.
    [[nodiscard]] std::optional<std::filesystem::path> cover(std::string_view token) const;

  private:
    struct Offer {
        wire::ListedGame listed;
        std::filesystem::path cover;

        bool operator==(const Offer&) const = default;
    };

    mutable std::mutex mutex_;
    std::vector<Offer> offers_;
    std::string revision_{"none"};
    std::map<std::string, std::filesystem::path, std::less<>> covers_;
};

} // namespace opensu::lan
