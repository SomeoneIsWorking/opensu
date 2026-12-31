#include "friends_service.hpp"

#include <algorithm>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

#include "library/fumarole_installs.hpp"
#include "library/fumarole_lines.hpp"
#include "lucent/log.h"

namespace opensu::app {
namespace {

namespace friends = library::fumarole::friends;

std::string whyEnded(int status, const std::string& program) {
    switch (status) {
    case library::fumarole::signInsRefusedStatus:
        return library::fumarole::signInsRefusedWords;
    case library::fumarole::signInEndedStatus:
        return library::fumarole::signInEndedWords;
    case library::fumarole::unknownCommandStatus:
        return library::fumarole::olderWords(program);
    default:
        return "The connection to Steam ended. Try again.";
    }
}

/// `text` in lower case, for its place in the list.
std::string folded(const std::string& text) {
    std::string out = text;
    std::ranges::transform(out, out.begin(), [](char c) {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    });
    return out;
}

/// Newest first.
bool later(const friends::Message& a, const friends::Message& b) {
    return std::tie(a.time, a.ordinal) > std::tie(b.time, b.ordinal);
}

} // namespace

const FriendsService::Friend* FriendsService::State::find(const std::string& id) const {
    const auto found = std::ranges::find(friends, id, &Friend::id);
    return found == friends.end() ? nullptr : &*found;
}

bool FriendsService::before(const Friend& a, const Friend& b) {
    const auto place = [](const Friend& who) {
        return who.playing ? 0 : who.state == friends::State::Offline ? 2 : 1;
    };
    return std::tuple(place(a), folded(a.name), a.id) < std::tuple(place(b), folded(b.name), b.id);
}

FriendsService::FriendsService(std::string program,
                               std::function<void(const Friend&, const std::string&)> came)
    : program_{std::move(program)}, came_{std::move(came)} {
}

void FriendsService::edit(const std::function<void(State&)>& change) {
    State next = state_.get();
    change(next);
    state_.set(std::move(next));
}

void FriendsService::ask(Question question, const std::vector<std::string>& words) {
    session_->say(library::fumarole::commandLine(words));
    waiting_.push_back(std::move(question));
}

void FriendsService::keep(const std::string& showing) {
    kept_ = true;
    endsAt_.reset();
    if (!session_) {
        start(showing);
    }
}

void FriendsService::start(const std::string& showing) {
    retryAt_.reset();
    session_ = std::make_unique<FumaroleSession>(
        program_, std::vector<std::string>{"friends", "session", "--as",
                                           std::string{friends::showingOf(showing)}});
    edit([](State& state) {
        state = State{.asking = true};
    });
    ask({.asked = Asked::List}, {"list"});
    ask({.asked = Asked::Unread}, {"unread"});
}

void FriendsService::leave(Clock::time_point now) {
    kept_ = false;
    if (session_ && !stays_ && !endsAt_) {
        endsAt_ = now + lingers;
    }
}

void FriendsService::stay(bool stays, const std::string& showing, Clock::time_point now) {
    if (stays != std::exchange(stays_, stays)) {
        refused_ = false;
        retryIn_ = retryFirst;
        retryAt_.reset();
        endsAt_.reset();
        if (!stays && !kept_) {
            drop();
            return;
        }
    }
    if (stays_ && !session_ && !refused_ && (!retryAt_ || now >= *retryAt_)) {
        start(showing);
    }
}

void FriendsService::drop() {
    refused_ = false;
    endsAt_.reset();
    retryAt_.reset();
    waiting_.clear();
    if (session_) {
        session_->leave();
        leaving_.push_back(std::move(session_));
    }
    state_.set({});
}

void FriendsService::show(const std::string& showing) {
    if (session_) {
        ask({.asked = Asked::Show}, {"show", std::string{friends::showingOf(showing)}});
    }
}

void FriendsService::load(const std::string& id) {
    if (!session_ || state_.get().find(id) == nullptr) {
        return;
    }
    edit([&id](State& state) {
        Conversation& with = state.conversations[id];
        with.loading = true;
        with.error.clear();
    });
    ask({.asked = Asked::Messages, .friendId = id}, {"messages", id});
}

void FriendsService::send(const std::string& id, const std::string& text) {
    if (!session_ || text.empty()) {
        return;
    }
    const std::uint64_t key = ++lastKey_;
    edit([&id, &text, key](State& state) {
        state.conversations[id].outgoing.push_back({.key = key, .text = text});
    });
    ask({.asked = Asked::Send, .friendId = id, .key = key}, {"send", id, text});
}

void FriendsService::resend(const std::string& id, std::uint64_t key) {
    const auto& all = state_.get().conversations;
    const auto with = all.find(id);
    if (!session_ || with == all.end()) {
        return;
    }
    const auto lost = std::ranges::find(with->second.outgoing, key, &Outgoing::key);
    if (lost == with->second.outgoing.end() || !lost->failed) {
        return;
    }
    const std::string text = lost->text;
    settle(id, key);
    send(id, text);
}

void FriendsService::settle(const std::string& id, std::uint64_t key) {
    edit([&id, key](State& state) {
        std::erase_if(state.conversations[id].outgoing, [key](const Outgoing& each) {
            return each.key == key;
        });
    });
}

void FriendsService::read(const std::string& id) {
    const auto& all = state_.get().conversations;
    const auto with = all.find(id);
    if (!session_ || with == all.end() || with->second.unread == 0 ||
        with->second.messages.empty()) {
        return;
    }
    ask({.asked = Asked::Read, .friendId = id},
        {"read", id, std::to_string(with->second.messages.front().time)});
    edit([&id](State& state) {
        state.conversations[id].unread = 0;
    });
}

void FriendsService::take(const Friend& who) {
    edit([&who](State& state) {
        std::erase_if(state.friends, [&who](const Friend& known) {
            return known.id == who.id;
        });
        state.friends.insert(std::ranges::upper_bound(state.friends, who, before), who);
    });
}

void FriendsService::add(const Message& message) {
    edit([&message](State& state) {
        std::vector<Message>& all = state.conversations[message.friendId].messages;
        const auto at = std::ranges::lower_bound(all, message, later);
        if (at == all.end() || *at != message) {
            all.insert(at, message);
        }
    });
}

void FriendsService::failed(const std::string& why) {
    lucent::warn("friends", "fumarole: {}", why);
    if (waiting_.empty()) {
        return;
    }
    const Question question = std::exchange(waiting_.front(), {});
    waiting_.pop_front();
    edit([&question](State& state) {
        if (question.asked == Asked::List) {
            state.asking = false;
            state.error = "Steam did not send your friends list.";
        } else if (!question.friendId.empty()) {
            Conversation& with = state.conversations[question.friendId];
            if (question.asked == Asked::Send) {
                for (Outgoing& each : with.outgoing) {
                    each.failed = each.failed || each.key == question.key;
                }
                return;
            }
            if (question.asked == Asked::Messages) {
                with.loading = false;
                with.error = "Steam did not send the messages.";
            }
        }
    });
}

void FriendsService::hear(const std::string& line) {
    const std::optional<friends::Event> event = friends::parseEvent(line);
    if (!event) {
        lucent::warn("friends", "fumarole said something unknown ({} bytes)", line.size());
        return;
    }
    const auto answered = [this] {
        if (!waiting_.empty()) {
            waiting_.pop_front();
        }
    };
    std::visit(
        [this, &answered](const auto& said) {
            using Said = std::decay_t<decltype(said)>;
            if constexpr (std::is_same_v<Said, friends::Listed>) {
                answered();
                retryIn_ = retryFirst;
                edit([&said](State& state) {
                    state.asking = false;
                    state.live = true;
                    state.friends = said.friends;
                    std::ranges::sort(state.friends, before);
                });
            } else if constexpr (std::is_same_v<Said, friends::Changed>) {
                take(said.who);
            } else if constexpr (std::is_same_v<Said, friends::Gone>) {
                edit([&said](State& state) {
                    std::erase_if(state.friends, [&said](const Friend& known) {
                        return known.id == said.id;
                    });
                    state.conversations.erase(said.id);
                });
            } else if constexpr (std::is_same_v<Said, friends::Shown> ||
                                 std::is_same_v<Said, friends::Read>) {
                answered();
            } else if constexpr (std::is_same_v<Said, friends::Unread>) {
                answered();
                edit([&said](State& state) {
                    for (const friends::Unread::From& from : said.friends) {
                        if (state.find(from.id) != nullptr) {
                            state.conversations[from.id].unread = from.count;
                        }
                    }
                });
            } else if constexpr (std::is_same_v<Said, friends::Seen>) {
                edit([&said](State& state) {
                    if (const auto with = state.conversations.find(said.id);
                        with != state.conversations.end()) {
                        with->second.unread = 0;
                    }
                });
            } else if constexpr (std::is_same_v<Said, friends::Recent>) {
                answered();
                edit([&said](State& state) {
                    Conversation& with = state.conversations[said.id];
                    with.loading = false;
                    with.answered = true;
                    with.messages = said.messages;
                    std::ranges::sort(with.messages, later);
                });
            } else if constexpr (std::is_same_v<Said, friends::Sent>) {
                if (!waiting_.empty()) {
                    settle(waiting_.front().friendId, waiting_.front().key);
                }
                answered();
                add(said.message);
            } else if constexpr (std::is_same_v<Said, friends::Arrived>) {
                add(said.message);
                const Friend* from = state_.get().find(said.message.friendId);
                if (said.message.mine || from == nullptr) {
                    return;
                }
                const Friend who = *from;
                edit([&said](State& state) {
                    ++state.conversations[said.message.friendId].unread;
                });
                came_(who, said.message.text);
            } else {
                failed(said.message);
            }
        },
        *event);
}

void FriendsService::ended(int status, Clock::time_point now) {
    lucent::info("friends", "fumarole's session ended with status {}", status);
    session_.reset();
    waiting_.clear();
    const bool wanted = !endsAt_;
    endsAt_.reset();
    refused_ = status == library::fumarole::signInEndedStatus ||
               status == library::fumarole::unknownCommandStatus;
    if (status == library::fumarole::signInsRefusedStatus) {
        // Each try while Steam refuses makes it refuse longer.
        retryIn_ = retryMost;
    }
    if (stays_ && !refused_) {
        retryAt_ = now + retryIn_;
        retryIn_ = std::min(retryIn_ * 2, retryMost);
    }
    state_.set(State{.error = wanted ? whyEnded(status, program_) : std::string{}});
}

void FriendsService::service(Clock::time_point now) {
    std::erase_if(leaving_, [](const std::unique_ptr<FumaroleSession>& session) {
        static_cast<void>(session->heard());
        return session->ended().has_value();
    });
    if (!session_) {
        return;
    }
    for (const std::string& line : session_->heard()) {
        hear(line);
    }
    if (const std::optional<int> status = session_->ended()) {
        ended(*status, now);
    } else if (endsAt_ && now >= *endsAt_) {
        drop();
    }
}

} // namespace opensu::app
