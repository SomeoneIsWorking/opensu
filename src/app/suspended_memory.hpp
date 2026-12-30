// suspended_memory — the memory of suspended games out of the machine's way: moved to swap once a
// game has been suspended a while (`launch::moveOut`), each on a thread of its own that stops when
// the game goes on. Main loop only.
#pragma once

#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace opensu::app {

class SuspendedMemory {
  public:
    using Clock = std::chrono::steady_clock;
    /// A player who comes right back finds the game in memory.
    static constexpr std::chrono::seconds patience{20};

    struct Game {
        std::string id;
        std::string title;
    };
    /// The cgroup folder of the game `id`'s scope; empty when it has none.
    using Folder = std::function<std::filesystem::path(const std::string& id)>;

    explicit SuspendedMemory(Folder folder) : folder_{std::move(folder)} {
    }

    /// The games suspended now.
    void follow(const std::vector<Game>& suspended, Clock::time_point now);

  private:
    struct Waiting {
        Clock::time_point since;
        /// Empty until its memory's turn came.
        std::jthread mover;
        bool moved{false};
    };

    Folder folder_;
    std::map<std::string, Waiting> waiting_;
};

} // namespace opensu::app
