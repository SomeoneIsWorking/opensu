#include "game_folder_settings.hpp"

#include <algorithm>
#include <memory>

#include "gpu2d/ui/screen.hpp"

namespace opensu::app {
namespace {

namespace fs = std::filesystem;
using ui::RowKind;

constexpr std::string_view removePrefix = "games.remove.";
constexpr std::string_view forgetId = "games.forget";

} // namespace

std::vector<ui::SettingsRow> GameFolderSettings::rows() const {
    const std::vector<fs::path>& folders = preferences_.values().gameFolders;
    std::vector<ui::SettingsRow> rows{ui::makeHeading("Game folders")};
    for (const fs::path& folder : folders) {
        rows.push_back(ui::makeRow(std::string{removePrefix} + folder.string(), RowKind::Action,
                                   folder.string(), "The library reads this folder", "Remove"));
    }
    if (folders.empty()) {
        rows.push_back(ui::makeRow("games.list", RowKind::Info, "Game folders",
                                   "The library reads these each time it loads", "None"));
    }
    rows.push_back(ui::makeRow(std::string{addId}, RowKind::Folder, "Add a game folder",
                               "A folder of game shortcuts, or of games", ""));
    if (!folders.empty()) {
        rows.push_back(ui::makeRow(std::string{forgetId}, RowKind::Action, "Forget game folders",
                                   "Their games leave the library, and the files stay", ""));
    }
    return rows;
}

bool GameFolderSettings::owns(const std::string& id) {
    return id == forgetId || id.starts_with(removePrefix);
}

void GameFolderSettings::run(const std::string& id, int step) {
    if (step != 0) {
        return;
    }
    if (id == forgetId) {
        preferences_.values().gameFolders.clear();
        hooks_.changed();
        hooks_.say("Game folders forgotten");
        return;
    }
    ask(id.substr(removePrefix.size()));
}

void GameFolderSettings::add(const fs::path& folder) {
    preferences_.values().addGameFolder(folder);
    hooks_.changed();
    hooks_.say("Game folder added");
}

void GameFolderSettings::ask(const fs::path& folder) {
    const std::vector<fs::path>& folders = preferences_.values().gameFolders;
    if (std::ranges::find(folders, folder) == folders.end()) {
        return;
    }
    sounds_.play(audio::Effect::Open);
    navigator_.push(gpu2d::ui::confirm(
        "Remove this game folder?",
        folder.string() + " is forgotten and no file changes. Its games leave Library, and adding "
                          "it again brings them back.",
        "Remove", [this, forgotten = std::make_shared<const fs::path>(folder)] {
            preferences_.values().removeGameFolder(*forgotten);
            hooks_.changed();
            hooks_.say("Game folder removed");
        }));
}

} // namespace opensu::app
