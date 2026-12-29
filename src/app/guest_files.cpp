#include "guest_files.hpp"

#include <utility>

#include "lucent/log.h"

namespace opensu::app {
namespace {

using Kind = lan::wire::FileStep::Kind;

void take(PathChoice& choice, const lan::wire::FileStep& step) {
    switch (step.kind) {
    case Kind::Show:
        break;
    case Kind::Enter:
        choice.enter(step.text);
        break;
    case Kind::Up:
        static_cast<void>(choice.up());
        break;
    case Kind::Place:
        choice.goTo(step.index);
        break;
    case Kind::Filter:
        choice.filterBy(step.index);
        break;
    case Kind::Pick:
        choice.pick(step.text);
        break;
    case Kind::Tick:
        choice.tick(step.text);
        break;
    case Kind::Submit:
        choice.type(step.text);
        choice.submitTyped();
        break;
    case Kind::Paste:
        choice.paste(step.text);
        break;
    case Kind::Take:
        if (choice.request().saveAs) {
            choice.nameIt(step.text);
        }
        choice.take();
        break;
    case Kind::Confirm:
        choice.confirm();
        break;
    case Kind::Cancel:
        choice.request().cancelled();
        break;
    }
}

} // namespace

void GuestFiles::begin(const std::string& peerId, std::uint64_t id, PathChoice::Request request) {
    // Both run inside `step`, which holds the mutex.
    request.done = [this](const PathChoice::Choice& choice) {
        held_->outcome = Outcome{.choice = choice};
    };
    request.cancelled = [this] {
        held_->outcome = Outcome{};
    };
    {
        const std::lock_guard lock{mutex_};
        held_ = Held{.to = peerId,
                     .id = id,
                     .choice = PathChoice{std::move(request)},
                     .outcome = std::nullopt};
    }
    unsent_.push_back({.to = peerId, .ask = {.request = id, .open = true}});
}

void GuestFiles::withdraw() {
    const std::lock_guard lock{mutex_};
    if (held_) {
        unsent_.push_back({.to = held_->to, .ask = {.request = held_->id, .open = false}});
        held_.reset();
    }
}

void GuestFiles::service() {
    if (unsent_.empty()) {
        return;
    }
    const Message& next = unsent_.front();
    const bool sent =
        pass_(next.to, next.ask, [news = news_, ask = next.ask](const std::string& why) {
            if (!ask.open) {
                return;
            }
            lucent::warn("remote", "a game's request for a file stays here: {}", why);
            const std::lock_guard lock{news->mutex};
            news->refused = ask.request;
        });
    if (sent) {
        unsent_.pop_front();
    }
}

std::optional<GuestFiles::Outcome> GuestFiles::outcome() {
    const std::lock_guard lock{mutex_};
    if (!held_ || !held_->outcome) {
        return std::nullopt;
    }
    std::optional<Outcome> out = std::move(held_->outcome);
    held_.reset();
    return out;
}

bool GuestFiles::refused(std::uint64_t id) const {
    const std::lock_guard lock{news_->mutex};
    return news_->refused == id;
}

std::optional<lan::wire::FileReply>
GuestFiles::step(const lan::Peer& peer, const lan::wire::FileStep& step, std::string& why) {
    const std::lock_guard lock{mutex_};
    if (!held_ || held_->to != peer.id || held_->id != step.request || held_->outcome) {
        why = "no request for a file waits for it";
        return std::nullopt;
    }
    take(held_->choice, step);
    if (held_->outcome) {
        lucent::info("remote", "{} answers a game's request for a file", peer.name);
        return lan::wire::FileReply{};
    }
    return lan::wire::FileReply{.card = held_->choice.card()};
}

} // namespace opensu::app
