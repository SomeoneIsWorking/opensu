#include "home_screen.hpp"

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/cell_grid.hpp"
#include "gpu2d/ui/layout.hpp"

namespace opensu::app {
namespace {

using gpu2d::ui::Action;

/// The shelf's tiles, whose menu a right click asks for as Start does.
class Tiles final : public gpu2d::ui::CellGrid {
  public:
    Tiles(ui::HomeStyle& style, const std::function<void()>& guide)
        : CellGrid{HomeScreen::tilesId, style}, style_{style}, guide_{guide} {
    }

    bool act(Action action, gpu2d::ui::ActContext& context) override {
        if (action == Action::Left && guide_ && style_.menuAtLeft()) {
            guide_();
            return true;
        }
        return CellGrid::act(action, context);
    }

    bool context(gpu2d::Point at, gpu2d::ui::ActContext& context) override {
        hover(at, context);
        if (const std::optional<Spot> spot = style_.at(at);
            spot && spot->kind == Spot::Kind::Cell && style_.isTile(spot->index)) {
            // A style whose pointer only lights a tile gives it the focus here.
            static_cast<void>(style_.focusTile(spot->index));
            context.perform(Action::Menu);
        }
        return true;
    }

    void drag(gpu2d::Point at, gpu2d::Point by, gpu2d::ui::ActContext& context) override {
        style_.holdAt(at);
        CellGrid::drag(at, by, context);
    }

  private:
    ui::HomeStyle& style_;
    const std::function<void()>& guide_;
};

void call(const std::function<void()>& hook) {
    if (hook) {
        hook();
    }
}

} // namespace

bool HomeScreen::inGame() const {
    return hooks_.inGame && hooks_.inGame();
}

std::optional<std::uint64_t> HomeScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(inGame());
    const ui::HomeStyle* style = &style_();
    out.add(style);
    return out.value();
}

std::unique_ptr<gpu2d::ui::Widget> HomeScreen::build(const gpu2d::ui::Theme& /*theme*/) {
    if (inGame()) {
        return std::make_unique<gpu2d::ui::Column>();
    }
    return std::make_unique<Tiles>(style_(), hooks_.guide);
}

gpu2d::ui::Screen::BackReply HomeScreen::back(gpu2d::ui::ActContext& /*context*/) {
    if (!inGame() && !style_().back()) {
        call(hooks_.back);
    }
    return BackReply::Stay;
}

bool HomeScreen::act(Action action, gpu2d::ui::ActContext& /*context*/) {
    // Over a running game only the screens the Guide menu opened take buttons.
    if (inGame()) {
        return false;
    }
    switch (action) {
    case Action::Accept:
        call(hooks_.press);
        return true;
    case Action::Tertiary:
    case Action::Search:
        call(hooks_.search);
        return true;
    case Action::Secondary:
        call(hooks_.flatten);
        return true;
    case Action::Options:
        call(hooks_.layout);
        return true;
    case Action::Menu:
        call(hooks_.options);
        return true;
    case Action::PreviousTab:
    case Action::NextTab:
        if (!style_().drawsBars() || !hooks_.turn) {
            return false;
        }
        hooks_.turn(action == Action::NextTab ? 1 : -1);
        return true;
    default:
        return false;
    }
}

} // namespace opensu::app
