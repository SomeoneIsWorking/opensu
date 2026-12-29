// interface_theme_settings — the one owner of the interface theme in force: Settings › Appearance ›
// Interface theme steps through the themes there are (`theme::InterfaceThemes`), and `current`
// is the chosen one opened, or the default when it does not open; of which side of it shows (Dark
// mode, for a theme that has two); of its interface style, kept for each theme; and of whether the
// screen takes the focused game's colours (Colour from the game). Choosing a theme gives back what
// it sets to the theme: the scroll mode and the interface sounds the player had picked.
#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "config/config.hpp"
#include "preferences.hpp"
#include "theme/interface_themes.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class InterfaceThemeSettings {
  public:
    /// The shipped themes are read from `shipped`, the player's from `user`; `changed` runs when
    /// the choice changed. A style from before each theme kept its own goes to the theme in use.
    InterfaceThemeSettings(Preferences& preferences, std::filesystem::path shipped,
                           std::filesystem::path user, std::function<void()> changed);

    /// The Appearance page's rows: the theme, its dark side when it has two, and whether the screen
    /// takes the games' colours.
    [[nodiscard]] ui::SettingsRow row();
    [[nodiscard]] std::optional<ui::SettingsRow> darkModeRow();
    [[nodiscard]] std::optional<ui::SettingsRow> gameColoursRow();
    [[nodiscard]] static bool owns(const std::string& id);
    /// Steps through the themes, wrapping, A forward; or flips its side or the games' colours.
    void run(const std::string& id, int step);

    /// The row under them that opens the page of themes to get, which `getMoreId` names; `updates`
    /// of the ones here have a newer version.
    [[nodiscard]] static ui::SettingsRow getMoreRow(std::size_t updates);
    static constexpr std::string_view getMoreId = "appearance.getthemes";

    /// Shows the theme `id` from now on; empty for the default.
    void choose(const std::string& id);
    /// The id a theme in the folder `folder` of the player's themes has here.
    [[nodiscard]] std::string idOf(std::string_view folder) const {
        return themes_.userId(folder);
    }
    /// The player's themes' folder.
    [[nodiscard]] const std::filesystem::path& folder() const noexcept {
        return themes_.userFolder();
    }
    /// The theme in force was replaced in its folder: it is opened again.
    void reopen();

    /// The theme in force, opened again only when the choice changed.
    [[nodiscard]] std::shared_ptr<const theme::InterfaceTheme> current();

    /// Whether the screen takes the focused game's colours: the player's choice, in a theme that
    /// does not keep its own.
    [[nodiscard]] bool gameColours();

    /// The interface style shown: the one the player picked for this theme, else the theme's own.
    [[nodiscard]] config::InterfaceStyle style();
    /// The styles the theme works in.
    [[nodiscard]] const std::vector<config::InterfaceStyle>& styles();
    /// Shows this theme in `style` from now on; the caller saves it.
    void pickStyle(config::InterfaceStyle style);

    /// How the home grid scrolls: the player's choice, else `environment`'s, else the theme's.
    [[nodiscard]] config::HomeMode homeMode(std::optional<config::HomeMode> environment);

  private:
    /// The theme and side the settings stand for.
    [[nodiscard]] theme::ThemeChoice choice() const;
    /// Keeps `id` on `side`.
    void keep(const std::string& id, theme::Side side);

    Preferences& preferences_;
    theme::InterfaceThemes themes_;
    std::function<void()> changed_;
    /// The settings `current_` was opened for.
    std::string opened_;
    std::optional<bool> openedDark_;
    std::shared_ptr<const theme::InterfaceTheme> current_;
};

} // namespace opensu::app
