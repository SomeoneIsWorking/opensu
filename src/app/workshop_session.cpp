#include "workshop_session.hpp"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <memory>
#include <utility>

#include "launch/conversation.hpp"

namespace opensu::app {
namespace {

/// How soon a line said while the session is quiet reaches it.
constexpr std::chrono::milliseconds lookEvery{50};
/// How long a session that ended its output, or was asked to leave, has to exit.
constexpr std::chrono::milliseconds leavesWithin{3000};

} // namespace

WorkshopSession::WorkshopSession(std::string program, std::vector<std::string> args)
    : worker_{[this, program = std::move(program),
               args = std::move(args)](const std::stop_token& stop) {
          run(stop, program, args);
      }} {
}

WorkshopSession::~WorkshopSession() {
    worker_.request_stop();
}

void WorkshopSession::say(std::string line) {
    const std::lock_guard lock{mutex_};
    said_.push_back(std::move(line));
}

std::vector<std::string> WorkshopSession::heard() {
    const std::lock_guard lock{mutex_};
    return std::exchange(heard_, {});
}

void WorkshopSession::leave() {
    worker_.request_stop();
}

std::optional<int> WorkshopSession::ended() const {
    const std::lock_guard lock{mutex_};
    return heard_.empty() ? status_ : std::nullopt;
}

void WorkshopSession::run(const std::stop_token& stop, const std::string& program,
                          const std::vector<std::string>& args) {
    std::optional<int> status;
    if (const std::unique_ptr<launch::Conversation> session =
            launch::Conversation::start(program, args)) {
        while (!stop.stop_requested() && !session->ended()) {
            std::vector<std::string> said;
            {
                const std::lock_guard lock{mutex_};
                said = std::exchange(said_, {});
            }
            for (const std::string& line : said) {
                static_cast<void>(session->say(line));
            }
            session->wait(lookEvery);
            std::vector<std::string> lines = session->heard();
            const std::lock_guard lock{mutex_};
            std::ranges::move(lines, std::back_inserter(heard_));
        }
        status = session->finish(leavesWithin);
    }
    const std::lock_guard lock{mutex_};
    status_ = status.value_or(-1);
}

} // namespace opensu::app
