// shelf_options — what shapes the shelf: the interface style, what stands behind covers that do
// not fit, Home's layout, the icon size, the pin, the sort and the filter
// (`filter_rows`). Settings and the Filter and layout panel show these rows; a change is kept at
// once and reaches the shelf behind.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "config/config.hpp"
#include "library/library_query.hpp"
#include "library/sections.hpp"
#include "preferences.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

inline constexpr std::string_view optionStyleId = "interfaceStyle";
inline constexpr std::string_view optionCoverBehindId = "coverBehind";
inline constexpr std::string_view optionHomeLayoutId = "homeLayout";
inline constexpr std::string_view optionIconSizeId = "iconSize";
inline constexpr std::string_view optionPinId = "pinDock";
inline constexpr std::string_view optionSortId = "sort";
inline constexpr std::string_view optionListSortId = "listSort";
inline constexpr std::string_view optionInstalledFirstId = "installedFirst";
inline constexpr std::string_view optionMakeFolderId = "filterFolder";
inline constexpr std::string_view optionClearFilterId = "filterClear";

class ShelfOptions {
  public:
    /// What a change asks of the shell app.
    struct Hooks {
        /// Gives the screen the layout, pin and icon size the settings now hold.
        std::function<void()> applyLayout;
        /// What the library offers to filter by.
        std::function<library::FilterChoices()> filterChoices;
        /// Makes a folder of the games a filter holds.
        std::function<void(const library::GameFilter&)> makeFolder;
        /// The interface style in force, the ones the theme works in, and picking one of them.
        std::function<config::InterfaceStyle()> style;
        std::function<std::vector<config::InterfaceStyle>()> styles;
        std::function<void(config::InterfaceStyle)> pickStyle;
        /// Home's layout in force: the player's, else the environment's, else the theme's.
        std::function<config::HomeMode()> homeMode;
        /// The pictures the styles are shown with.
        std::function<ui::PreviewArt()> previews;
    };

    ShelfOptions(Preferences& preferences, Hooks hooks)
        : preferences_{preferences}, hooks_{std::move(hooks)} {
    }

    /// Whether the interface style takes Home's layout and the pin: iiSU's.
    [[nodiscard]] bool tiled() const;
    /// Whether it takes the icon size: iiSU's tiles, Showcase's and Wall's covers.
    [[nodiscard]] bool sized() const;
    /// Whether it orders Library and the folders by a sort of its own: Split's list.
    [[nodiscard]] bool listed() const;

    /// The styles the theme works in; nothing for a theme with one.
    [[nodiscard]] std::optional<ui::SettingsRow> style() const;
    /// The same with the pictures the styles are shown with.
    [[nodiscard]] std::optional<ui::SettingsRow> picturedStyle() const;
    // Each other row, `note` under its label.
    [[nodiscard]] ui::SettingsRow coverBehind(std::string note = {}) const;
    [[nodiscard]] ui::SettingsRow homeLayout(std::string note = {}) const;
    [[nodiscard]] ui::SettingsRow iconSize(std::string note = {}) const;
    [[nodiscard]] ui::SettingsRow pin(std::string note = {}) const;
    [[nodiscard]] ui::SettingsRow sort(std::string note = {}) const;
    /// The order of Split's list.
    [[nodiscard]] ui::SettingsRow listSort(std::string label, std::string note = {}) const;
    [[nodiscard]] ui::SettingsRow installedFirst(std::string note = {}) const;
    /// The shelf's filter rows.
    [[nodiscard]] std::vector<ui::SettingsRow> filters() const;

    /// The filter rows, and once one is set a folder of its games and Clear filters; then the rows
    /// that do something on `section`: with iiSU's style Home's layout there and Library's pin
    /// elsewhere; the icon size where the style takes it; Split's own sort off Home.
    [[nodiscard]] std::vector<ui::SettingsRow> rowsFor(library::Section section) const;

    /// Acts on row `id`, `step` places on; false when it is not one of these rows.
    bool run(const std::string& id, int step);
    /// Sets the slider `id` to `level`; false when it is not one of these rows.
    bool setLevel(const std::string& id, int level);

  private:
    /// Keeps a change the screen takes from the settings.
    void lookChanged();

    Preferences& preferences_;
    Hooks hooks_;
};

} // namespace opensu::app
