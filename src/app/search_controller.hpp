// search_controller — iiSU's Global Search (`g73.b`, `kl2.a`; screens.md) on the interface toolkit:
// a card over the home screen with the search field and its results under it. It opens with the
// on-screen keyboard up; the text goes into the view's search as it is typed, so the grid behind
// narrows, and closing the card leaves the results showing. Submit (Enter, or the keyboard's Done)
// goes to the first result; A on a result closes the card and presses A on its tile. The Settings
// categories and rows the text names follow the tiles, and A on one opens Settings there. Opened
// on a `SearchScope`, it searches one menu instead and leaves the shelf alone.
#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "keyboard_pad.hpp"
#include "preferences.hpp"
#include "search_scope.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

/// The most bytes a search holds.
inline constexpr std::size_t searchMostLength = 64;

class SearchController {
  public:
    struct Hooks {
        /// Shows the shelf again, focusing `focus`, after the search text changed.
        std::function<void(std::size_t focus)> reshow;
        /// The tiles the grid shows now, as lines of the results.
        std::function<std::vector<SearchResult>()> results;
        /// Focuses tile `index` and presses A on it.
        std::function<void(std::size_t index)> openTile;
        /// The Settings categories and rows `text` matches, best first.
        std::function<std::vector<SearchResult>(const std::string& text)> settings;
        /// Opens Settings on `category`, then each of `pages`, with `row` focused.
        std::function<void(const std::string& category, const std::string& row,
                           const std::vector<std::string>& pages)>
            openSetting;
    };

    /// What the search acts on and through.
    struct Parts {
        gpu2d::ui::Navigator& navigator;
        const ui::Chrome& chrome;
        KeyboardPad& keyboard;
        audio::SdlSoundPlayer& sounds;
        Preferences& preferences;
    };

    SearchController(Parts parts, Hooks hooks)
        : navigator_{parts.navigator}, chrome_{parts.chrome}, keyboard_{parts.keyboard},
          sounds_{parts.sounds}, preferences_{parts.preferences}, hooks_{std::move(hooks)} {
        keyboard_.onDismissed([this] {
            dismissed();
        });
    }

    /// Opens the card on the search in use, with the keyboard up.
    void open();
    /// Opens the card on `scope` alone, empty; the shelf and its search are left as they are.
    void open(SearchScope scope);
    /// Closes the card, leaving the search applied.
    void close();
    [[nodiscard]] bool isOpen() const;

    /// Drops the search and shows the unnarrowed shelf. Reports whether there was one.
    bool clear();
    /// Whether a search is applied, which is when its results are what the grid shows.
    [[nodiscard]] bool searching() const noexcept {
        return !preferences_.values().view.search.empty();
    }

    // What the card asks.
    [[nodiscard]] const std::string& text() const noexcept {
        return scope_ ? scopeText_ : preferences_.values().view.search;
    }
    /// What the field says while empty.
    [[nodiscard]] std::string placeholder() const;
    /// The field changed to `text`; a leading or doubled space is refused.
    void edit(std::string text);
    [[nodiscard]] const std::vector<SearchResult>& results() const noexcept {
        return results_;
    }
    /// Submit: the focus goes to the first result.
    void toResults();
    /// Opens result `index`: closes the card and presses A on its tile, or opens Settings there.
    void openResult(std::size_t index);

  private:
    /// Searches again and lists the results.
    void refresh();
    /// The card and its keyboard are one: B closing the keyboard on its field closes the card.
    void dismissed();

    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    KeyboardPad& keyboard_;
    audio::SdlSoundPlayer& sounds_;
    Preferences& preferences_;
    Hooks hooks_;
    std::vector<SearchResult> results_;
    /// The menu the open card searches instead of the shelf, and what is typed for it.
    std::optional<SearchScope> scope_;
    std::string scopeText_;
};

} // namespace opensu::app
