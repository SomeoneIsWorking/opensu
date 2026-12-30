#include "game_launch.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <functional>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <utility>

#include "game_end.hpp"
#include "game_overlay.hpp"
#include "launch/group_freeze.hpp"
#include "lucent/log.h"
#include "retro_launch.hpp"

namespace opensu::app {

GameLaunch::~GameLaunch() {
    closeAll();
    // Each slot's jthread joins as the list goes.
}

bool GameLaunch::running() const {
    return count() > 0;
}

std::size_t GameLaunch::count() const {
    const std::lock_guard lock{mutex_};
    return static_cast<std::size_t>(std::ranges::count_if(slots_, plays));
}

bool GameLaunch::none() const {
    const std::lock_guard lock{mutex_};
    return std::ranges::none_of(slots_, &Slot::running);
}

bool GameLaunch::suspended(const std::string& id) const {
    const std::lock_guard lock{mutex_};
    return std::ranges::any_of(slots_, [&id](const Slot& slot) {
        return slot.running && slot.suspended && slot.game.id == id;
    });
}

GameLaunch::Running GameLaunch::runningOf(const Slot& slot) {
    return {.game = slot.game,
            .started = slot.started,
            .group = slot.run.group(),
            .suspended = slot.suspended};
}

bool GameLaunch::frontIsBlank() const {
    const std::lock_guard lock{mutex_};
    return std::ranges::any_of(slots_, [this](const Slot& slot) {
        return plays(slot) && slot.blank && slot.game.id == front_.game.id;
    });
}

bool GameLaunch::runs(const library::Game& game) const {
    const std::lock_guard lock{mutex_};
    return std::ranges::any_of(slots_, [&game](const Slot& slot) {
        return slot.running && slot.game.id == game.id;
    });
}

std::string GameLaunch::admits(const library::Game& game, bool onRunner,
                               const std::filesystem::path& settings) const {
    const std::lock_guard lock{mutex_};
    for (const Slot& slot : slots_) {
        if (!slot.running) {
            continue;
        }
        if (slot.game.id == game.id) {
            return game.title + " is running already";
        }
        if (onRunner || slot.runner) {
            return "Close " + slot.game.title +
                   " first: " OPENSU_DISPLAY_NAME "'s own runner plays one game, alone";
        }
        if (!settings.empty() && slot.settings == settings) {
            return "Close " + slot.game.title + " first: it runs on the same emulator";
        }
    }
    return {};
}

GameLaunch::Slot* GameLaunch::find(const std::string& id) {
    const auto found = std::ranges::find_if(slots_, [&id](const Slot& slot) {
        return slot.running && slot.game.id == id;
    });
    return found == slots_.end() ? nullptr : &*found;
}

std::vector<GameLaunch::Running> GameLaunch::games() const {
    std::vector<Running> games;
    const std::lock_guard lock{mutex_};
    for (const Slot& slot : slots_) {
        if (slot.running) {
            games.push_back(runningOf(slot));
        }
    }
    return games;
}

void GameLaunch::notePlaying() {
    std::vector<std::string> ids;
    std::vector<std::string> waiting;
    {
        const std::lock_guard lock{mutex_};
        for (const Slot& slot : slots_) {
            if (plays(slot)) {
                ids.push_back(slot.game.id);
            } else if (slot.running && slot.suspended) {
                waiting.push_back(slot.game.id);
            }
        }
    }
    playing_.set(std::move(ids));
    waiting_.set(std::move(waiting));
}

bool GameLaunch::bringToFront(const std::string& id) {
    bool goesOn = false;
    {
        const std::lock_guard lock{mutex_};
        Slot* slot = find(id);
        if (slot == nullptr) {
            return false;
        }
        goesOn = std::exchange(slot->suspended, false);
        if (goesOn) {
            hold(*slot, false);
            lucent::info("launch", "{} goes on", slot->game.title);
            tellShowing();
        } else if (front_.game.id != id) {
            lucent::info("launch", "{} is in front", slot->game.title);
        }
        front_ = runningOf(*slot);
    }
    if (goesOn) {
        notePlaying();
    }
    return true;
}

bool GameLaunch::suspend(const std::string& id) {
    {
        const std::lock_guard lock{mutex_};
        Slot* slot = find(id);
        if (slot == nullptr || !slot->shown || !hold(*slot, true)) {
            return false;
        }
        slot->suspended = true;
        lucent::info("launch", "{} is suspended", slot->game.title);
        tellShowing();
        frontMovesOn();
    }
    notePlaying();
    return true;
}

bool GameLaunch::canSuspend(const std::string& id) {
    {
        const std::lock_guard lock{mutex_};
        const Slot* slot = find(id);
        if (slot == nullptr || !slot->shown || slot->runner) {
            return slot != nullptr && slot->shown;
        }
    }
    return !groupFolder(id).empty();
}

std::filesystem::path GameLaunch::groupFolder(const std::string& id) {
    const std::lock_guard lock{mutex_};
    Slot* slot = find(id);
    if (slot == nullptr || slot->runner) {
        return {};
    }
    for (const launch::ProcessId member : slot->run.processes(slot->game)) {
        if (std::filesystem::path folder = launch::groupFolder(member, slot->run.group());
            !folder.empty()) {
            return folder;
        }
    }
    return {};
}

bool GameLaunch::hold(Slot& slot, bool held) {
    if (!slot.runner) {
        return slot.run.freeze(slot.game, held);
    }
    const std::string refused = retro_.hold(held);
    if (!refused.empty()) {
        lucent::info("launch", "{} is not held: {}", slot.game.title, refused);
    }
    return refused.empty();
}

void GameLaunch::tellShowing() {
    mailbox_.postGameRunning(std::ranges::any_of(slots_, [](const Slot& slot) {
        return plays(slot) && slot.shown;
    }));
}

void GameLaunch::frontMovesOn() {
    if (const Slot* slot = find(front_.game.id); slot != nullptr && plays(*slot)) {
        return;
    }
    const auto last = std::ranges::find_if(slots_.rbegin(), slots_.rend(), plays);
    if (last != slots_.rend()) {
        front_ = runningOf(*last);
        lucent::info("launch", "{} is in front", front_.game.title);
    }
}

std::vector<launch::ProcessId> GameLaunch::processes() {
    return processes(front_.game.id);
}

bool GameLaunch::freeze(const std::string& id, bool frozen) {
    const std::lock_guard lock{mutex_};
    Slot* slot = find(id);
    return slot != nullptr && slot->run.freeze(slot->game, frozen);
}

std::vector<launch::ProcessId> GameLaunch::processes(const std::string& id) {
    const std::lock_guard lock{mutex_};
    Slot* slot = find(id);
    return slot == nullptr ? std::vector<launch::ProcessId>{} : slot->run.processes(slot->game);
}

std::vector<launch::ProcessId> GameLaunch::allProcesses() {
    std::vector<launch::ProcessId> all;
    const std::lock_guard lock{mutex_};
    for (Slot& slot : slots_) {
        if (slot.running) {
            std::ranges::copy(slot.run.processes(slot.game), std::back_inserter(all));
        }
    }
    return all;
}

bool GameLaunch::owns(launch::ProcessId pid) {
    const std::lock_guard lock{mutex_};
    return std::ranges::any_of(slots_, [pid](Slot& slot) {
        return slot.running && slot.run.owns(slot.game, pid);
    });
}

bool GameLaunch::owns(const std::string& id, launch::ProcessId pid) {
    const std::lock_guard lock{mutex_};
    Slot* slot = find(id);
    return slot != nullptr && slot->run.owns(slot->game, pid);
}

bool GameLaunch::start(library::Game game, std::vector<std::string> environment, bool onRunner,
                       Convert convert, std::optional<library::LaunchSetup> setup) {
    const std::filesystem::path settings = setup ? setup->config : std::filesystem::path{};
    if (const std::string refused = admits(game, onRunner, settings); !refused.empty()) {
        lucent::info("launch", "{} does not start: {}", game.title, refused);
        return false;
    }
    Slot* slot = nullptr;
    {
        const std::lock_guard lock{mutex_};
        // A finished launch's thread has only its end left to tell.
        std::erase_if(slots_, [](const Slot& other) {
            return !other.running;
        });
        slot = &slots_.emplace_back(handoff_);
        slot->game = game;
        slot->hosted = hostedLaunch(game);
        slot->runner = onRunner;
        slot->settings = settings;
        slot->started = std::chrono::system_clock::now();
        front_ = runningOf(*slot);
    }
    // The thread owns copies because it outlives this call.
    slot->thread = std::jthread{[this, slot, environment = std::move(environment),
                                 convert = std::move(convert), setup = std::move(setup)] {
        run(*slot, environment, convert, setup);
    }};
    notePlaying();
    return true;
}

void GameLaunch::shown(Slot& slot, bool shows) {
    const std::lock_guard lock{mutex_};
    if (slot.shown == shows) {
        return;
    }
    slot.shown = shows;
    tellShowing();
    if (shows) {
        mailbox_.postShown();
    }
}

std::optional<launch::SteamLaunchReply>
GameLaunch::ask(Slot& slot, const launch::SteamLaunchQuestion& question) {
    const std::optional<launch::SteamLaunchReply> answer =
        mailbox_.ask({.gameId = slot.game.id, .title = slot.game.title, .asked = question});
    if (answer && !answer->value) {
        const std::lock_guard lock{mutex_};
        slot.cancelled = true;
    }
    return answer;
}

std::optional<std::string> GameLaunch::awaitAnswer(Slot& slot,
                                                   const launch::SteamLaunchQuestion& question) {
    std::optional<launch::SteamLaunchReply> reply;
    while (!reply && !slot.run.closing()) {
        reply = ask(slot, question);
        if (!reply) {
            slot.run.pause(std::chrono::milliseconds{50});
        }
    }
    mailbox_.withdrawQuestion(slot.game.id);
    return reply ? reply->value : std::nullopt;
}

bool GameLaunch::askCommand(Slot& slot, library::Game& game, std::vector<std::string>& environment,
                            std::string& failure) {
    if (!game.launch.ask) {
        return true;
    }
    library::AskedCommand command;
    try {
        command = game.launch.ask([&slot] {
            return slot.run.closing();
        });
    } catch (const std::runtime_error& error) {
        if (!slot.run.closing()) {
            failure = error.what();
        }
        return false;
    }
    // What the player adds follows what the plugin says.
    std::vector<std::string> line = std::exchange(game.launch.askedUnder, {});
    line.push_back(std::move(command.program));
    std::ranges::move(command.args, std::back_inserter(line));
    std::ranges::move(game.launch.args, std::back_inserter(line));
    game.launch.program = std::move(line.front());
    line.erase(line.begin());
    game.launch.args = std::move(line);
    game.launch.workingDirectory = std::move(command.workingDirectory);
    environment.insert(environment.begin(), command.environment.begin(), command.environment.end());
    game.processHint = std::move(command.processHint);
    game.launch.ask = {};
    const std::lock_guard lock{mutex_};
    slot.game = game;
    return true;
}

void GameLaunch::run(Slot& slot, const std::vector<std::string>& environment,
                     const Convert& convert, const std::optional<library::LaunchSetup>& setup) {
    library::Game copy = slot.game;
    std::string failure;
    std::optional<int> exitStatus;
    // The window belongs to the loop's thread, so the handoff thread only raises flags and the
    // loop does the work.
    std::function<bool()> shownInShell;
    std::function<bool()> pictured;
    if (copy.windowsInstall) {
        pictured = windowsGamePicture();
        shownInShell = pictured;
    }
    if (slot.hosted) {
        shownInShell = [this] {
            const std::optional<RetroSession::Status> status = retro_.status();
            return status && status->shown;
        };
    }
    const launch::Handoff::Hooks hooks{.hide =
                                           [this, &slot] {
                                               shown(slot, true);
                                           },
                                       .show =
                                           [this, &slot] {
                                               shown(slot, false);
                                           },
                                       .progress =
                                           [this](const launch::LaunchProgress& progress) {
                                               mailbox_.postProgress(progress);
                                           },
                                       .question =
                                           [this, &slot](const launch::SteamLaunchQuestion& asked) {
                                               return ask(slot, asked);
                                           },
                                       .ended =
                                           [&exitStatus](int status) {
                                               exitStatus = status;
                                           },
                                       .shown = std::move(shownInShell),
                                       .pictured = std::move(pictured),
                                       .blank =
                                           [this, &slot](bool blank) {
                                               {
                                                   const std::lock_guard lock{mutex_};
                                                   slot.blank = blank;
                                               }
                                               shown(slot, !blank);
                                           },
                                       .log = windowsGameLog(),
                                       .embedded =
                                           [this] {
                                               return embed_.sawWindow();
                                           },
                                       .left =
                                           [this] {
                                               return embed_.gameLeft();
                                           }};
    bool picked = true;
    std::vector<std::string> given = environment;
    bool ready = askCommand(slot, copy, given, failure);
    if (ready && copy.launch.conversion) {
        const library::RomConversion conversion = *copy.launch.conversion;
        copy.launch.conversion.reset();
        const std::optional<std::filesystem::path> zip =
            convert ? convert(conversion, failure) : std::nullopt;
        ready = zip.has_value();
        if (ready) {
            std::ranges::replace(copy.launch.args, conversion.zips.front().string(), zip->string());
        }
    }
    if (ready) {
        // No other game here runs on these settings (`start`).
        if (setup) {
            library::writeLaunchSettings(*setup);
        }
        handoff_.start(slot.run, copy, hooks, given, failure);
        mailbox_.withdrawQuestion(copy.id);
        if (const std::optional<library::LaunchConsent>& consent = copy.launch.consent;
            consent && exitStatus == consent->status) {
            failure.clear();
            exitStatus.reset();
            picked = awaitAnswer(slot, {.request = "consent",
                                        .text = consent->text,
                                        .answers = {{.label = consent->agree, .value = "yes"}}})
                         .has_value();
            if (picked) {
                std::ranges::copy(consent->args, std::back_inserter(copy.launch.args));
                handoff_.start(slot.run, copy, hooks, given, failure);
            }
        }
    }
    bool cancelled = false;
    std::string closedFor;
    {
        const std::lock_guard lock{mutex_};
        slot.running = false;
        cancelled = slot.cancelled || !picked;
        closedFor = slot.closedFor;
        ended_.push_back(slot.game);
    }
    const EndNotice notice = noticeOf(GameEnd{.title = copy.title,
                                              .failure = failure,
                                              .exitStatus = exitStatus,
                                              .runnerError = slot.runner ? retro_.end() : "",
                                              .cancelled = cancelled,
                                              .closedFor = closedFor});
    lucent::info("launch", "{} is over: {}", copy.title, notice.text);
    mailbox_.postToast(notice.text, notice.error);
}

std::optional<library::Game> GameLaunch::takeEnded() {
    library::Game ended;
    {
        const std::lock_guard lock{mutex_};
        if (ended_.empty()) {
            return std::nullopt;
        }
        ended = std::move(ended_.front());
        ended_.pop_front();
        frontMovesOn();
    }
    notePlaying();
    return ended;
}

void GameLaunch::cancel() {
    {
        const std::lock_guard lock{mutex_};
        Slot* slot = find(front_.game.id);
        if (slot == nullptr) {
            return;
        }
        slot->cancelled = true;
        slot->run.forceClose();
    }
    lucent::info("launch", "cancelling the launch of {}", front_.game.title);
}

void GameLaunch::close() {
    close(front_.game.id);
}

bool GameLaunch::close(const std::string& id, const std::string& why) {
    const std::lock_guard lock{mutex_};
    Slot* slot = find(id);
    if (slot == nullptr) {
        return false;
    }
    lucent::info("launch", "closing {}: {}", slot->game.title, why.empty() ? "from a menu" : why);
    slot->closedFor = why;
    slot->run.forceClose();
    return true;
}

void GameLaunch::closeAll() {
    const std::lock_guard lock{mutex_};
    for (Slot& slot : slots_) {
        if (slot.running) {
            lucent::info("launch", "closing {} from a menu", slot.game.title);
            slot.run.forceClose();
        }
    }
}

} // namespace opensu::app
