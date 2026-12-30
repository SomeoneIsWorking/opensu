#include "now_playing_controller.hpp"

#include <algorithm>
#include <charconv>
#include <memory>
#include <utility>

#include "gpu2d/ui/screen.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "launch/process_table.hpp"
#include "now_playing_screen.hpp"
#include "ui/game_details.hpp"
#include "ui/message_text.hpp"

namespace opensu::app {
namespace {

std::string playersText(const std::vector<std::string>& profiles, const NowPlayingLook& look) {
    std::vector<std::string> names;
    std::size_t others = 0;
    for (const std::string& id : profiles) {
        std::string name = look.nameOf ? look.nameOf(id) : std::string{};
        if (name.empty()) {
            ++others;
        } else {
            names.push_back(std::move(name));
        }
    }
    if (others == 1) {
        names.emplace_back("a profile not here");
    } else if (others > 1) {
        names.push_back(std::to_string(others) + " profiles not here");
    }
    return names.empty() ? std::string{"Nobody playing"} : "Played by " + ui::inOneRow(names);
}

std::string runningText(std::optional<std::chrono::system_clock::time_point> since,
                        std::chrono::system_clock::time_point now) {
    if (!since) {
        return "Running";
    }
    const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(now - *since).count();
    if (minutes < 1) {
        return "Just started";
    }
    return "Running " + ui::minutesText(static_cast<int>(minutes));
}

constexpr std::string_view scopeKeyPrefix = "scope:";
constexpr std::string_view processKeyPrefix = "pid:";

std::filesystem::path coverOf(const library::Game& game) {
    return game.artwork.empty() ? game.artworkWide : game.artwork;
}

} // namespace

std::string_view label(NowPlayingAction action) noexcept {
    switch (action) {
    case NowPlayingAction::Resume:
        return "Resume";
    case NowPlayingAction::PlayHere:
        return "Join or continue";
    case NowPlayingAction::Close:
        return "Close";
    case NowPlayingAction::Stop:
        break;
    }
    return "Stop";
}

std::vector<NowPlayingEntry> nowPlayingEntries(const NowPlayingLook& look) {
    std::vector<NowPlayingEntry> entries;
    for (const NowPlayingHere& here : look.here) {
        const library::Game& game = here.game;
        std::vector<std::string> players = here.players;
        if (players.empty() && !look.profile.empty()) {
            players.push_back(look.profile);
        }
        const auto scope = std::ranges::find_if(look.scopes, [&here](const ScopeTask& task) {
            return task.kind == ScopeKind::Game && !here.scope.empty() && task.unit == here.scope;
        });
        entries.push_back(NowPlayingEntry{
            .key = game.id,
            .section = TaskSection::Games,
            .title = game.title,
            .cover = coverOf(game),
            .where = "Here",
            .running = here.suspended ? std::string{"Suspended"}
                       : here.paused  ? std::string{"Paused"}
                                      : runningText(here.started, look.now),
            .players = here.suspended ? std::string{} : playersText(players, look),
            .cost = scope == look.scopes.end() ? std::string{}
                                               : costText(scope->cpuPercent, scope->memoryBytes),
            .actions = {NowPlayingAction::Resume, NowPlayingAction::Close}});
    }
    for (const library::Game& game : look.games) {
        if (!library::runsOnItsHost(game)) {
            continue;
        }
        NowPlayingEntry entry{.key = game.id,
                              .section = TaskSection::Games,
                              .title = game.title,
                              .cover = coverOf(game),
                              .where = "On " + game.hostName,
                              .running = game.seats.suspended
                                             ? std::string{"Suspended"}
                                             : runningText(game.runningSince, look.now),
                              .players = game.playingAs.empty() || game.seats.suspended
                                             ? std::string{}
                                             : playersText(game.playingAs, look),
                              .actions = {game.seats.suspended ? NowPlayingAction::Resume
                                                               : NowPlayingAction::PlayHere,
                                          NowPlayingAction::Close}};
        entries.push_back(std::move(entry));
    }
    for (const TaskSection section : {TaskSection::Apps, TaskSection::Services}) {
        for (const ScopeTask& task : look.scopes) {
            if (task.section != section || task.kind == ScopeKind::Game) {
                continue;
            }
            NowPlayingEntry entry{.key = std::string{scopeKeyPrefix} + task.unit,
                                  .section = section,
                                  .title = task.name,
                                  .running = runningText(task.since, look.now),
                                  .cost = costText(task.cpuPercent, task.memoryBytes)};
            if (task.kind == ScopeKind::Browser || task.kind == ScopeKind::Other) {
                entry.actions.push_back(NowPlayingAction::Stop);
            }
            entries.push_back(std::move(entry));
        }
    }
    for (const ProcessTask& task : look.processes) {
        NowPlayingEntry entry{.key = std::string{processKeyPrefix} + std::to_string(task.pid),
                              .section = TaskSection::Processes,
                              .title = task.name,
                              .where = task.user,
                              .cost = costText(task.cpuPercent, task.memoryBytes)};
        if (task.own) {
            entry.actions.push_back(NowPlayingAction::Stop);
        }
        entries.push_back(std::move(entry));
    }
    return entries;
}

bool NowPlayingController::isOpen() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    return std::ranges::any_of(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const NowPlayingScreen*>(screen) != nullptr;
    });
}

void NowPlayingController::open() {
    if (isOpen()) {
        return;
    }
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<NowPlayingScreen>(*this, chrome_, images_));
    service();
}

