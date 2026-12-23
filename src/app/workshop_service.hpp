// workshop_service — the one owner of `fumarole workshop session`: what the Workshop page asks and
// a launch's sync go through one session, so they cost one Steam sign-in, and it runs only while
// the page is open or items download. Each command's answer goes to who asked; what downloads for
// each app is its `Job`, which Downloads and the page show.
#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "downloads_board.hpp"
#include "fumarole_session.hpp"
#include "library/fumarole_workshop.hpp"
#include "observe/observable.hpp"

namespace opensu::app {

class WorkshopService {
  public:
    using Clock = std::chrono::steady_clock;
    /// What a command is answered with.
    using Answer =
        std::variant<library::fumarole::workshop::Items, library::fumarole::workshop::Changed,
                     library::fumarole::workshop::Error>;
    using Answered = std::function<void(const Answer&)>;

    /// How an app's items stand against its subscriptions.
    struct Job {
        /// Its folder is being brought to them.
        bool running{false};
        /// Told to stop: fumarole finishes the pieces under way first.
        bool stopping{false};
        /// Bytes came in this run or the last one, so Downloads lists it.
        bool fetched{false};
        std::optional<library::fumarole::workshop::Progress> progress{};
        /// How the last run ended.
        std::optional<library::fumarole::workshop::Synced> ended{};
        std::optional<Clock::time_point> endedAt{};

        [[nodiscard]] bool active() const noexcept {
            return running && !stopping;
        }
        bool operator==(const Job&) const = default;
    };
    using Jobs = std::map<std::uint32_t, Job>;

    /// Talks to `program`'s `workshop session`; `titleOf` is the title of a Steam app's game.
    WorkshopService(std::string program, std::function<std::string(std::uint32_t app)> titleOf);

    /// Asks `words`; `answered` hears the answer at a later `service`. A session that ends first
    /// answers with why, in the player's words.
    void ask(const std::vector<std::string>& words, Answered answered);
    /// Brings `app`'s items to its subscriptions; `jobs` says how it goes.
    void sync(std::uint32_t app);
    /// Ends the downloads under way; what they left goes on at the next sync.
    void stop();
    /// Whether the Workshop page is open, which keeps the session.
    void keep(bool open) noexcept {
        kept_ = open;
    }
    [[nodiscard]] const observe::Observable<Jobs>& jobs() const noexcept {
        return jobs_;
    }
    /// The jobs as Downloads lists them.
    [[nodiscard]] std::vector<CopyLook> downloads() const;
    /// Hands on what the session said, and lets it go when nothing needs it. Main loop only.
    void service();

  private:
    void hear(const std::string& line);
    /// Why a session that exited with `status` ended, for the player.
    [[nodiscard]] static std::string whyEnded(int status);
    void answer(const Answer& answer);
    void change(std::uint32_t app, const std::function<void(Job&)>& edit);
    [[nodiscard]] bool busy() const;
    void sessionEnded(int status);

    std::string program_;
    std::function<std::string(std::uint32_t)> titleOf_;
    std::unique_ptr<FumaroleSession> session_;
    /// Sessions asked to end, kept until they have.
    std::vector<std::unique_ptr<FumaroleSession>> leaving_;
    std::deque<Answered> waiting_;
    observe::Observable<Jobs> jobs_;
    bool kept_{false};
};

} // namespace opensu::app
