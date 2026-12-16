// updates_controller — what the Updates screen holds and does: a tab per kind of update that
// applies here. Games lists the installed store games their store has a newer build of (S036)
// and updates one the way its details page does; openSU shows this build, the newest release
// and Update (`update::SelfUpdate`), where openSU can update itself.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "self_update.hpp"
#include "ui/row_widgets.hpp"
#include "ui/screen_stack.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class UpdatesController final : public ui::RowActions {
  public:
    /// An installed game its store has a newer build of.
    struct GameUpdate {
        std::string id;
        std::string title;
        /// The store's name ("Steam").
        std::string store;
    };

    struct Hooks {
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// The games with an update, in the library's order.
        std::function<std::vector<GameUpdate>()> games;
        /// Starts game `id`'s update as its details page's Update does, which tells the player.
        std::function<void(const std::string& id)> updateGame;
    };

    /// `self` is null where openSU cannot update itself; its tab is then left out.
    UpdatesController(gpu2d::ui::Navigator& navigator, const ui::Chrome& chrome,
                      update::SelfUpdate* self, audio::SdlSoundPlayer& sounds, Hooks hooks)
        : navigator_{navigator}, chrome_{chrome}, self_{self}, sounds_{sounds},
          hooks_{std::move(hooks)} {
    }

    /// Opens the screen on `tab` (the first when empty), focused on `row` when it is not empty.
    /// openSU's release is read again as it opens, unless a newer one is already known.
    void open(const std::string& tab = {}, const std::string& row = {});
    void close();
    [[nodiscard]] bool isOpen() const;
    /// Shows the rows again after something outside the screen changed one.
    void refresh();
    /// The chosen tab, or empty when the screen is closed.
    [[nodiscard]] std::string tab() const;
    /// Takes openSU's update news; the rows follow it. Main loop only.
    void service();

    /// The About row's value: the newer openSU there is, else how many games have an update.
    [[nodiscard]] std::string summary() const;

    // What the screen asks.
    [[nodiscard]] const std::vector<ui::SettingsCategory>& tabs();
    [[nodiscard]] const std::string& chosen() const noexcept {
        return chosen_;
    }
    void choose(const std::string& tab);
    void run(const std::string& id, int step) override;

  private:
    [[nodiscard]] ui::SettingsCategory gamesTab() const;
    [[nodiscard]] ui::SettingsCategory openSuTab() const;

    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    update::SelfUpdate* self_;
    audio::SdlSoundPlayer& sounds_;
    Hooks hooks_;
    std::string chosen_;
    std::optional<std::vector<ui::SettingsCategory>> tabs_;
    bool stale_{false};
};

} // namespace opensu::app
