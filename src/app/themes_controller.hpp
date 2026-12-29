// themes_controller — the owner of Get more themes, the page Settings › Appearance opens over
// itself: the themes there are to get (`catalogue::Downloads`) and what each can do here now, and
// the steps the page's buttons take. A theme gets used only when the player says so; removing the
// one in use goes back to the default first, and one updated while in use is shown anew.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "artwork/web_pictures.hpp"
#include "catalogue/downloads.hpp"
#include "interface_theme_settings.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

/// A theme as the page shows it.
struct OfferedTheme {
    catalogue::Entry theme;
    /// openSU put it here, and it is as it was put.
    bool installed{false};
    /// A folder of its name is the player's own.
    bool taken{false};
    bool update{false};
    bool inUse{false};
    /// What is being done to it now, and how far a download is; empty for nothing.
    std::string doing;
    /// Whether that can be called off.
    bool cancels{false};

    bool operator==(const OfferedTheme&) const = default;
};

class ThemesController {
  public:
    struct Parts {
        gpu2d::ui::Navigator& navigator;
        const ui::Chrome& chrome;
        ui::ScreenImages& images;
        artwork::WebPictures& pictures;
        catalogue::Downloads& downloads;
        InterfaceThemeSettings& settings;
        /// A toast.
        std::function<void(std::string text, bool error)> say;
        /// The themes here, or the updates waiting, changed.
        std::function<void()> changed;
    };

    explicit ThemesController(Parts parts);

    /// Opens the page and reads the list anew.
    void open();
    [[nodiscard]] bool isOpen() const;
    /// Each frame: the list again when something changed; what ended is told; once the page has
    /// closed, pictures nobody waits for are not fetched.
    void service();
    /// Reads the list again.
    void refresh();

    [[nodiscard]] const std::vector<OfferedTheme>& themes() const noexcept {
        return shown_;
    }
    [[nodiscard]] const OfferedTheme* find(std::string_view id) const;
    /// How the list stands; empty when it is as published.
    [[nodiscard]] std::string status() const;
    /// What stands in place of an empty list.
    [[nodiscard]] std::string nothing() const;
    [[nodiscard]] std::size_t updates() const noexcept {
        return updates_;
    }
    /// The theme's picture; empty until it is here.
    [[nodiscard]] std::filesystem::path picture(const OfferedTheme& theme);
    [[nodiscard]] bool pictureLoading(const catalogue::Entry& theme) const;
    /// Changes with everything the page shows.
    [[nodiscard]] std::uint64_t revision() const;

    /// Opens the page of the theme `id`; false when there is none.
    bool details(const std::string& id);

    /// Gets the theme `id`, or its update.
    void get(const std::string& id);
    void cancel(const std::string& id);
    /// Shows openSU in the theme `id`, or in the default again when it is in use.
    void use(const std::string& id);
    void remove(const std::string& id);

  private:
    void rebuild();
    void tell(const catalogue::Downloads::Ended& ended);
    [[nodiscard]] bool inUse(std::string_view id);

    Parts parts_;
    std::uint64_t generation_{0};
    std::uint64_t revision_{0};
    /// The id of the theme in force as the list was built.
    std::string current_;
    bool wasOpen_{false};
    catalogue::Downloads::Reading reading_{catalogue::Downloads::Reading::NotAsked};
    std::vector<OfferedTheme> shown_;
    std::size_t updates_{0};
};

} // namespace opensu::app
