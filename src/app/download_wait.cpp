#include "download_wait.hpp"

#include <algorithm>
#include <memory>
#include <utility>

#include "downloads_controller.hpp"
#include "library/game_builds.hpp"

namespace opensu::app {
namespace {

bool live(const DownloadRow* row) {
    return row != nullptr && !ended(row->state);
}

} // namespace

const DownloadRow* DownloadWait::wineRow() const {
    const std::vector<DownloadRow>& rows = board_.rows();
    const auto found = std::ranges::find(rows, DownloadKind::WineRunner, &DownloadRow::kind);
    return found == rows.end() ? nullptr : &*found;
}

bool DownloadWait::lacksWine(const library::Game& game) const {
    return game.windowsInstall && hooks_.lacksWine(game);
}

bool DownloadWait::waitsFor(const library::Game& game) const {
    if (!game.installed) {
        return board_.installing(library::buildKey(game));
    }
    return live(wineRow()) && lacksWine(game);
}

const DownloadRow* DownloadWait::row() const {
    const DownloadRow* const install = board_.find(library::buildKey(game_));
    const DownloadRow* const wine = wineRow();
    if (!game_.installed) {
        // The install waits in its queue while Wine comes down before it.
        return live(install) && install->waiting && live(wine) ? wine : install;
    }
    return wine;
}

bool DownloadWait::ready() const {
    return game_.installed && !lacksWine(game_);
}

ui::ProgressCard DownloadWait::card() const {
    ui::ProgressCard card{.title = game_.title, .line = {}, .fraction = {}, .leave = "Hide"};
    if (ready()) {
        card.line = "Ready to play";
        card.choices = {{"wait/play", "Play", [this] {
                             hooks_.play(game_);
                         }}};
        return card;
    }
    const DownloadRow* const now = row();
    if (now == nullptr || now->state == DownloadState::Finished) {
        // The library is being read again.
        card.line = "Finishing";
        return card;
    }
    const DownloadsEntry entry = entryOf(*now);
    const bool wine = now->kind == DownloadKind::WineRunner;
    if (wine && entry.failed) {
        card.line = entry.figures;
    } else {
        card.line = wine ? "Downloading " + now->title + " first" : entry.state;
        if (!entry.figures.empty()) {
            card.line += "  ·  " + entry.figures;
        }
    }
    if (entry.failed) {
        card.choices = {{"wait/again", "Try again", [this] {
                             hooks_.again(game_);
                         }}};
        return card;
    }
    if (now->fraction) {
        card.fraction = static_cast<float>(std::clamp(*now->fraction, 0.0, 1.0));
    }
    card.barWithChoices = true;
    card.choices = {{"wait/hide", "Hide", {}}, {"wait/cancel", "Cancel download", [this] {
                                                    hooks_.cancel(game_);
                                                }}};
    return card;
}

void DownloadWait::open(const library::Game& game) {
    close();
    game_ = game;
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<ui::ProgressScreen>(
        std::string{cardId},
        [this] {
            ui::ProgressCard now = card();
            for (ui::ProgressChoice& choice : now.choices) {
                choice.pressed = [this, does = std::move(choice.pressed),
                                  stays = choice.id == "wait/again"] {
                    if (!stays) {
                        close();
                    }
                    if (does) {
                        does();
                    }
                };
            }
            return now;
        },
        [this] {
            close();
        }));
}

bool DownloadWait::isOpen() const {
    return std::ranges::any_of(navigator_.screens(), [](const gpu2d::ui::Screen* screen) {
        return screen->id() == cardId && !screen->closing();
    });
}

void DownloadWait::close() {
    for (const gpu2d::ui::Screen* const screen : navigator_.screens()) {
        if (screen->id() == cardId) {
            navigator_.closeFrom(*screen);
            return;
        }
    }
}

void DownloadWait::service() {
    if (!isOpen()) {
        return;
    }
    if (std::optional<library::Game> now = hooks_.find(game_.id)) {
        game_ = library::buildNamed(*now, library::buildKey(game_));
    }
    if (const DownloadRow* const now = row();
        !ready() && now != nullptr && now->state == DownloadState::Cancelled) {
        close();
    }
}

} // namespace opensu::app
