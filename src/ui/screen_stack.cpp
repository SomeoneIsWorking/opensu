#include "screen_stack.hpp"

#include "interface_theme.hpp"

namespace opensu::ui {

void ScreenStack::layout(Clock::time_point now, const gpu2d::Rect& window, float covered,
                         Density density, const theme::InterfaceTheme& tokens, Chrome chrome,
                         bool touch, const gpu2d::ui::Insets& safe) {
    chrome_ = chrome;
    navigator_.setTouch(touch);
    navigator_.setTheme(interfaceTheme(density, tokens));
    navigator_.setTime(std::chrono::duration<double>(now.time_since_epoch()).count());
    navigator_.layout(window, covered, safe);
    if (!navigator_.visible()) {
        images_.clear();
    }
}

void ScreenStack::paintPages(Canvas& canvas) {
    navigator_.paintPages(canvas);
}

void ScreenStack::paintOverlays(Canvas& canvas) {
    navigator_.paintOverlays(canvas);
}

void ScreenStack::print(gpu2d::Fingerprint& out, Clock::time_point now) const {
    navigator_.print(out);
    if (images_.pending() > 0) {
        out.add(now);
    }
}

} // namespace opensu::ui
