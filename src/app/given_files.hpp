// given_files — the files a host's port gives for its online game (`lan::wire::Given`), taken here
// once the player agreed: listed over the sealed link, imported like a ROM (`lan::RomImport`: each
// checked by its hash, shown in Downloads, one that is here already left) into the folder kept for
// the game, whose other files go. One game at a time; main loop only.
#pragma once

#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "lan/peer_book.hpp"
#include "lan/rom_import.hpp"
#include "lan/wire.hpp"

namespace opensu::app {

class GivenFiles {
  public:
    using Files = std::vector<lan::wire::RomFile>;
    struct Hooks {
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// Asks the paired openSU `peerId` for the files under `id`, answered off the loop; false
        /// when it cannot be asked now.
        std::function<bool(const std::string& peerId, const std::string& id,
                           std::function<void(std::optional<Files>, std::string)> answer)>
            list;
        /// Imports `item`; false while LAN is off.
        std::function<bool(lan::RomImport::Item item)> fetch;
        /// How import `id` stands; nothing when it was cancelled.
        std::function<std::optional<lan::RomImport::Progress>(const std::string& id)> progress;
    };

    explicit GivenFiles(Hooks hooks) : hooks_{std::move(hooks)} {
    }

    /// What to take, and where: into the folder `name` of `folder`.
    struct Order {
        lan::Peer host;
        lan::wire::Given given;
        std::string title;
        std::filesystem::path folder;
        std::string name;
        /// Those that run there run here too.
        bool programs{false};
        /// Called with that folder once they all are in it.
        std::function<void(const std::filesystem::path& folder)> here;
    };

    /// One under way before is left.
    void take(Order order);
    void service();

  private:
    using Clock = std::chrono::steady_clock;
    struct Taking {
        Order order;
        Clock::time_point since;
        bool asked{false};
        /// The import it became.
        std::string importId{};
    };
    /// Outlives this for a call still under way.
    struct Answer {
        std::mutex mutex;
        std::optional<std::pair<std::optional<Files>, std::string>> got;
    };

    void ask(Taking& taking);
    void bring(Taking& taking, const Files& files);
    void fail(const Taking& taking, const std::string& why);

    Hooks hooks_;
    std::optional<Taking> taking_;
    std::shared_ptr<Answer> answer_;
};

} // namespace opensu::app
