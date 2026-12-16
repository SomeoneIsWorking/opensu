#include "corner_hints_chrome.hpp"

#include "gpu2d/fingerprint.hpp"

#include <string>
#include <vector>

#include "chrome_panel.hpp"

namespace opensu::ui {

std::optional<std::uint64_t> CornerHintsChrome::revision() const {
    gpu2d::Fingerprint out;
    out.add(live_);
    hud_.printHints(out);
    return out.value();
}

std::unique_ptr<gpu2d::ui::Widget> CornerHintsChrome::build(const gpu2d::ui::Theme& /*theme*/) {
    auto root = std::make_unique<ChromePanel>(ChromePanel::Draw{}, ChromePanel::Print{});
    if (!live_) {
        return root;
    }
    for (const Hud::PromptCell& cell : hud_.promptCells()) {
        const gamepad::Button button = cell.prompt.button;
        root->part(std::make_unique<ChromePart>(std::string{"hints/"} + cell.prompt.key,
                                                [this, button](gpu2d::ui::ActContext& /*context*/) {
                                                    if (press_) {
                                                        press_(button);
                                                    }
                                                }),
                   onCanvas(cell.hit));
    }
    return root;
}

} // namespace opensu::ui
