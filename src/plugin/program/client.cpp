#include "client.hpp"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <iterator>
#include <memory>
#include <system_error>
#include <utility>

#include <nlohmann/json.hpp>

#include "launch/conversation.hpp"
#include "lucent/log.h"

namespace opensu::plugin::program {
namespace {

using nlohmann::json;
using Clock = std::chrono::steady_clock;

/// How soon a stop is noticed while the plugin is quiet.
constexpr std::chrono::milliseconds lookEvery{50};
/// The log starts over once it is this large.
constexpr std::uintmax_t largestLog = std::uintmax_t{1} << 20U;

bool says(const std::vector<std::string>& capabilities, const std::string& capability) {
    return std::ranges::find(capabilities, capability) != capabilities.end();
}

json paramsOf(const Client::Saves& saves) {
    json params{{"game", saves.game}};
    if (!saves.userFolder.empty()) {
        params["user_folder"] = saves.userFolder.string();
    }
    return params;
}

/// One run of the program.
class Session {
  public:
    explicit Session(const Client::Setup& setup, const Stopped& stopped)
        : setup_{setup}, stopped_{stopped} {
        std::error_code error;
        if (!setup.log.empty()) {
            std::filesystem::create_directories(setup.log.parent_path(), error);
            if (std::filesystem::file_size(setup.log, error) > largestLog && !error) {
                std::filesystem::resize_file(setup.log, 0, error);
            }
        }
        plugin_ = launch::Conversation::start(setup.program, setup.args, setup.log);
        if (plugin_ == nullptr) {
            throw Broken{"its program could not be started"};
        }
        const Hello hello =
            readHello(ask("hello", {{"contracts", json::array({contractVersion})}}, {}));
        if (hello.contract != contractVersion) {
            throw Broken{"it speaks version " + std::to_string(hello.contract) +
                         " of the plugin contract, and this " OPENSU_DISPLAY_NAME
                         " speaks version " +
                         std::to_string(contractVersion)};
        }
        if (hello.id != setup.id) {
            throw Broken{"its program calls itself " + hello.id};
        }
        for (const std::string& capability : setup.capabilities) {
            if (!says(hello.capabilities, capability)) {
                throw Broken{"its program does not offer \"" + capability + '"'};
            }
        }
    }

    /// The result of `request`.
    json ask(const char* request, json params, const Hooks& hooks) {
        ++id_;
        say({{"id", id_}, {"request", request}, {"params", std::move(params)}});
        until_ = Clock::now() + setup_.patience.next;
        bool cancelled = false;
        for (;;) {
            if (!cancelled && stopped_()) {
                cancelled = true;
                say({{"cancel", id_}});
                until_ = Clock::now() + setup_.patience.cancel;
            }
            const std::optional<json> line = next();
            if (!line) {
                if (Clock::now() < until_) {
                    continue;
                }
                if (cancelled) {
                    throw Cancelled{"stopped"};
                }
                throw Broken{std::string{"it stopped answering (\""} + request + "\")"};
            }
            if (const auto result = line->find("result"); result != line->end()) {
                return *result;
            }
            if (const auto error = line->find("error"); error != line->end()) {
                throwError(*error);
            }
            take(*line, hooks, cancelled);
        }
    }

    /// Lets the program end by itself.
    void leave() {
        if (!plugin_->finish(setup_.patience.leave)) {
            lucent::warn("plugins", "{} does not end when it is left", setup_.id);
        }
    }

  private:
    void say(const json& line) {
        static_cast<void>(plugin_->say(line.dump(-1, ' ', false, json::error_handler_t::replace)));
    }

    /// The next line about the request asked, waiting a moment for it.
    std::optional<json> next() {
        if (lines_.empty()) {
            plugin_->wait(lookEvery);
            std::ranges::move(plugin_->heard(), std::back_inserter(lines_));
        }
        if (lines_.empty()) {
            if (plugin_->ended()) {
                throw Broken{"it ended in the middle of its work"};
            }
            return std::nullopt;
        }
        json line = json::parse(lines_.front(), nullptr, false);
        lines_.pop_front();
        const auto id = line.is_object() ? line.find("id") : line.end();
        if (!line.is_object() || id == line.end() || !id->is_number_integer()) {
            throw Broken{"it wrote something that is not in the plugin contract"};
        }
        if (id->get<std::int64_t>() != id_) {
            throw Broken{"it answered something that was not asked"};
        }
        return line;
    }

    /// A progress or a question.
    void take(const json& line, const Hooks& hooks, bool cancelled) {
        if (const auto progress = line.find("progress"); progress != line.end()) {
            const Progress told = readProgress(*progress);
            if (cancelled) {
                return;
            }
            if (hooks.progress) {
                hooks.progress(told);
            }
        } else if (const auto asked = line.find("question"); asked != line.end()) {
            const Question question = readQuestion(*asked);
            if (cancelled) {
                return;
            }
            const std::optional<std::string> answer =
                hooks.answer ? hooks.answer(question) : std::nullopt;
            if (stopped_()) {
                return;
            }
            say({{"id", id_}, {"answer", answer ? json(*answer) : json(nullptr)}});
        } else {
            throw Broken{"it wrote something that is not in the plugin contract"};
        }
        until_ = Clock::now() + setup_.patience.next;
    }

