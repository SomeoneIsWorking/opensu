// mod_browse_screen — the mods of a site on the interface toolkit: Browse's controls, cards and
// pages for `ModsScreen`, and a mod's own page there with its files to install and what it needs.
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/screen.hpp"

#include "mods_controller.hpp"
#include "ui/page_frame.hpp"
#include "ui/screen_images.hpp"

namespace opensu::app {

/// What a site's mod is called on the page, before its id there.
inline constexpr std::string_view siteModPrefix{"mods/site/"};

/// Adds the list of the site chosen, with its controls, to `body`.
void addSiteMods(gpu2d::ui::Column& body, const gpu2d::ui::Theme& theme, const ui::Chrome& chrome,
                 ui::ScreenImages& images, ModsController& controller);

class SiteModScreen final : public gpu2d::ui::Screen {
  public:
    SiteModScreen(ModsController& controller, const ui::Chrome& chrome, ui::ScreenImages& images,
                  std::string mod);

    /// Its id at the site.
    [[nodiscard]] const std::string& mod() const noexcept {
        return mod_;
    }
    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] std::string initialFocus() const override;

  private:
    void addFacts(gpu2d::ui::Column& column, const gpu2d::ui::Theme& theme,
                  const ModBrowserView::Page& page);
    void addFiles(gpu2d::ui::Column& column, const gpu2d::ui::Theme& theme,
                  const port::SiteMod& mod);
    void addNeeds(gpu2d::ui::Column& column, const port::SiteMod& mod);

    ModsController& controller_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
    std::string mod_;
};

} // namespace opensu::app
