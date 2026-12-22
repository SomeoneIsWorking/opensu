#include "wall_sidebar.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "gpu2d/ui/text_fit.hpp"

#include "control_mark.hpp"
#include "round_shape.hpp"
#include "wall_layout.hpp"

namespace opensu::ui {
namespace {

// Lengths in the layout's units, as drawn at 1280 x 800; the open form's are its own.
constexpr float openWidth = 264.0f;
constexpr float boxInset = 8.0f;
constexpr float boxSize = 44.0f;
constexpr float boxGap = 10.0f;
constexpr float boxRadius = 12.0f;
constexpr float underSize = 38.0f;
constexpr float underGap = 4.0f;
constexpr float listTop = 52.0f;
constexpr float footBottom = 5.0f;
constexpr float markSize = 22.0f;
constexpr float underMark = 18.0f;
constexpr float nameSize = 16.0f;
constexpr float countSize = 13.0f;
constexpr float nameGap = 12.0f;
constexpr float countInset = 14.0f;
constexpr float outline = 2.0f;

constexpr float closedFill = 0.69f;
constexpr float openFill = 0.94f;
constexpr float darker = 0.50f;
constexpr float focusFill = 0.16f;
constexpr float countShare = 0.60f;
constexpr Colour restInk = unpack(0xb9b4cc);

} // namespace

void WallSidebar::setFrame(const Frame& frame) {
    frame_ = frame;
    scroll_.snap(std::clamp(scroll_.target(), 0.0f, mostScroll(open_.value())));
}

void WallSidebar::setPlaces(std::vector<WallPlace> places, std::string shown) {
    places_ = std::move(places);
    shown_ = std::move(shown);
    if (std::ranges::find(places_, focus_, &WallPlace::id) == places_.end()) {
        focus_ = shown_;
    }
    scroll_.snap(std::clamp(scroll_.target(), 0.0f, mostScroll(open_.value())));
}

void WallSidebar::enter() {
    if (within_) {
        return;
    }
    within_ = true;
    focus_ = shown_;
    const auto shown = std::ranges::find(places_, shown_, &WallPlace::id);
    group_ = shown == places_.end() ? std::string{} : shown->under;
    open_.retarget(1.0f);
    keepInView(focus_);
}

void WallSidebar::leave() {
    within_ = false;
    open_.retarget(0.0f);
    const auto shown = std::ranges::find(places_, shown_, &WallPlace::id);
    keepInView(shown == places_.end() || shown->under.empty() ? shown_ : shown->under);
}

const WallPlace* WallSidebar::focused() const {
    const auto at = std::ranges::find(places_, focus_, &WallPlace::id);
    return at == places_.end() ? nullptr : &*at;
}

bool WallSidebar::focusedIsShown() const {
    return focus_ == shown_;
}

std::size_t WallSidebar::indexOf(std::string_view id) const {
    const std::vector<const WallPlace*> all = listed();
    const auto at = std::ranges::find(all, id, [](const WallPlace* place) {
        return std::string_view{place->id};
    });
    return at == all.end() ? 0 : static_cast<std::size_t>(at - all.begin());
}

bool WallSidebar::move(int by) {
    const std::ptrdiff_t to = static_cast<std::ptrdiff_t>(indexOf(focus_)) + by;
    return to >= 0 && focus(static_cast<std::size_t>(to));
}

bool WallSidebar::focus(std::size_t index) {
    const std::vector<const WallPlace*> all = listed();
    if (index >= all.size() || (within_ && all[index]->id == focus_)) {
        return false;
    }
    const std::string id = all[index]->id;
    enter();
    focus_ = id;
    keepInView(focus_);
    return true;
}

void WallSidebar::toggleGroup() {
    const WallPlace* place = focused();
    if (place != nullptr && place->group) {
        group_ = group_ == place->id ? std::string{} : place->id;
        keepInView(focus_);
    }
}

std::vector<const WallPlace*> WallSidebar::listed() const {
    std::vector<const WallPlace*> out;
    out.reserve(places_.size());
    for (const WallPlace& place : places_) {
        // They stay until it has closed, folding up as it does.
        if (place.under.empty() || (place.under == group_ && (within_ || open_.value() > 0.0f))) {
            out.push_back(&place);
        }
    }
    return out;
}

Rect WallSidebar::body(float open) const {
    const float closed = frame_.narrow ? 0.0f : WallLayout::sidebar;
    const float edge = frame_.narrow ? frame_.left * open : frame_.left;
    return Rect{0.0f, 0.0f, edge + std::lerp(closed, openWidth, open) * frame_.unit, frame_.height};
}

std::vector<Rect> WallSidebar::boxes(float open) const {
    const float unit = frame_.unit;
    const std::vector<const WallPlace*> all = listed();
    const Rect whole = body(open);
    // A narrow window's slides in from the edge whole.
    const float width = frame_.narrow ? (openWidth - 2.0f * boxInset) * unit
                                      : whole.right() - frame_.left - 2.0f * boxInset * unit;
    const float x = frame_.narrow ? whole.right() - (openWidth - boxInset) * unit
                                  : frame_.left + boxInset * unit;
    const auto feet = static_cast<float>(std::ranges::count_if(all, [](const WallPlace* place) {
        return place->foot;
    }));
    float y = frame_.top + listTop * unit;
    float foot = frame_.height - frame_.bottom -
                 (footBottom + feet * boxSize + (feet - 1.0f) * boxGap) * unit;
    std::vector<Rect> out;
    out.reserve(all.size());
    for (const WallPlace* place : all) {
        const bool under = !place->under.empty();
        const float height = (under ? underSize * open : boxSize) * unit;
        float& at = place->foot ? foot : y;
        out.push_back(Rect{x, at, width, height});
        at += height + (under ? underGap * open : boxGap) * unit;
    }
    return out;
}

Rect WallSidebar::listArea(float open) const {
    const std::vector<const WallPlace*> all = listed();
    const std::vector<Rect> at = boxes(open);
    float bottom = frame_.height;
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (all[i]->foot) {
            bottom = std::min(bottom, at[i].y - boxGap * frame_.unit);
        }
    }
    const float top = frame_.top + (listTop - boxGap) * frame_.unit;
    return Rect{0.0f, top, body(open).width, std::max(bottom - top, 0.0f)};
}

