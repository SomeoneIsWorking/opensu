// folder_controller — the pages that change the player's folders (`library::PlayerFolders`): Add to
// folder (a tick per folder, so a game can be in several, and New folder), Go to folder, a name
// card for a new or renamed folder, the filters that fill an automatic folder, Change icon, Move to
// and the question before Delete. Every change is saved at once and the shelf shown again.
#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "keyboard_pad.hpp"
#include "library/game.hpp"
#include "library/game_filter.hpp"
#include "library/player_folders.hpp"
#include "preferences.hpp"
#include "ui/row_widgets.hpp"
#include "ui/screen_images.hpp"
#include "ui/screen_stack.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class FolderController final : public ui::RowActions {
  public:
    struct Parts {
        gpu2d::ui::Navigator& navigator;
        const ui::Chrome& chrome;
        ui::ScreenImages& images;
        KeyboardPad& keyboard;
        audio::SdlSoundPlayer& sounds;
        Preferences& preferences;
    };

    struct Hooks {
        /// `game` as the folders see it (`library::gameSlot` over the catalog).
        std::function<library::GameSlot(const library::Game& game)> slotOf;
        /// Shows folder `id` open in Library, with the game `gameId` focused when it is there.
        std::function<void(const std::string& id, const std::string& gameId)> show;
        std::function<void(const std::string& text, bool isError)> say;
        /// What the library offers to filter by.
        std::function<library::FilterChoices()> choices;
        /// How many games a filter holds now.
        std::function<std::size_t(const library::GameFilter&)> count;
    };

    FolderController(Parts parts, Hooks hooks)
        : navigator_{parts.navigator}, chrome_{parts.chrome}, images_{parts.images},
          keyboard_{parts.keyboard}, sounds_{parts.sounds}, preferences_{parts.preferences},
          hooks_{std::move(hooks)} {
    }

    /// The page of every folder, ticked where `game` is, and New folder at its foot.
    void addToFolder(const library::Game& game);
    /// Opens the folder `game` is in, or a page of them when it is in several.
    void goToFolder(const library::Game& game);
    /// Takes `game` out of folder `id`.
    void takeOut(const std::string& id, const library::Game& game);
    /// Puts `game` in Favourites, or takes it out.
    void favourite(const library::Game& game, bool on);
    /// Makes folder `id` a tab beside Home and Library, or stops it being one.
    void showAsTab(const std::string& id, bool on);

    /// Asks for a name and makes a folder inside `parent` (empty for the top).
    void newFolder(const std::string& parent);
    /// The page of the filters a new folder fills itself with.
    void newAutoFolder();
    /// The same page for folder `id`, at the filters that fill it.
    void changeFilter(const std::string& id);
    /// Asks for a name and makes the folder `filter` fills; opens the one there is.
    void newFolderOf(const library::GameFilter& filter);
    void rename(const std::string& id);
    /// The page of the icons a folder can have.
    void changeIcon(const std::string& id);
    /// The page of the places folder `id` can move to: the top, or another folder not inside it.
    void move(const std::string& id);
    /// Asks, then deletes folder `id`; its games stay in the library.
    void remove(const std::string& id);

    /// The pages' picks.
    void run(const std::string& id, int step) override;

    /// The pages' rows as they stand now, for the screens and the tests.
    [[nodiscard]] ui::SettingsCategory addPage() const;
    [[nodiscard]] ui::SettingsCategory goPage() const;
    [[nodiscard]] ui::SettingsCategory iconPage() const;
    [[nodiscard]] ui::SettingsCategory movePage() const;
    [[nodiscard]] ui::SettingsCategory filterPage() const;

  private:
    [[nodiscard]] library::PlayerFolders& folders() noexcept {
        return preferences_.values().folders;
    }
    [[nodiscard]] const library::PlayerFolders& folders() const noexcept {
        return preferences_.values().folders;
    }
    void pushPage(std::string id, ui::SettingsCategory (FolderController::*page)() const,
                  bool icons = false);
    /// Has the filters page's filters fill the folder it is for, or a new one.
    void takeFilter();
    /// Asks for a folder's name; `done` takes it.
    void askName(std::string title, std::string start, std::function<void(std::string)> done);
    void closeName();

    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
    KeyboardPad& keyboard_;
    audio::SdlSoundPlayer& sounds_;
    Preferences& preferences_;
    Hooks hooks_;
    /// The game the open page is for, and how the folders see it.
    std::optional<library::Game> game_;
    library::GameSlot slot_;
    /// The folder the open page is for; empty on the filters page of a new one.
    std::string folder_;
    /// What the filters page is at.
    library::GameFilter filter_;
    /// The name card's text.
    std::string draft_;
    std::function<void(std::string)> named_;
};

} // namespace opensu::app
