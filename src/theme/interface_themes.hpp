// interface_themes — the interface themes there are: the folders shipped under
// `<assets>/interface-themes/` (Backlit, the default, first) and each folder of the player's
// in `<data dir>/interface-themes/`, by the rule every kind of theme follows (`ThemeFolders`).
#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "interface_theme.hpp"
#include "theme_folders.hpp"

namespace opensu::theme {

/// The theme the shell shows when the player chose none.
inline constexpr std::string_view defaultInterfaceTheme = "backlit";

/// A theme and which of its sides shows; the side stands for the next theme when this has one look.
struct ThemeChoice {
    std::string id;
    Side side{Side::Dark};

    bool operator==(const ThemeChoice&) const = default;
};

class InterfaceThemes {
  public:
    InterfaceThemes(std::filesystem::path shipped, std::filesystem::path user)
        : folders_{std::move(shipped), std::move(user), defaultInterfaceTheme} {
    }

    /// Every theme that opens now: the shipped ones, the default first, then the player's; a
    /// folder that breaks the format is left out.
    [[nodiscard]] std::vector<std::shared_ptr<const InterfaceTheme>> list(Side side) const;

    /// The theme and side `id` (empty for the default) stands for: a former light or dark theme's
    /// id is its theme on that side, and without `side` a theme is on the side it had before it
    /// had two, dark for the rest.
    [[nodiscard]] ThemeChoice choiceOf(std::string_view id, std::optional<Side> side) const;

    /// The theme `id` (empty for the default) on `side`; nothing, with `error` saying why, when it
    /// does not open.
    [[nodiscard]] std::shared_ptr<const InterfaceTheme> open(std::string_view id, Side side,
                                                             std::string& error) const;

    /// The theme `choice` names, or the default with the refusal logged when it does not open; the
    /// default built from the tokens' own defaults when even that one is gone.
    [[nodiscard]] std::shared_ptr<const InterfaceTheme>
    openOrDefault(const ThemeChoice& choice) const;

    /// Where the player's own themes go.
    [[nodiscard]] const std::filesystem::path& userFolder() const noexcept {
        return folders_.userRoot();
    }

    /// The id a theme in the folder `folder` there is listed by.
    [[nodiscard]] std::string userId(std::string_view folder) const {
        return folders_.userId(folder);
    }

  private:
    ThemeFolders folders_;
};

} // namespace opensu::theme