void NowPlayingController::close() {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto found = std::ranges::find_if(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const NowPlayingScreen*>(screen) != nullptr;
    });
    if (found == open.end()) {
        return;
    }
    // input-sound.md 3.4 Close: the player dismisses a panel.
    sounds_.play(audio::Effect::Close);
    navigator_.closeFrom(**found);
    tasks_.want(false, false);
}

void NowPlayingController::showEveryProcess(bool shown) {
    everyProcess_ = shown;
    tasks_.want(true, shown);
}

void NowPlayingController::service() {
    if (!isOpen()) {
        tasks_.want(false, false);
        return;
    }
    tasks_.want(true, everyProcess_);
    board_ = tasks_.board();
    refresh();
}

void NowPlayingController::refresh() {
    here_ = sources_.here();
    entries_ = nowPlayingEntries(NowPlayingLook{.here = here_,
                                                .games = sources_.games(),
                                                .profile = sources_.profile(),
                                                .nameOf = sources_.nameOf,
                                                .now = std::chrono::system_clock::now(),
                                                .scopes = board_.scopes,
                                                .processes = board_.processes});
}

void NowPlayingController::press(const std::string& key, std::size_t action) {
    const auto entry = std::ranges::find(entries_, key, &NowPlayingEntry::key);
    if (entry == entries_.end() || action >= entry->actions.size()) {
        return;
    }
    switch (entry->actions[action]) {
    case NowPlayingAction::Resume:
    case NowPlayingAction::PlayHere: {
        const std::vector<library::Game>& games = sources_.games();
        const auto game = std::ranges::find(games, key, &library::Game::id);
        if (runsHere(key)) {
            hooks_.resume(key);
        } else if (game != games.end()) {
            hooks_.playHere(*game);
        }
        return;
    }
    case NowPlayingAction::Close:
        confirmClose(*entry);
        return;
    case NowPlayingAction::Stop:
        stop(*entry);
        return;
    }
}

bool NowPlayingController::runsHere(const std::string& id) const {
    return std::ranges::any_of(here_, [&id](const NowPlayingHere& running) {
        return running.game.id == id;
    });
}

void NowPlayingController::askToClose(const std::string& id) {
    refresh();
    const auto entry = std::ranges::find(entries_, id, &NowPlayingEntry::key);
    if (entry != entries_.end()) {
        confirmClose(*entry);
    }
}

void NowPlayingController::stop(const NowPlayingEntry& entry) {
    std::function<void()> stopIt;
    std::string body;
    if (entry.key.starts_with(scopeKeyPrefix)) {
        std::string unit = entry.key.substr(scopeKeyPrefix.size());
        const auto task = std::ranges::find(board_.scopes, unit, &ScopeTask::unit);
        if (task != board_.scopes.end() && task->kind == ScopeKind::Browser) {
            hooks_.stopBrowser();
            return;
        }
        body = "Everything it runs closes, and anything not saved is lost.";
        stopIt = [this, unit = std::move(unit)] {
            tasks_.stopScope(unit);
        };
    } else if (entry.key.starts_with(processKeyPrefix)) {
        launch::ProcessId pid = 0;
        const std::string_view digits = std::string_view{entry.key}.substr(processKeyPrefix.size());
        if (std::from_chars(digits.data(), digits.data() + digits.size(), pid).ec != std::errc{}) {
            return;
        }
        body = "It's asked to close, and anything it hasn't saved may be lost.";
        stopIt = [pid] {
            static_cast<void>(launch::table::terminate(pid));
        };
    } else {
        return;
    }
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    choices.push_back(gpu2d::ui::Dialog::Choice{.label = "Cancel",
                                                .chosen =
                                                    [] {
                                                    },
                                                .kind = gpu2d::ui::ButtonKind::Normal,
                                                .exits = true});
    choices.push_back(gpu2d::ui::Dialog::Choice{.label = "Stop it",
                                                .chosen = std::move(stopIt),
                                                .kind = gpu2d::ui::ButtonKind::Danger,
                                                .exits = false});
    navigator_.push(std::make_unique<gpu2d::ui::Dialog>("Stop " + entry.title + "?",
                                                        std::move(body), std::move(choices)));
}

void NowPlayingController::confirmClose(const NowPlayingEntry& entry) {
    std::optional<library::Game> there;
    if (!runsHere(entry.key)) {
        const std::vector<library::Game>& games = sources_.games();
        const auto game = std::ranges::find(games, entry.key, &library::Game::id);
        if (game == games.end()) {
            return;
        }
        there = *game;
    }
    std::string body = entry.players.empty() ? std::string{} : entry.players + ". ";
    body +=
        there ? "The game closes on " + there->hostName + ", and anything it hasn't saved is lost."
              : std::string{"This closes the game, and anything it hasn't saved is lost."};
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    choices.push_back(gpu2d::ui::Dialog::Choice{.label = "Cancel",
                                                .chosen =
                                                    [] {
                                                    },
                                                .kind = gpu2d::ui::ButtonKind::Normal,
                                                .exits = true});
    choices.push_back(
        gpu2d::ui::Dialog::Choice{.label = "Close it",
                                  .chosen =
                                      [this, there = std::move(there), key = entry.key] {
                                          if (there) {
                                              hooks_.closeThere(*there, sources_.profile());
                                          } else {
                                              hooks_.closeHere(key);
                                          }
                                      },
                                  .kind = gpu2d::ui::ButtonKind::Danger,
                                  .exits = false});
    navigator_.push(std::make_unique<gpu2d::ui::Dialog>("Close " + entry.title + "?",
                                                        std::move(body), std::move(choices)));
}

} // namespace opensu::app
