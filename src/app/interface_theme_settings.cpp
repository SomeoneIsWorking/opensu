#include "interface_theme_settings.hpp"

#include <utility>
#include <vector>

namespace opensu::app {
namespace {

constexpr const char* interfaceThemeId = "appearance.interfacetheme";
constexpr const char* gameColoursId = "appearance.gamecolours";

/// The id the settings file keeps for `id`: empty for the default.
std::string kept(const std::string& id) {
    return id == theme::defaultInterfaceTheme ? std::string{} : id;
}

} // namespace

ui::SettingsRow InterfaceThemeSettings::row() {
    const std::string shown = current()->id;
    ui::Options choices;
    std::string note = "How " OPENSU_DISPLAY_NAME " looks and sounds";
    for (const std::shared_ptr<const theme::InterfaceTheme>& theme : themes_.list()) {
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
    return id == interfaceThemeId || id == gameColoursId;
}

ui::SettingsRow InterfaceThemeSettings::gameColoursRow() {
    const std::shared_ptr<const theme::InterfaceTheme> theme = current();
    return ui::makeToggle(gameColoursId, "Colour from the game",
                          theme->gameColours != theme::GameColourUse::None
                              ? "The screen takes the colours of the game in focus"
                              : theme->name + " keeps its own colours",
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
    std::vector<std::string> ids;
    for (const std::shared_ptr<const theme::InterfaceTheme>& theme : themes_.list()) {
        ids.push_back(kept(theme->id));
    }
    if (ids.empty()) {
        return;
    }
    choose(ui::stepped(ids, kept(current()->id), step));
}

ui::SettingsRow InterfaceThemeSettings::getMoreRow(std::size_t updates) {
    std::string waiting;
    if (updates > 0) {
        waiting = std::to_string(updates) + (updates == 1 ? " update" : " updates");
    }
    return ui::makeRow(std::string{getMoreId}, ui::RowKind::Action, "Get more themes",
                       "Other looks for " OPENSU_DISPLAY_NAME ", free to download",
                       std::move(waiting));
}

void InterfaceThemeSettings::choose(const std::string& id) {
    settings::Settings& values = preferences_.values();
    values.interfaceTheme = kept(id);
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
    const std::string& chosen = preferences_.values().interfaceTheme;
    if (current_ == nullptr || chosen != opened_) {
        current_ = themes_.openOrDefault(chosen);
        opened_ = chosen;
    }
    return current_;
}

config::InterfaceStyle InterfaceThemeSettings::style() {
    return preferences_.values().interfaceStyle.value_or(current()->home.style);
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
