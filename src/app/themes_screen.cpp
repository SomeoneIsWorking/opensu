#include "themes_screen.hpp"

#include <utility>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "theme/theme_catalogue.hpp"
#include "ui/image_view.hpp"
#include "ui/offer_card.hpp"
#include "ui/page_frame.hpp"
#include "ui/size_text.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;

constexpr const char* pageTitle = "Get more themes";
constexpr std::size_t columns = 3;

// The first button keeps its id as what it does changes, so the focus stays on it.
constexpr const char* mainId = "theme/main";
constexpr const char* useId = "theme/use";
constexpr const char* removeId = "theme/remove";

ui::OfferCardText cardOf(const OfferedTheme& offered) {
    ui::OfferCardText text{offered.theme.name, offered.theme.author, {}, false};
    if (!offered.theme.note.empty()) {
        text.line += (text.line.empty() ? "" : " · ") + offered.theme.note;
    }
    if (!offered.doing.empty()) {
        text.line = offered.doing;
    } else if (offered.update) {
        text.badge = "Update";
        text.strongBadge = true;
    } else if (offered.inUse) {
        text.badge = "In use";
        text.strongBadge = true;
    } else if (offered.installed) {
        text.badge = "Installed";
    }
    return text;
}

} // namespace

ThemesScreen::ThemesScreen(ThemesController& controller, const ui::Chrome& chrome,
                           ui::ScreenImages& images)
    : Screen{"themes", pageTitle}, controller_{controller}, chrome_{chrome}, images_{images} {
}

std::optional<std::uint64_t> ThemesScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(controller_.revision());
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> ThemesScreen::build(const tk::Theme& theme) {
    ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
    const bool narrow = ui::narrow(theme, chrome_);
    tk::Row& heading = frame.body->add<tk::Row>();
    heading.add<tk::Label>(pageTitle, tk::TextRole::Title);
    heading.add<tk::Spacer>();
    const std::string status = controller_.status();
    if (!narrow) {
        heading.add<tk::Label>(status, tk::TextRole::Caption).colour(theme.colours.inkMuted);
    } else if (!status.empty()) {
        frame.body->add<tk::Label>(status, tk::TextRole::Caption, true)
            .colour(theme.colours.inkMuted);
    }
    const std::vector<OfferedTheme>& themes = controller_.themes();
    if (themes.empty()) {
        frame.body->add<tk::Label>(controller_.nothing(), tk::TextRole::Body, true)
            .colour(theme.colours.inkMuted);
        return std::move(frame.root);
    }
    tk::ScrollView& scroll = frame.body->add<tk::ScrollView>("themes/scroll");
    scroll.grow();
    tk::Grid& grid = scroll.content<tk::Grid>("themes", narrow ? 1 : columns);
    grid.space(theme.spacing.pad);
    grid.pad(tk::Insets::all(theme.shape.focusRing + theme.shape.focusGap));
    for (const OfferedTheme& offered : themes) {
        grid.add<ui::OfferCard>("theme/" + offered.theme.id, images_, controller_.picture(offered),
                                cardOf(offered), [this, id = offered.theme.id] {
                                    controller_.details(id);
                                });
    }
    return std::move(frame.root);
}

bool ThemesScreen::act(tk::Action action, tk::ActContext& context) {
    if (action != tk::Action::Secondary) {
        return false;
    }
    context.sound(tk::Sound::Activate);
    controller_.refresh();
    return true;
}

std::vector<tk::Hint> ThemesScreen::hints() const {
    return {tk::Hint{{tk::Action::Back}, "Back"}, tk::Hint{{tk::Action::Secondary}, "Check again"}};
}

ThemeDetails::ThemeDetails(ThemesController& controller, const ui::Chrome& chrome,
                           ui::ScreenImages& images, const catalogue::Entry& theme)
    : Screen{"theme", theme.name}, controller_{controller}, chrome_{chrome}, images_{images},
      id_{theme.id} {
}

std::string ThemeDetails::initialFocus() const {
    return mainId;
}

