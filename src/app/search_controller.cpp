#include "search_controller.hpp"

#include <algorithm>
#include <iterator>
#include <memory>

#include "search_screen.hpp"

namespace opensu::app {

bool SearchController::isOpen() const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    return std::ranges::any_of(open, [](const gpu2d::ui::Screen* screen) {
        return dynamic_cast<const SearchScreen*>(screen) != nullptr;
    });
}

void SearchController::open() {
    if (isOpen()) {
        return;
    }
    scope_.reset();
    scopeText_.clear();
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<SearchScreen>(*this, chrome_));
    refresh();
    keyboard_.open();
}

void SearchController::open(SearchScope scope) {
    if (isOpen()) {
        return;
    }
    scope_ = std::move(scope);
    scopeText_.clear();
    results_.clear();
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<SearchScreen>(*this, chrome_));
    keyboard_.open();
}

std::string SearchController::placeholder() const {
    return scope_ ? scope_->placeholder : std::string{"Games, consoles, folders and settings"};
}

void SearchController::close() {
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (dynamic_cast<const SearchScreen*>(screen) != nullptr) {
            // input-sound.md 3.4 Close: the player dismisses a panel.
            sounds_.play(audio::Effect::Close);
            navigator_.closeFrom(*screen);
            return;
        }
    }
}

void SearchController::dismissed() {
    if (isOpen() && navigator_.focused() == SearchScreen::fieldId) {
        close();
    }
}

void SearchController::refresh() {
    if (scope_) {
        results_ = scopeText_.empty() ? std::vector<SearchResult>{} : scope_->find(scopeText_);
        return;
    }
    hooks_.reshow(0);
    results_.clear();
    if (!searching()) {
        return;
    }
    results_ = hooks_.results();
    std::ranges::move(hooks_.settings(text()), std::back_inserter(results_));
}

void SearchController::edit(std::string text) {
    if (text.starts_with(' ') || text.find("  ") != std::string::npos) {
        return;
    }
    (scope_ ? scopeText_ : preferences_.values().view.search) = std::move(text);
    refresh();
}

void SearchController::toResults() {
    if (!results_.empty()) {
        navigator_.focus(SearchScreen::resultId(0));
    }
}

void SearchController::openResult(std::size_t index) {
    if (scope_) {
        const std::optional<SearchScope> scope = scope_;
        const std::optional<SearchResult> picked =
            index < results_.size() ? std::optional{results_[index]} : std::nullopt;
        close();
        if (picked) {
            scope->open(*picked);
        }
        return;
    }
    close();
    if (index < results_.size() && results_[index].setting) {
        const SearchResult picked = results_[index];
        hooks_.openSetting(picked.category, picked.row, picked.pages);
        return;
    }
    hooks_.openTile(index);
}

bool SearchController::clear() {
    if (!searching()) {
        return false;
    }
    preferences_.values().view.search.clear();
    results_.clear();
    hooks_.reshow(0);
    return true;
}

} // namespace opensu::app
