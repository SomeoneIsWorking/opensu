// browser_shortcuts — the pages openSU's browser opens by name while playing: the Settings › System
// › Browser page that lists, names, points and removes them, and their rows on Quick settings' Game
// tab, each opening its address for the game in front (`library::filledAddress`). One whose
// address the game cannot fill is not offered there.
#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "keyboard_pad.hpp"
#include "library/game.hpp"
#include "preferences.hpp"
#include "ui/row_widgets.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class BrowserShortcuts final : public ui::RowActions {
  public:
    struct Hooks {
        /// The game in front, or null.
        std::function<const library::Game*()> game;
        /// Whether the browser can open now, over the game or by itself.
        std::function<bool()> offered;
        /// Opens `address` in the browser; false with `failure` when it cannot.
        std::function<bool(const std::string& address, std::string& failure)> open;
        /// The list changed: the pages showing it are built again.
        std::function<void()> changed;
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
    };

    BrowserShortcuts(Preferences& preferences, gpu2d::ui::Navigator& navigator,
                     KeyboardPad& keyboard, audio::SdlSoundPlayer& sounds, Hooks hooks)
        : preferences_{preferences}, navigator_{navigator}, keyboard_{keyboard}, sounds_{sounds},
          hooks_{std::move(hooks)} {
    }

    static constexpr std::string_view categoryId = "browser";

    /// The Settings category; a shortcut's own page by its id.
    [[nodiscard]] ui::SettingsCategory page() const;
    [[nodiscard]] std::optional<ui::SettingsCategory> subPage(const std::string& id) const;
    [[nodiscard]] static bool owns(const std::string& id);
    /// A row for each shortcut that can open now; pressing one opens it.
    [[nodiscard]] std::vector<ui::SettingsRow> quickRows() const;
    void run(const std::string& id, int step) override;

  private:
    /// What an entry card asks for.
    enum class Asked : std::uint8_t { Name, Address, NewName, NewAddress };

    void open(std::size_t at);
    void ask(Asked asked, std::size_t at);
    void submit();
    /// Keeps `text` for what the card asked; false when it cannot be, the player told why.
    [[nodiscard]] bool keep(const std::string& text);
    void remove(std::size_t at);
    void closeCard();
    void save(std::vector<settings::BrowserShortcut> shortcuts);

    Preferences& preferences_;
    gpu2d::ui::Navigator& navigator_;
    KeyboardPad& keyboard_;
    audio::SdlSoundPlayer& sounds_;
    Hooks hooks_;
    Asked asked_{Asked::Name};
    /// The shortcut the card changes, and its text as the card edits it.
    std::size_t at_{};
    std::string draft_;
    /// A new shortcut's name while its address is asked for.
    std::string newName_;
};

} // namespace opensu::app
