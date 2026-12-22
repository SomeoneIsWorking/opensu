#include "install_games_controller.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <tuple>
#include <utility>

#include "gpu2d/ui/screen.hpp"

#include "install_games_screen.hpp"
#include "library/text_fold.hpp"
#include "ui/message_text.hpp"

namespace opensu::app {
namespace {

/// The cells added at a time, a few screens of them.
constexpr std::size_t cellsAtOnce = 60;
/// How near the last cell the one on screen is when more are added.
constexpr std::size_t nearEnd = 20;

/// The games `text` names, best match first and then by title.
std::vector<const lan::wire::ListedGame*> find(const std::vector<lan::wire::ListedGame>& games,
                                               const std::string& text) {
    struct Hit {
        const lan::wire::ListedGame* game;
        int rank;
        std::string title;
    };
    const std::string needle = library::foldText(text);
    std::vector<Hit> hits;
    for (const lan::wire::ListedGame& game : games) {
        std::string title = library::foldText(game.title);
        const std::optional<int> rank =
            needle.empty() ? std::optional{0} : library::matchRank(title, needle);
        if (rank) {
            hits.push_back(Hit{.game = &game, .rank = *rank, .title = std::move(title)});
        }
    }
    std::ranges::sort(hits, [](const Hit& a, const Hit& b) {
        return std::tie(a.rank, a.title, a.game->id) < std::tie(b.rank, b.title, b.game->id);
    });
    std::vector<const lan::wire::ListedGame*> found;
    found.reserve(hits.size());
    for (const Hit& hit : hits) {
        found.push_back(hit.game);
    }
    return found;
}

} // namespace

const gpu2d::ui::Screen* InstallGamesController::screen() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto found = std::ranges::find_if(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const InstallGamesScreen*>(screen) != nullptr && !screen->closing();
    });
    return found == open.end() ? nullptr : *found;
}

bool InstallGamesController::isOpen() const {
    return screen() != nullptr;
}

bool InstallGamesController::open(const std::string& hostId) {
    lan::RemoteInstalls* const remote = remote_();
    if (remote == nullptr) {
        return false;
    }
    const std::vector<lan::RemoteInstalls::Offer> offers = remote->offers();
    const auto offer = std::ranges::find_if(offers, [&hostId](const auto& each) {
        return each.host.id == hostId;
    });
    if (offer == offers.end()) {
        return false;
    }
    host_ = offer->host;
    text_.clear();
    shown_ = cellsAtOnce;
    if (const gpu2d::ui::Screen* const shown = screen()) {
        navigator_.closeFrom(*shown);
    }
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<InstallGamesScreen>(*this, chrome_, images_));
    refresh();
    return true;
}

void InstallGamesController::close() {
    if (const gpu2d::ui::Screen* const shown = screen()) {
        // input-sound.md 3.4 Close: the player dismisses a panel.
        sounds_.play(audio::Effect::Close);
        navigator_.closeFrom(*shown);
    }
}

void InstallGamesController::edit(std::string text) {
    text_ = std::move(text);
    shown_ = cellsAtOnce;
    refresh();
}

InstallGamesController::Cell
InstallGamesController::cellOf(const lan::RemoteInstalls& remote,
                               const lan::wire::ListedGame& game) const {
    const InstallElsewhere::Job* const job = elsewhere_.jobOf(host_.id, game.id);
    const bool installing = job != nullptr && !lan::wire::isOver(job->status.stage);
    const std::optional<std::filesystem::path> cover = remote.cover(host_.id, game.cover);
    return Cell{.gameId = game.id,
                .title = game.title,
                .note = installing ? installingText(*job) : game.platform,
                .installing = installing,
                .token = game.cover,
                .cover = cover.value_or(std::filesystem::path{}),
                .coverComing = !game.cover.empty() && !cover};
}

void InstallGamesController::refresh() {
    if (!isOpen()) {
        return;
    }
    cells_.clear();
    found_ = 0;
    lan::RemoteInstalls* const remote = remote_();
    const std::vector<lan::RemoteInstalls::Offer> offers =
        remote != nullptr ? remote->offers() : std::vector<lan::RemoteInstalls::Offer>{};
    const auto offer = std::ranges::find_if(offers, [this](const auto& each) {
        return each.host.id == host_.id;
    });
    if (offer == offers.end()) {
        status_ = host_.name + " can't be reached now.";
        return;
    }
    if (offer->games == nullptr) {
        status_ = offer->problem.empty()
                      ? "Reading its games"
                      : "Its games can't be read. " + ui::sentence(offer->problem);
        return;
    }
    const std::vector<const lan::wire::ListedGame*> found = find(*offer->games, text_);
    found_ = found.size();
    for (std::size_t at = 0; at < std::min(found_, shown_); ++at) {
        cells_.push_back(cellOf(*remote, *found[at]));
    }
    if (offer->games->empty()) {
        status_ = "It has no games left to install.";
    } else if (found_ == 0) {
        status_ = "Nothing matches";
    } else {
        status_ = std::to_string(found_) + (found_ == 1 ? " game" : " games") + " it could install";
    }
}

void InstallGamesController::seen(std::size_t index) {
    lan::RemoteInstalls* const remote = remote_();
    if (remote == nullptr || index >= cells_.size()) {
        return;
    }
    const Cell& cell = cells_[index];
    if (cell.coverComing) {
        remote->wantCover(host_.id, cell.token);
    }
    if (index + nearEnd >= shown_ && shown_ < found_) {
        grow_ = true;
    }
}

void InstallGamesController::service() {
    if (std::exchange(grow_, false)) {
        shown_ += cellsAtOnce;
        refresh();
    }
}

void InstallGamesController::choose(std::size_t index) {
    if (index >= cells_.size()) {
        return;
    }
    const Cell cell = cells_[index];
    if (cell.installing) {
        elsewhere_.show(host_.id, cell.gameId);
    } else {
        elsewhere_.confirm(host_, cell.gameId, cell.title);
    }
}

} // namespace opensu::app
