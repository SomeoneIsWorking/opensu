// game_page — finds out what the page beside Split's list says of a game beyond its tile
// (`ui::GamePageFacts`): at once whether it is a favourite and has settings, and once the focus has
// rested on it, its other versions, how large it is and what saves it has. Files are measured on a
// worker, for the game asked for last only; each game's once a run and build.
#pragma once

#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include "library/game.hpp"
#include "library/game_saves.hpp"
#include "observe/observable.hpp"
#include "ui/game_page_facts.hpp"

namespace opensu::app {

class GamePage {
  public:
    using Clock = std::chrono::steady_clock;
    /// Reads a game's saves, on the thread that calls it.
    using SavesRead = std::function<std::vector<library::saves::EmulatorSaves>()>;

    struct Hooks {
        /// The game with an id as its source lists it; null when gone.
        std::function<const library::Game*(const std::string& id)> game;
        std::function<bool(const library::Game&)> favourite;
        std::function<bool(const library::Game&)> settings;
        /// Every version of the game on offer, itself too.
        std::function<std::vector<library::Game>(const library::Game&)> versions;
        /// Whether openSU finds the game's saves here.
        std::function<bool(const library::Game&)> keepsSaves;
        std::function<SavesRead(const library::Game&)> saves;
        /// The games a folder lists, with the covers on disk.
        std::function<std::vector<library::Game>(const library::Folder&)> inside;
    };

    /// How long the focus rests on a game before the rest of its page is found out.
    static constexpr std::chrono::milliseconds rest{200};

    explicit GamePage(Hooks hooks);
    GamePage(const GamePage&) = delete;
    GamePage& operator=(const GamePage&) = delete;
    GamePage(GamePage&&) = delete;
    GamePage& operator=(GamePage&&) = delete;
    ~GamePage();

    /// Answers what `asks` asks from now on.
    void follow(const observe::Observable<ui::PageAsk>& asks);
    [[nodiscard]] const observe::Observable<ui::GamePageFacts>& facts() const noexcept {
        return facts_;
    }
    /// Starts what has rested long enough and takes what the worker finished.
    void service(Clock::time_point now);

  private:
    /// What the worker reads.
    struct Job {
        std::string gameId;
        /// The folder or file measured; empty for none.
        std::filesystem::path measured;
        /// What the size is kept under (`sizes_`).
        std::string sizeKey;
        SavesRead saves;
    };
    struct Done {
        std::string gameId;
        std::string sizeKey;
        std::optional<std::string> size;
        std::optional<std::string> saves;
    };

    void answer(const ui::PageAsk& ask);
    void findOut();
    void take(Done done);
    void work(const std::stop_token& stop);

    Hooks hooks_;
    observe::Observable<ui::GamePageFacts> facts_;
    observe::Subscription asking_;
    /// When the game asked for last is looked into; nothing once it was.
    std::optional<Clock::time_point> due_;
    std::map<std::string, std::string> sizes_;

    std::mutex mutex_;
    std::condition_variable_any wake_;
    std::optional<Job> job_;
    std::optional<Done> done_;
    /// Ends the measuring under way when another game is asked for.
    std::stop_source measuring_;
    /// Last, so it stops before anything it writes is destroyed.
    std::jthread worker_;
};

} // namespace opensu::app
