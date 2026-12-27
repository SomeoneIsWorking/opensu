#include "wall_rail.hpp"

#include <algorithm>
#include <iterator>

#include "place_mark.hpp"
#include "round_shape.hpp"
#include "wall_layout.hpp"
#include "words_at.hpp"

namespace opensu::ui {
namespace {

// Lengths in the layout's units, as drawn at 1280 x 800.
constexpr float boxInset = 8.0f;
constexpr float boxSize = 44.0f;
constexpr float boxGap = 10.0f;
constexpr float boxRadius = 12.0f;
constexpr float listTop = 5.0f;
constexpr float listBottom = 5.0f;
constexpr float markSize = 22.0f;
constexpr float nameSize = 14.0f;
constexpr float nameHeight = 30.0f;
constexpr float namePad = 12.0f;

constexpr float fill = 0.69f;
constexpr float darker = 0.50f;
constexpr float pointedFill = 0.16f;
constexpr Colour restInk = unpack(0xb9b4cc);

} // namespace

void WallRail::setFrame(const Frame& frame) {
    frame_ = frame;
    scroll_.snap(std::clamp(scroll_.target(), 0.0f, mostScroll()));
}

void WallRail::setPlaces(const std::vector<HomePlace>& places, const std::string& shown) {
    using Kind = HomeStyle::Press::Kind;
    listed_.clear();
    listed_.push_back(
        {.id = "guide", .label = "Guide menu", .press = {Kind::Guide}, .lines = true});
    std::ranges::copy_if(places, std::back_inserter(listed_), [](const HomePlace& place) {
        return place.under.empty();
    });
    const auto at = std::ranges::find(places, shown, &HomePlace::id);
    shown_ = at == places.end() || at->under.empty() ? shown : at->under;
    scroll_.snap(std::clamp(scroll_.target(), 0.0f, mostScroll()));
}

Rect WallRail::body() const noexcept {
    const float width = frame_.narrow ? 0.0f : frame_.left + WallLayout::sidebar * frame_.unit;
    return Rect{0.0f, 0.0f, width, frame_.height};
}

std::vector<Rect> WallRail::boxes() const {
    const float size = boxSize * frame_.unit;
    const float pitch = (boxSize + boxGap) * frame_.unit;
    float y = frame_.top + listTop * frame_.unit;
    std::vector<Rect> out;
    out.reserve(listed_.size());
    for (std::size_t i = 0; i < listed_.size(); ++i) {
        out.push_back(Rect{frame_.left + boxInset * frame_.unit, y, size, size});
        y += pitch;
    }
    return out;
}

std::vector<Rect> WallRail::placed() const {
    std::vector<Rect> out = boxes();
    for (Rect& box : out) {
        box.y -= scroll_.value() * frame_.unit;
    }
    return out;
}

Rect WallRail::listArea() const {
    const float bottom = frame_.height - frame_.bottom - listBottom * frame_.unit;
    return Rect{0.0f, frame_.top, body().width, std::max(bottom - frame_.top, 0.0f)};
}

float WallRail::mostScroll() const {
    const std::vector<Rect> at = boxes();
    const float end = at.empty() ? 0.0f : at.back().bottom();
    return std::max(end - listArea().bottom(), 0.0f) / frame_.unit;
}

bool WallRail::covers(Point at) const {
    return body().contains(at.x, at.y);
}

std::optional<std::size_t> WallRail::at(Point at) const {
    const Rect area = listArea();
    if (!area.contains(at.x, at.y)) {
        return std::nullopt;
    }
    const std::vector<Rect> boxes = placed();
    const float reach = boxGap * 0.5f * frame_.unit;
    for (std::size_t i = 0; i < listed_.size(); ++i) {
        if (at.y >= boxes[i].y - reach && at.y < boxes[i].bottom() + reach) {
            return i;
        }
    }
    return std::nullopt;
}

void WallRail::drag(float by) {
    scroll_.snap(std::clamp(scroll_.value() - by / frame_.unit, 0.0f, mostScroll()));
}

void WallRail::release(float by) {
    scroll_.retarget(std::clamp(scroll_.value() - by / frame_.unit, 0.0f, mostScroll()));
}

void WallRail::step(float dtMs) {
    scroll_.step(dtMs);
}

void WallRail::settle() {
    scroll_.snap(scroll_.target());
}

void WallRail::paint(Canvas& canvas, const NightColours& colours,
                     std::optional<std::size_t> pointed, float alpha) const {
    const Rect whole = body();
    if (whole.width <= 0.0f) {
        return;
    }
    canvas.fillRect(onCanvas(whole), withAlpha(mix(colours.ground, black, darker), alpha * fill));
    const std::vector<Rect> boxes = placed();
    const auto paintEntry = [&](std::size_t index) {
        const HomePlace& place = listed_[index];
        const Rect& box = boxes[index];
        const bool chosen = place.id == shown_;
        const float radius = boxRadius * frame_.unit;
        if (chosen) {
            canvas.fillRoundRect(onCanvas(box), radius,
                                 gpu2d::Gradient::across(onCanvas(box),
                                                         withAlpha(colours.accent, alpha),
                                                         withAlpha(colours.accentEnd, alpha)));
        } else if (pointed == index) {
            canvas.fillRoundRect(onCanvas(box), radius, withAlpha(white, alpha * pointedFill));
        }
        const Colour pointedInk = pointed == index ? white : restInk;
        paintPlaceMark(canvas, PlaceMarks{icons_, consoleArt_}, place,
                       Point{box.centreX(), box.centreY()}, markSize * frame_.unit,
                       withAlpha(chosen ? colours.onAccent : pointedInk, alpha));
    };
    {
        const ScopedClip list{canvas, listArea()};
        for (std::size_t i = 0; i < listed_.size(); ++i) {
            paintEntry(i);
        }
    }
    if (pointed && *pointed < listed_.size()) {
        paintName(canvas, colours, listed_[*pointed].label, boxes[*pointed], alpha);
    }
}

void WallRail::paintName(Canvas& canvas, const NightColours& colours, const std::string& name,
                         const Rect& box, float alpha) const {
    const float unit = frame_.unit;
    const float size = nameSize * unit;
    const gpu2d::Rect pill{box.right() + boxInset * unit, box.centreY() - nameHeight * 0.5f * unit,
                           text_.measure(name, size) + 2.0f * namePad * unit, nameHeight * unit};
    canvas.fillRoundRect(pill, pill.height * 0.5f,
                         withAlpha(mix(colours.ground, black, darker), alpha));
    wordsAt(canvas, text_, name, Point{pill.x + namePad * unit, box.centreY()}, size,
            withAlpha(white, alpha));
}

} // namespace opensu::ui
