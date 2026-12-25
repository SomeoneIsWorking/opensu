#include "mapping_chrome.hpp"

#include "gpu2d/fingerprint.hpp"

#include <cmath>

namespace opensu::ui {
namespace {

/// How far a finger drags to scroll a line, about the height of one.
constexpr float dragLineDp = 48.0f;

} // namespace

/// The page's whole window, where the pointer works it.
class MappingChrome::Surface final : public gpu2d::ui::Widget {
  public:
    explicit Surface(MappingChrome& owner) : Widget{"mapping/surface"}, owner_{owner} {
    }
    [[nodiscard]] bool pressable() const override {
        return true;
    }
    bool press(gpu2d::Point at, gpu2d::ui::ActContext& /*context*/) override {
        const MappingPress pressed =
            owner_.page_.press(Point{at.x, at.y}, owner_.room(), owner_.frame_.dp);
        if (owner_.pressed_) {
            owner_.pressed_(pressed);
        }
        return true;
    }
    [[nodiscard]] bool takesDrag(gpu2d::Point /*by*/) const override {
        return true;
    }
    void drag(gpu2d::Point /*at*/, gpu2d::Point by, gpu2d::ui::ActContext& /*context*/) override {
        owner_.scroll(-by.y / (dragLineDp * owner_.frame_.dp));
    }
    void release(gpu2d::Point /*velocity*/, gpu2d::ui::ActContext& /*context*/) override {
        owner_.scrolled_ = 0.0f;
    }
    bool wheel(float turned, gpu2d::ui::ActContext& /*context*/) override {
        owner_.scroll(-turned);
        return true;
    }

  private:
    MappingChrome& owner_;
};

void MappingChrome::scroll(float lines) {
    scrolled_ += lines;
    for (; std::abs(scrolled_) >= 1.0f; scrolled_ -= std::copysign(1.0f, scrolled_)) {
        page_.scroll(scrolled_ > 0.0f ? Direction::Down : Direction::Up, room(), frame_.dp);
    }
}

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
        root->part(std::make_unique<Surface>(*this), onCanvas(room()));
    }
    return root;
}

} // namespace opensu::ui
