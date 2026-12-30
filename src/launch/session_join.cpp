#include "session_join.hpp"

#include <chrono>
#include <fstream>
#include <system_error>
#include <utility>

namespace opensu::launch {

bool SessionJoin::open(std::filesystem::path gate) {
    gate_ = std::move(gate);
    stop_ = std::stop_source{};
    return std::ofstream{gate_, std::ios::trunc}.good();
}

void SessionJoin::begin(SharedSessions& sessions, const library::SharedSession& place) {
    sessions_ = &sessions;
    place_ = &place;
    joined_ =
        std::async(std::launch::async, [&sessions, &place, gate = gate_, stop = stop_.get_token()] {
            std::string failure;
            const bool up = sessions.join(place, failure, stop);
            std::ofstream{gate} << (up ? "up\n" : "failed\n");
            return up ? std::string{} : failure;
        }).share();
}

bool SessionJoin::pending() const {
    return joined_.valid() &&
           joined_.wait_for(std::chrono::seconds{0}) != std::future_status::ready;
}

std::string SessionJoin::failure() const {
    return joined_.valid() && !pending() ? joined_.get() : std::string{};
}

void SessionJoin::giveUp() {
    stop_.request_stop();
}

void SessionJoin::end() {
    if (joined_.valid()) {
        giveUp();
        if (joined_.get().empty()) {
            sessions_->leave(*place_);
        }
        joined_ = {};
    }
    if (!gate_.empty()) {
        std::error_code error;
        std::filesystem::remove(gate_, error);
        gate_.clear();
    }
}

} // namespace opensu::launch
