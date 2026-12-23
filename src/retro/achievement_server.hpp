// achievement_server — rcheevos' requests to RetroAchievements, made one after another on a thread
// of its own; each answer is handed back on the frame loop.
#pragma once

#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include "net/web_client.hpp"

namespace opensu::retro {

class AchievementServer {
  public:
    struct Answer {
        /// The HTTP status; 0 when none came, `body` then saying why.
        long status{0};
        std::string body;
    };
    using Done = std::function<void(const Answer& answer)>;

    /// `userAgent` names openSU to the server, which refuses unlocks from a nameless one.
    explicit AchievementServer(std::string userAgent);
    ~AchievementServer();
    AchievementServer(const AchievementServer&) = delete;
    AchievementServer& operator=(const AchievementServer&) = delete;
    AchievementServer(AchievementServer&&) = delete;
    AchievementServer& operator=(AchievementServer&&) = delete;

    /// Posts `form` to `url`, a GET when it is empty; `done` is called from `deliver`.
    void ask(std::string url, std::string form, std::string contentType, Done done);
    /// Hands back the answers that came. Frame loop only.
    void deliver();
    /// Delivers until every request is answered or `limit` is over; the rest are ended and answered
    /// as not reached. Frame loop only, as the game ends.
    void finish(std::chrono::milliseconds limit);

  private:
    struct Request {
        std::string url;
        std::string form;
        std::string contentType;
        Done done;
    };
    struct Answered {
        Done done;
        Answer answer;
    };

    void run(const std::stop_token& stop);
    [[nodiscard]] Answer send(const std::stop_token& stop, const Request& request) const;

    std::string userAgent_;
    net::WebClient web_;
    std::mutex mutex_;
    std::condition_variable_any wake_;
    std::condition_variable answeredOne_;
    std::deque<Request> queue_;
    std::vector<Answered> answered_;
    bool asking_{false};
    /// Last, so it stops before anything it uses goes.
    std::jthread thread_;
};

} // namespace opensu::retro
