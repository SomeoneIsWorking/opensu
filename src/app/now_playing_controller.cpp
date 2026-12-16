#include "now_playing_controller.hpp"

#include <algorithm>
#include <memory>
#include <utility>

#include "gpu2d/ui/screen.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "now_playing_screen.hpp"
#include "ui/game_details.hpp"

namespace opensu::app {
namespace {

/// "Ana", "Ana and Ben", "Ana, Ben and Cy".
std::string joined(const std::vector<std::string>& names) {
    std::string out;
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (i > 0) {
            out += i + 1 == names.size() ? " and " : ", ";
        }
        out += names[i];
    }
    return out;
}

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
    return names.empty() ? std::string{"Nobody playing"} : "Played by " + joined(names);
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

std::filesystem::path coverOf(const library::Game& game) {
    return game.artwork.empty() ? game.artworkWide : game.artwork;
}

} // namespace

std::string_view label(NowPlayingAction action) noexcept {
    switch (action) {
    case NowPlayingAction::Resume:
        return "Resume";
    case NowPlayingAction::PlayHere:
        return "Play here";
    case NowPlayingAction::Close:
        break;
    }
    return "Close";
}

std::vector<NowPlayingEntry> nowPlayingEntries(const NowPlayingLook& look) {
    std::vector<NowPlayingEntry> entries;
    if (look.here != nullptr) {
        const library::Game& game = look.here->game;
        std::vector<std::string> players = look.here->players;
        if (players.empty() && !look.profile.empty()) {
            players.push_back(look.profile);
        }
        entries.push_back(
            NowPlayingEntry{.key = game.id,
                            .title = game.title,
                            .cover = coverOf(game),
                            .where = "Here",
                            .running = runningText(look.here->started, look.now),
                            .players = playersText(players, look),
                            .actions = {NowPlayingAction::Resume, NowPlayingAction::Close}});
    }
    for (const library::Game& game : look.games) {
        if (!library::runsOnItsHost(game)) {
            continue;
        }
        const bool mine = std::ranges::find(game.playingAs, look.profile) != game.playingAs.end();
        NowPlayingEntry entry{.key = game.id,
                              .title = game.title,
                              .cover = coverOf(game),
                              .where = "On " + game.hostName,
                              .running = runningText(game.runningSince, look.now),
                              .players = playersText(game.playingAs, look),
                              .actions = {NowPlayingAction::PlayHere}};
        if (mine || game.hostControl) {
            entry.actions.push_back(NowPlayingAction::Close);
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
    service();
    navigator_.push(std::make_unique<NowPlayingScreen>(*this, chrome_, images_));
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
}

void NowPlayingController::service() {
    here_ = sources_.here();
    entries_ = nowPlayingEntries(NowPlayingLook{.here = here_ ? &*here_ : nullptr,
                                                .games = sources_.games(),
                                                .profile = sources_.profile(),
                                                .nameOf = sources_.nameOf,
                                                .now = std::chrono::system_clock::now()});
}

void NowPlayingController::press(const std::string& key, std::size_t action) {
    const auto entry = std::ranges::find(entries_, key, &NowPlayingEntry::key);
    if (entry == entries_.end() || action >= entry->actions.size()) {
        return;
    }
    switch (entry->actions[action]) {
    case NowPlayingAction::Resume:
        hooks_.resume();
        return;
    case NowPlayingAction::PlayHere: {
        const std::vector<library::Game>& games = sources_.games();
        const auto game = std::ranges::find(games, key, &library::Game::id);
        if (game != games.end()) {
            hooks_.playHere(*game);
        }
        return;
    }
    case NowPlayingAction::Close:
        confirmClose(*entry);
        return;
    }
}

void NowPlayingController::confirmClose(const NowPlayingEntry& entry) {
    const bool here = here_ && here_->game.id == entry.key;
    std::optional<library::Game> there;
    if (!here) {
        const std::vector<library::Game>& games = sources_.games();
        const auto game = std::ranges::find(games, entry.key, &library::Game::id);
        if (game == games.end()) {
            return;
        }
        there = *game;
    }
    std::string body = entry.players + ". ";
    body += there ? "The game closes on " + there->hostName + "; anything it has not saved is lost."
                  : std::string{"The game ends; anything it has not saved is lost."};
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    choices.push_back(gpu2d::ui::Dialog::Choice{.label = "Cancel",
                                                .chosen =
                                                    [] {
                                                    },
                                                .kind = gpu2d::ui::ButtonKind::Normal,
                                                .exits = true});
    choices.push_back(gpu2d::ui::Dialog::Choice{.label = "Close it",
                                                .chosen =
                                                    [this, there = std::move(there)] {
                                                        if (there) {
                                                            hooks_.closeThere(*there,
                                                                              sources_.profile());
                                                        } else {
                                                            hooks_.closeHere();
                                                        }
                                                    },
                                                .kind = gpu2d::ui::ButtonKind::Danger,
                                                .exits = false});
    navigator_.push(std::make_unique<gpu2d::ui::Dialog>("Close " + entry.title + "?",
                                                        std::move(body), std::move(choices)));
}

} // namespace opensu::app