    const Client::Setup& setup_;
    const Stopped& stopped_;
    std::unique_ptr<launch::Conversation> plugin_;
    std::deque<std::string> lines_;
    std::int64_t id_{0};
    Clock::time_point until_;
};

} // namespace

bool Client::can(const std::string& capability) const {
    return says(setup_.capabilities, capability);
}

Listing Client::list(const Stopped& stopped) const {
    Session session{setup_, stopped};
    Listing listing = readList(session.ask("list", json::object(), {}));
    session.leave();
    return listing;
}

ListedGame Client::change(const char* request, const std::string& game, const Hooks& hooks,
                          const Stopped& stopped, const Place& place) const {
    Session session{setup_, stopped};
    json params{{"game", game}};
    if (!place.into.empty()) {
        params["into"] = place.into.string();
    }
    if (!place.copy.empty()) {
        params["copy"] = place.copy.string();
    }
    ListedGame changed = readChanged(session.ask(request, std::move(params), hooks));
    session.leave();
    if (changed.id != game) {
        throw Broken{"it changed " + changed.id + " in place of " + game};
    }
    return changed;
}

ListedGame Client::install(const std::string& game, const Hooks& hooks, const Stopped& stopped,
                           const Place& place) const {
    return change("install", game, hooks, stopped, place);
}

void Client::discard(const std::string& game) const {
    static_cast<void>(change("discard", game, {}, [] {
        return false;
    }));
}

ListedGame Client::update(const std::string& game, const Hooks& hooks,
                          const Stopped& stopped) const {
    return change("update", game, hooks, stopped);
}

ListedGame Client::uninstall(const std::string& game, const Hooks& hooks,
                             const Stopped& stopped) const {
    return change("uninstall", game, hooks, stopped);
}

std::string Client::signIn(const Hooks& hooks, const Stopped& stopped) const {
    Session session{setup_, stopped};
    std::string account = readAccount(session.ask("sign_in", json::object(), hooks));
    session.leave();
    return account;
}

std::string Client::signInShared(const std::string& code, const Stopped& stopped) const {
    Session session{setup_, stopped};
    std::string account = readAccount(session.ask("sign_in", {{"code", code}}, {}));
    session.leave();
    return account;
}

std::string Client::shareSignIn(const Stopped& stopped) const {
    Session session{setup_, stopped};
    std::string code = readSharedSignIn(session.ask("share_sign_in", json::object(), {}));
    session.leave();
    return code;
}

void Client::signOut(const Stopped& stopped) const {
    Session session{setup_, stopped};
    static_cast<void>(session.ask("sign_out", json::object(), {}));
    session.leave();
}

bool Client::claim(const Giveaway& offer, const Hooks& hooks, const Stopped& stopped) const {
    Session session{setup_, stopped};
    const bool owned = readClaimed(session.ask(
        "claim", {{"offer", offer.id}, {"space", offer.space}, {"title", offer.title}}, hooks));
    session.leave();
    return owned;
}

std::vector<achievements::Achievement> Client::achievements(const std::string& game,
                                                            const Stopped& stopped) const {
    Session session{setup_, stopped};
    std::vector<achievements::Achievement> list =
        readAchievements(session.ask("achievements", {{"game", game}}, {}));
    session.leave();
    return list;
}

CloudStanding Client::cloudLook(const Saves& saves, const Stopped& stopped) const {
    Session session{setup_, stopped};
    CloudStanding standing = readCloud(session.ask("cloud_look", paramsOf(saves), {}));
    session.leave();
    return standing;
}

CloudSet Client::cloudTake(const Saves& saves, const std::string& mark,
                           const Stopped& stopped) const {
    Session session{setup_, stopped};
    json params = paramsOf(saves);
    params["set"] = mark;
    CloudSet set = readCloudSet(session.ask("cloud_take", std::move(params), {}));
    session.leave();
    return set;
}

CloudSet Client::cloudCopy(const Saves& saves, const std::string& mark,
                           const std::filesystem::path& into, const Stopped& stopped) const {
    Session session{setup_, stopped};
    json params = paramsOf(saves);
    params["set"] = mark;
    params["into"] = into.string();
    CloudSet set = readCloudSet(session.ask("cloud_copy", std::move(params), {}));
    session.leave();
    return set;
}

CloudSet Client::cloudGive(const Saves& saves, const std::string& mark,
                           const Stopped& stopped) const {
    Session session{setup_, stopped};
    json params = paramsOf(saves);
    params["set"] = mark;
    CloudSet set = readCloudSet(session.ask("cloud_give", std::move(params), {}));
    session.leave();
    return set;
}

StartCommand Client::launch(const std::string& game, const Stopped& stopped) const {
    Session session{setup_, stopped};
    StartCommand start = readStart(session.ask("launch", {{"game", game}}, {}));
    session.leave();
    return start;
}

} // namespace opensu::plugin::program
