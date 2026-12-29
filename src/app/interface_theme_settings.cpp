#include "interface_theme_settings.hpp"

#include <algorithm>
#include <utility>
#include <vector>

namespace opensu::app {
namespace {

constexpr const char* interfaceThemeId = "appearance.interfacetheme";
constexpr const char* darkModeId = "appearance.darkmode";
constexpr const char* gameColoursId = "appearance.gamecolours";

/// The id the settings file keeps for `id`: empty for the default.
std::string kept(const std::string& id) {
    return id == theme::defaultInterfaceTheme ? std::string{} : id;
}

} // namespace

InterfaceThemeSettings::InterfaceThemeSettings(Preferences& preferences,
                                               std::filesystem::path shipped,
                                               std::filesystem::path user,
                                               std::function<void()> changed)
    : preferences_{preferences}, themes_{std::move(shipped), std::move(user)},
      changed_{std::move(changed)} {
    if (const std::optional<config::InterfaceStyle> former =
            std::exchange(preferences_.values().formerStyle, std::nullopt)) {
        preferences_.values().interfaceStyles.emplace(current()->id, *former);
    }
}

ui::SettingsRow InterfaceThemeSettings::row() {
    const std::string shown = current()->id;
    const theme::Side side = choice().side;
    ui::Options choices;
    std::string note = "How " OPENSU_DISPLAY_NAME " looks and sounds";
    for (const std::shared_ptr<const theme::InterfaceTheme>& theme : themes_.list(side)) {
        if (theme->id == shown) {
            choices.chosen = choices.labels.size();
            if (!theme->note.empty()) {
                note = theme->note;
            }
        }
        choices.labels.push_back(theme->name);
    }
    return ui::makeChoice(interfaceThemeId, "Interface theme", note, std::move(choices));
}

bool InterfaceThemeSettings::owns(const std::string& id) {
    return id == interfaceThemeId || id == darkModeId || id == gameColoursId;
}

std::optional<ui::SettingsRow> InterfaceThemeSettings::darkModeRow() {
    const std::shared_ptr<const theme::InterfaceTheme> theme = current();
    if (!theme->side) {
        return std::nullopt;
    }
    return ui::makeToggle(darkModeId, "Dark mode", theme->name + " has a light and a dark side",
                          *theme->side == theme::Side::Dark);
}

std::optional<ui::SettingsRow> InterfaceThemeSettings::gameColoursRow() {
    if (current()->gameColours == theme::GameColourUse::None) {
        return std::nullopt;
    }
    return ui::makeToggle(gameColoursId, "Colour from the game",
                          "The screen takes the colours of the game in focus",
                          preferences_.values().gameColours);
}

bool InterfaceThemeSettings::gameColours() {
    return preferences_.values().gameColours &&
           current()->gameColours != theme::GameColourUse::None;
}

void InterfaceThemeSettings::run(const std::string& id, int step) {
    if (id == gameColoursId) {
        settings::Settings& chosen = preferences_.values();
        chosen.gameColours = !chosen.gameColours;
        preferences_.save();
        changed_();
        return;
    }
    if (id == darkModeId) {
        const theme::ThemeChoice shown = choice();
        keep(shown.id, shown.side == theme::Side::Dark ? theme::Side::Light : theme::Side::Dark);
        preferences_.save();
        changed_();
        return;
    }
    std::vector<std::string> ids;
    for (const std::shared_ptr<const theme::InterfaceTheme>& theme : themes_.list(choice().side)) {
        ids.push_back(kept(theme->id));
    }
    if (ids.empty()) {
        return;
    }
    choose(ui::stepped(ids, kept(current()->id), step));
}

ui::SettingsRow InterfaceThemeSettings::getMoreRow(std::size_t updates) {
    return ui::makeRow(std::string{getMoreId}, ui::RowKind::Action, "Get more themes",
                       "Other looks for " OPENSU_DISPLAY_NAME ", free to download",
                       ui::seeUpdates(updates));
}

theme::ThemeChoice InterfaceThemeSettings::choice() const {
    const settings::Settings& values = preferences_.values();
    std::optional<theme::Side> side;
    if (values.darkMode) {
        side = *values.darkMode ? theme::Side::Dark : theme::Side::Light;
    }
    return themes_.choiceOf(values.interfaceTheme, side);
}

void InterfaceThemeSettings::keep(const std::string& id, theme::Side side) {
    settings::Settings& values = preferences_.values();
    values.interfaceTheme = kept(id);
    values.darkMode = side == theme::Side::Dark;
}

void InterfaceThemeSettings::choose(const std::string& id) {
    keep(id, choice().side);
    settings::Settings& values = preferences_.values();
    values.homeMode.reset();
    values.interfaceSounds.reset();
    preferences_.save();
    changed_();
}

void InterfaceThemeSettings::reopen() {
    current_.reset();
    changed_();
}

std::shared_ptr<const theme::InterfaceTheme> InterfaceThemeSettings::current() {
    const settings::Settings& values = preferences_.values();
    if (current_ == nullptr || values.interfaceTheme != opened_ || values.darkMode != openedDark_) {
        current_ = themes_.openOrDefault(choice());
        opened_ = values.interfaceTheme;
        openedDark_ = values.darkMode;
    }
    return current_;
}

config::InterfaceStyle InterfaceThemeSettings::style() {
    const theme::InterfaceTheme& theme = *current();
    const auto& picked = preferences_.values().interfaceStyles;
    const auto found = picked.find(theme.id);
    return found != picked.end() &&
                   std::ranges::find(theme.home.styles, found->second) != theme.home.styles.end()
               ? found->second
               : theme.home.style;
}

const std::vector<config::InterfaceStyle>& InterfaceThemeSettings::styles() {
    return current()->home.styles;
}

void InterfaceThemeSettings::pickStyle(config::InterfaceStyle style) {
    preferences_.values().interfaceStyles.insert_or_assign(current()->id, style);
}

config::HomeMode InterfaceThemeSettings::homeMode(std::optional<config::HomeMode> environment) {
    if (const std::optional<config::HomeMode> chosen = preferences_.values().homeMode) {
        return *chosen;
    }
    if (environment) {
        return *environment;
    }
    return current()->home.pages ? config::HomeMode::Pages : config::HomeMode::Standard;
}

} // namespace opensu::app