float WallSidebar::mostScroll(float open) const {
    const std::vector<const WallPlace*> all = listed();
    const std::vector<Rect> at = boxes(open);
    float end = 0.0f;
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (!all[i]->foot) {
            end = std::max(end, at[i].bottom());
        }
    }
    return std::max(end - listArea(open).bottom(), 0.0f) / frame_.unit;
}

void WallSidebar::keepInView(std::string_view id) {
    const std::vector<const WallPlace*> all = listed();
    const std::size_t index = indexOf(id);
    if (index >= all.size() || all[index]->foot) {
        return;
    }
    const float open = open_.target();
    const Rect box = boxes(open)[index];
    const Rect area = listArea(open);
    const float lowest = (box.bottom() + outline * frame_.unit - area.bottom()) / frame_.unit;
    const float highest = (box.y - boxGap * frame_.unit - area.y) / frame_.unit;
    scroll_.retarget(
        std::clamp(std::min(std::max(scroll_.target(), lowest), highest), 0.0f, mostScroll(open)));
}

std::vector<Rect> WallSidebar::placed() const {
    const std::vector<const WallPlace*> all = listed();
    std::vector<Rect> out = boxes(open_.value());
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (!all[i]->foot) {
            out[i].y -= scroll_.value() * frame_.unit;
        }
    }
    return out;
}

bool WallSidebar::covers(Point at) const {
    return body(open_.value()).contains(at.x, at.y);
}

std::optional<std::size_t> WallSidebar::at(Point at) const {
    if (!covers(at)) {
        return std::nullopt;
    }
    const std::vector<const WallPlace*> all = listed();
    const std::vector<Rect> boxes = placed();
    const Rect area = listArea(open_.value());
    const float reach = boxGap * 0.5f * frame_.unit;
    for (std::size_t i = 0; i < all.size(); ++i) {
        const bool under = !all[i]->under.empty();
        const float more = under ? underGap * 0.5f * frame_.unit : reach;
        const bool inside = all[i]->foot || (at.y >= area.y && at.y < area.bottom());
        if (inside && at.y >= boxes[i].y - more && at.y < boxes[i].bottom() + more) {
            return i;
        }
    }
    return std::nullopt;
}

void WallSidebar::drag(float by) {
    scroll_.snap(std::clamp(scroll_.value() - by / frame_.unit, 0.0f, mostScroll(open_.value())));
}

void WallSidebar::release(float by) {
    scroll_.retarget(
        std::clamp(scroll_.value() - by / frame_.unit, 0.0f, mostScroll(open_.value())));
}

void WallSidebar::step(float dtMs) {
    open_.step(dtMs);
    scroll_.step(dtMs);
}

void WallSidebar::settle() {
    open_.snap(open_.target());
    scroll_.snap(scroll_.target());
}