std::optional<std::uint64_t> ThemeDetails::revision() const {
    gpu2d::Fingerprint out;
    out.add(controller_.revision());
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> ThemeDetails::build(const tk::Theme& theme) {
    const OfferedTheme* offered = controller_.find(id_);
    if (offered == nullptr) {
        close();
        return ui::pageFrame<tk::Column>(theme, chrome_).root;
    }
    if (ui::narrow(theme, chrome_)) {
        ui::PageFrame<tk::Column> frame = ui::pageFrame<tk::Column>(theme, chrome_);
        tk::ScrollView& scroll = frame.body->add<tk::ScrollView>("theme/scroll");
        scroll.grow();
        tk::Column& all = scroll.content<tk::Column>();
        all.space(theme.spacing.pad);
        addPicture(all, *offered);
        addFacts(all, theme, *offered);
        return std::move(frame.root);
    }
    ui::PageFrame<tk::Row> frame = ui::pageFrame<tk::Row>(theme, chrome_);
    frame.body->space(theme.spacing.pad * 2.0f);
    tk::Column& picture = frame.body->add<tk::Column>();
    picture.grow(1.4f);
    addPicture(picture, *offered);
    tk::ScrollView& scroll = frame.body->add<tk::ScrollView>("theme/scroll");
    scroll.grow();
    addFacts(scroll.content<tk::Column>(), theme, *offered);
    return std::move(frame.root);
}

void ThemeDetails::addPicture(tk::Column& column, const OfferedTheme& offered) {
    column.add<ui::ImageView>(images_, controller_.picture(offered), ui::OfferCard::artAspect)
        .loading([this, theme = offered.theme] {
            return controller_.pictureLoading(theme);
        });
}

void ThemeDetails::addFacts(tk::Column& column, const tk::Theme& theme,
                            const OfferedTheme& offered) {
    const catalogue::Entry& each = offered.theme;
    column.space(theme.spacing.gap * 1.5f);
    column.pad(tk::Insets::all(theme.shape.focusRing + theme.shape.focusGap));
    column.add<tk::Label>(each.name, tk::TextRole::Title, true);
    const auto muted = [&column, &theme](const std::string& text, tk::TextRole role) {
        if (!text.empty()) {
            column.add<tk::Label>(text, role, true).colour(theme.colours.inkMuted);
        }
    };
    muted(each.author.empty() ? std::string{} : "By " + each.author, tk::TextRole::Body);
    if (!each.note.empty()) {
        column.add<tk::Label>(each.note, tk::TextRole::Body, true);
    }
    std::string styles;
    for (const config::InterfaceStyle style : theme::stylesOf(each)) {
        styles += styles.empty() ? "" : ", ";
        styles += config::label(style);
    }
    muted(styles.empty() ? styles : "Interface style: " + styles, tk::TextRole::Caption);
    std::string facts = ui::sizeText(each.size());
    if (!each.version.empty()) {
        facts = "Version " + each.version + " · " + facts;
    }
    if (!each.licence.empty()) {
        facts += " · " + each.licence;
    }
    muted(facts, tk::TextRole::Caption);
    if (offered.taken) {
        muted("A theme folder named " + each.id +
                  " is there already, made or changed by you, so it is left alone. Rename it to "
                  "get this one.",
              tk::TextRole::Body);
        return;
    }
    addButtons(column, theme, offered);
}

void ThemeDetails::addButtons(tk::Column& column, const tk::Theme& theme,
                              const OfferedTheme& offered) {
    const auto button = [this](tk::Row& row, const char* id, const char* label,
                               void (ThemesController::*step)(const std::string&),
                               tk::ButtonKind kind) {
        row.add<tk::Button>(
            id, label,
            [this, step] {
                (controller_.*step)(id_);
            },
            kind);
    };
    const auto addRow = [&column, &theme]() -> tk::Row& {
        tk::Row& row = column.add<tk::Row>();
        row.align(tk::Align::Centre).space(theme.spacing.pad);
        row.pad(tk::Insets{.top = theme.spacing.gap});
        return row;
    };
    tk::Row& row = addRow();
    if (!offered.doing.empty()) {
        if (offered.cancels) {
            button(row, mainId, "Cancel", &ThemesController::cancel, tk::ButtonKind::Normal);
        }
        row.add<tk::Label>(offered.doing, tk::TextRole::Body).colour(theme.accentInk()).grow();
        return;
    }
    if (!offered.installed) {
        button(row, mainId, "Get", &ThemesController::get, tk::ButtonKind::Primary);
        row.add<tk::Spacer>();
        return;
    }
    const char* const use = offered.inUse ? "Back to the default" : "Use";
    tk::Row* rest = &row;
    if (offered.update) {
        // On a row of its own: a narrow column has no room for all three.
        button(row, mainId, "Update", &ThemesController::get, tk::ButtonKind::Primary);
        row.add<tk::Spacer>();
        rest = &addRow();
        button(*rest, useId, use, &ThemesController::use, tk::ButtonKind::Normal);
    } else {
        button(row, mainId, use, &ThemesController::use,
               offered.inUse ? tk::ButtonKind::Normal : tk::ButtonKind::Primary);
    }
    button(*rest, removeId, "Remove", &ThemesController::remove, tk::ButtonKind::Normal);
    rest->add<tk::Spacer>();
    if (offered.inUse) {
        column.add<tk::Label>("In use now", tk::TextRole::Caption).colour(theme.accentInk());
    }
}

} // namespace opensu::app
