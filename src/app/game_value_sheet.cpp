#include "game_value_sheet.hpp"

#include <algorithm>
#include <charconv>
#include <utility>

#include "gpu2d/fingerprint.hpp"
#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "lucent/text.h"
#include "setting_sheet.hpp"

namespace opensu::app {
namespace {

namespace tk = gpu2d::ui;
using settings::Layer;
using settings::Setting;
using settings::SettingType;

constexpr std::string_view inheritId = "inherit";
constexpr std::string_view everyGame = "every game";

std::string valueId(std::string_view value) {
    return "value/" + std::string{value};
}

/// `level` inside a sentence.
std::string levelPhrase(const LayeredSettings& settings, const Layer& level) {
    return level.kind == Layer::Kind::Global ? std::string{everyGame} : settings.scopeName(level);
}

} // namespace

std::string sourceName(const LayeredSettings& settings, const settings::ScopedValue& value) {
    if (!value.from) {
        return "Default";
    }
    return value.from->kind == Layer::Kind::Game ? std::string{"This game"}
                                                 : "From " + levelPhrase(settings, *value.from);
}

GameValueSheet::GameValueSheet(LayeredSettings& settings, const ui::Chrome& chrome,
                               EditorContext context, std::string key, std::string label)
    : Screen{"setting/" + key, std::move(label)}, settings_{settings}, chrome_{chrome},
      context_{std::move(context)}, schema_{settings_.schemaOf(context_)}, key_{std::move(key)} {
}

void GameValueSheet::pick(const std::string* value) {
    if (value == nullptr) {
        settings_.remove(context_.scopes.back(), key_);
    } else {
        settings_.set(context_, context_.scopes.back(), key_, *value);
    }
    close();
}

std::optional<std::uint64_t> GameValueSheet::revision() const {
    gpu2d::Fingerprint out;
    out.add(seen_(settings_.layersOf()));
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> GameValueSheet::build(const tk::Theme& theme) {
    const tk::Spacing& spacing = theme.spacing;
    auto root = std::make_unique<tk::Centre>(spacing.dialogWidth * 1.25f);
    // Clear of the top bar and the hint bar, which stay readable around the card.
    root->pad(
        tk::Insets{spacing.pad, chrome_.top / theme.scale, spacing.pad, spacing.hintBarHeight});
    tk::Card& card = root->add<tk::Card>();
    card.pad(tk::Insets::all(spacing.pad)).space(spacing.gap * 2.0f);
    card.add<tk::Label>(title(), tk::TextRole::Title, true);
    const std::vector<settings::ScopedValue> values =
        settings_.rows(schema_, context_, context_.scopes.back());
    const auto shown = std::ranges::find_if(values, [this](const settings::ScopedValue& value) {
        return value.setting->key == key_;
    });
    if (shown == values.end()) {
        return root;
    }
    if (!shown->setting->help.empty()) {
        card.add<tk::Label>(shown->setting->help, tk::TextRole::Caption, true)
            .colour(theme.colours.inkMuted);
    }
    tk::List& list = card.add<tk::List>("values", spacing.gap);
    list.grow();
    addValues(list.rows(), *shown);
    return root;
}

void GameValueSheet::addValues(tk::Column& rows, const settings::ScopedValue& value) {
    const Setting& setting = *value.setting;
    const settings::Resolved& under = value.inherited;
    rows.add<tk::Item>(
            std::string{inheritId},
            tk::Item::Text{"Use " + valueLabel(setting, under.value) +
                               (under.from ? " from " + levelPhrase(settings_, *under.from)
                                           : std::string{", the default"}),
                           under.from ? "Follows it when it changes there" : ""})
        .mark(!value.own)
        .onPress([this] {
            pick(nullptr);
        });
    focus_ = inheritId;
    if (setting.type == SettingType::Slider) {
        int level = setting.range.low;
        std::from_chars(value.value.data(), value.value.data() + value.value.size(), level);
        rows.add<tk::Slider>(
                valueId({}), tk::Item::Text{"For this game", {}},
                tk::Slider::Range{setting.range.low, setting.range.high, setting.range.step},
                std::clamp(level, setting.range.low, setting.range.high),
                [this](int picked) {
                    settings_.set(context_, context_.scopes.back(), key_, std::to_string(picked));
                })
            .unit(setting.unit);
        focus_ = value.own ? valueId({}) : std::string{inheritId};
        return;
    }
    for (const settings::SettingChoice& offered : setting.choices) {
        const bool chosen = value.own && offered.key == value.value;
        rows.add<tk::Item>(valueId(offered.key), tk::Item::Text{offered.label, {}})
            .mark(chosen)
            .onPress([this, key = offered.key] {
                pick(&key);
            });
        if (chosen) {
            focus_ = valueId(offered.key);
        }
    }
}

void GameValueSheet::paintBackdrop(tk::Painter& painter, const gpu2d::Rect& viewport) const {
    tk::paintScrim(painter, viewport);
}

std::vector<tk::Hint> GameValueSheet::hints() const {
    return {tk::Hint{{tk::Action::Back}, "Close"}};
}

std::string GameValueSheet::initialFocus() const {
    return focus_;
}

GameDefaultsScreen::GameDefaultsScreen(LayeredSettings& settings, tk::Navigator& navigator,
                                       const ui::Chrome& chrome, OpenSearch search,
                                       EditorContext context, EditorLook look)
    : Screen{"game-defaults", "Defaults for other games"}, settings_{settings},
      navigator_{navigator}, chrome_{chrome}, search_{std::move(search)},
      context_{std::move(context)}, look_{look} {
}

std::optional<std::uint64_t> GameDefaultsScreen::revision() const {
    gpu2d::Fingerprint out;
    out.add(seen_(settings_.layersOf()));
    chrome_.print(out);
    return out.value();
}

std::unique_ptr<tk::Widget> GameDefaultsScreen::build(const tk::Theme& theme) {
    EditorFrame frame = editorFrame(look_, theme, chrome_);
    frame.head->add<tk::Label>(title(), tk::TextRole::Title, look_ == EditorLook::Page);
    frame.head->add<tk::Label>(context_.gameTitle +
                                   " follows these where it has no value of its own",
                               tk::TextRole::Caption, true);
    tk::List& list = frame.body->add<tk::List>("levels", theme.spacing.gap);
    list.grow();
    const settings::Schema schema = settings_.schemaOf(context_);
    for (std::size_t place = 0; place + 1 < context_.scopes.size(); ++place) {
        const Layer& level = context_.scopes[place];
        const bool all = level.kind == Layer::Kind::Global;
        const std::string name = all ? std::string{"Every game"} : settings_.scopeName(level);
        const std::size_t kept = settings::keptCount(settings_.rows(schema, context_, level));
        list.rows()
            .add<tk::Item>(
                "defaults/" + std::to_string(place),
                tk::Item::Text{name, kept == 0 ? std::string{"Nothing changed here"}
                                               : lucent::text::counted(kept, "changed setting")})
            .onPress(
                [this, place, name] {
                    EditorContext under = context_;
                    under.scopes.resize(place + 1);
                    under.gameId.clear();
                    under.gameTitle.clear();
                    navigator_.push(std::make_unique<LayeredEditor>(
                        settings_, navigator_, chrome_, search_, std::move(under), look_, name));
                },
                "Open", true);
    }
    return std::move(frame.root);
}

gpu2d::Rect GameDefaultsScreen::area(const gpu2d::Rect& viewport, const tk::Theme& theme) const {
    return editorArea(look_, viewport, theme, chrome_);
}

std::vector<tk::Hint> GameDefaultsScreen::hints() const {
    return {tk::Hint{{tk::Action::Back}, "Back"}};
}

} // namespace opensu::app