void WallSidebar::paint(Canvas& canvas, const NightColours& colours, float alpha) const {
    const Rect whole = body(open_.value());
    if (whole.width <= 0.0f) {
        return;
    }
    const ScopedClip clip{canvas, whole};
    canvas.fillRect(onCanvas(whole),
                    withAlpha(mix(colours.ground, black, darker),
                              alpha * std::lerp(closedFill, openFill, open_.value())));
    const std::vector<const WallPlace*> all = listed();
    const std::vector<Rect> boxes = placed();
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (all[i]->foot) {
            paintPlace(canvas, *all[i], boxes[i], colours, alpha);
        }
    }
    const ScopedClip list{canvas, listArea(open_.value())};
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (!all[i]->foot) {
            const float shown = all[i]->under.empty() ? 1.0f : open_.value();
            paintPlace(canvas, *all[i], boxes[i], colours, alpha * shown);
        }
    }
}

void WallSidebar::paintPlace(Canvas& canvas, const WallPlace& place, const Rect& box,
                             const NightColours& colours, float alpha) const {
    const float unit = frame_.unit;
    const float open = open_.value();
    // Closed, a group stands for the place under it that is shown.
    const auto shown = std::ranges::find(places_, shown_, &WallPlace::id);
    const bool chosen = place.id == shown_ || (place.group && !within_ && shown != places_.end() &&
                                               shown->under == place.id);
    const bool focused = within_ && place.id == focus_;
    const float radius = std::min(boxRadius * unit, box.height * 0.5f);
    if (chosen) {
        canvas.fillRoundRect(onCanvas(box), radius,
                             gpu2d::Gradient::across(onCanvas(box),
                                                     withAlpha(colours.accent, alpha),
                                                     withAlpha(colours.accentEnd, alpha)));
    } else if (focused) {
        canvas.fillRoundRect(onCanvas(box), radius, withAlpha(white, alpha * focusFill));
    }
    if (focused) {
        canvas.strokeRoundRect(onCanvas(box), radius, std::max(outline * unit, 1.0f),
                               withAlpha(white, alpha));
    }
    const Colour ink = withAlpha(chosen || focused ? white : restInk, alpha);
    const float markX = box.x + boxSize * 0.5f * unit;
    paintMark(canvas, place, Point{markX, box.centreY()}, ink);
    if (open <= 0.0f) {
        return;
    }
    const auto words = [this, &canvas](std::string_view said, Point start, float size,
                                       Colour colour) {
        text_.draw(canvas, said, Point{start.x, start.y - text_.lineHeight(size) * 0.5f}, size,
                   colour);
    };
    // The open width, so the words stand still while it opens.
    const float end = box.x + (openWidth - 2.0f * boxInset - countInset) * unit;
    float room = end - (box.x + (boxSize + nameGap) * unit);
    if (!place.count.empty()) {
        const float size = countSize * unit;
        const float width = text_.measure(place.count, size);
        words(place.count, Point{end - width, box.centreY()}, size,
              withAlpha(ink, open * countShare));
        room -= width + nameGap * unit;
    }
    const float size = nameSize * unit;
    words(gpu2d::ui::fitted(text_, place.label, room, size),
          Point{box.x + (boxSize + nameGap) * unit, box.centreY()}, size, withAlpha(ink, open));
}

void WallSidebar::paintMark(Canvas& canvas, const WallPlace& place, Point centre,
                            Colour ink) const {
    const float size = (place.under.empty() ? markSize : underMark) * frame_.unit;
    if (place.lines) {
        paintMenuLines(canvas, centre, size, ink);
        return;
    }
    if (!place.console.empty()) {
        const auto pixels = static_cast<int>(std::lround(size));
        if (const gpu2d::Texture* glyph = consoleArt_.glyph(place.console, pixels)) {
            const auto width = std::max(static_cast<float>(glyph->width()), 1.0f);
            const auto height = std::max(static_cast<float>(glyph->height()), 1.0f);
            const float fit = std::min(size / width, size / height);
            canvas.image(glyph->view(), wholeOf(*glyph),
                         gpu2d::Rect{centre.x - width * fit * 0.5f, centre.y - height * fit * 0.5f,
                                     width * fit, height * fit},
                         ink);
            return;
        }
        paintIconMark(canvas, icons_, Icon::QuickGamepad, centre, size, ink);
        return;
    }
    if (place.icon) {
        paintIconMark(canvas, icons_, *place.icon, centre, size, ink);
    }
}

} // namespace opensu::ui
