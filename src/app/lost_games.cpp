#include "lost_games.hpp"

#include <chrono>

namespace opensu::app {
namespace {

constexpr std::chrono::seconds cardHold{12};

} // namespace

void LostGames::leaving(const std::string& id, std::string device) {
    leaving_.insert_or_assign(id, std::move(device));
}

std::optional<std::string> LostGames::take(const std::string& id) {
    auto node = leaving_.extract(id);
    return node.empty() ? std::nullopt : std::optional{std::move(node.mapped())};
}

void LostGames::ended(const std::string& title, const std::string& device, End end,
                      std::uint64_t inputs) {
    const std::string text = std::string{end == End::Suspended ? "Suspended" : "Closed"} +
                             ": the connection to " + device + " was lost";
    hooks_.tellDesktop(title, text);
    waiting_.push_back(ui::Notice{.heading = "Remote play",
                                  .title = title,
                                  .text = text,
                                  .icon = ui::Icon::Monitor,
                                  .subject = "lost " + title,
                                  .hold = cardHold});
    inputs_ = inputs;
}

void LostGames::service(std::uint64_t inputs) {
    if (waiting_.empty() || inputs == inputs_) {
        return;
    }
    for (ui::Notice& notice : std::exchange(waiting_, {})) {
        hooks_.show(std::move(notice));
    }
}

} // namespace opensu::app
