// shelf_panel_screen — the page's filters, layout and sort in a panel at the right edge, from
// Select or the Filter prompt on Home and Library: `ShelfOptions`' rows for the section showing,
// each change kept at once and seen on the shelf behind, and Refresh the library. B, Select or a
// tap beside it closes it.
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "library/sections.hpp"
#include "shelf_options.hpp"
#include "ui/row_widgets.hpp"

namespace opensu::app {

class ShelfPanelScreen final : public gpu2d::ui::Screen, public ui::RowActions {
  public:
    static constexpr const char* screenId = "shelfPanel";

    /// `refresh` lists the stores again.
    ShelfPanelScreen(ShelfOptions& options, library::Section section, std::function<void()> refresh)
        : Screen{screenId, "Filter and layout"}, options_{options}, section_{section},
          refresh_{std::move(refresh)} {
    }

    [[nodiscard]] std::optional<std::uint64_t> revision() const override;
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget> build(const gpu2d::ui::Theme& theme) override;
    [[nodiscard]] gpu2d::Rect area(const gpu2d::Rect& viewport,
                                   const gpu2d::ui::Theme& theme) const override;
    [[nodiscard]] bool overlay() const override {
        return true;
    }
    void paintBackdrop(gpu2d::ui::Painter& painter, const gpu2d::Rect& viewport) const override;
    bool act(gpu2d::ui::Action action, gpu2d::ui::ActContext& context) override;
    [[nodiscard]] std::vector<gpu2d::ui::Hint> hints() const override;
    [[nodiscard]] std::string initialFocus() const override;

    void run(const std::string& id, int step) override;
    void setLevel(const std::string& id, int level) override;

  private:
    gpu2d::ui::ModelRevision<std::vector<ui::SettingsRow>> seen_;
    ShelfOptions& options_;
    library::Section section_;
    std::function<void()> refresh_;
};

} // namespace opensu::app
