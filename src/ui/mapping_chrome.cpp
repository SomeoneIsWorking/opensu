#include "mapping_chrome.hpp"

#include "gpu2d/fingerprint.hpp"

namespace opensu::ui {

std::optional<std::uint64_t> MappingChrome::revision() const {
    gpu2d::Fingerprint out;
    out.add(page_.isOpen());
    out.add(frame_.width);
    out.add(frame_.height);
    return out.value();
}

std::unique_ptr<gpu2d::ui::Widget> MappingChrome::build(const gpu2d::ui::Theme& /*theme*/) {
    auto root = std::make_unique<ChromePanel>(
        [this](gpu2d::ui::Painter& painter) {
            painter_.paint(painter.canvas, page_, Point{frame_.width, frame_.height}, frame_.dp,
                           fade_.look(frame_.now));
        },
        [this](gpu2d::ui::PrintContext& context) {
            if (fade_.visible(frame_.now)) {
                context.out.add(context.now);
            }
        });
    if (page_.isOpen()) {
        root->solid(gpu2d::Rect{0.0f, 0.0f, frame_.width, frame_.height});
    }
    return root;
}

} // namespace opensu::ui
