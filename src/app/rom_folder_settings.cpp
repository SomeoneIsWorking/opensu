#include "rom_folder_settings.hpp"

#include <algorithm>
#include <format>
#include <memory>
#include <optional>
#include <utility>

#include "gpu2d/ui/screen.hpp"

#include "library/catalog.hpp"
#include "library/rom_systems.hpp"
#include "lucent/text.h"

namespace opensu::app {
namespace {

namespace fs = std::filesystem;
using ui::RowKind;

constexpr std::string_view removePrefix = "roms.remove.";
constexpr std::string_view startedPrefix = "roms.started.";
constexpr std::string_view damagedPrefix = "roms.damaged.";
constexpr std::string_view findId = "roms.reset";

} // namespace

std::vector<ui::SettingsRow> RomFolderSettings::rows() const {
    const settings::Settings& v = preferences_.values();
    std::vector<ui::SettingsRow> rows{ui::makeHeading("ROM folders")};
    for (const fs::path& folder : v.romFolders) {
        rows.push_back(ui::makeRow(std::string{removePrefix} + folder.string(), RowKind::Action,
                                   tree_->label(folder), "The library reads this folder",
                                   "Remove"));
    }
    if (v.romFolders.empty()) {
        for (const fs::path& folder : defaults_.romRoots) {
            rows.push_back(ui::makeRow(std::string{startedPrefix} + folder.string(), RowKind::Info,
                                       tree_->label(folder), std::string{ui::startedWith}, ""));
        }
    }
    if (v.romFolders.empty() && defaults_.romRoots.empty()) {
        rows.push_back(ui::makeRow("roms.list", RowKind::Info, "ROM folders",
                                   "The library reads these",
                                   v.findRomFolders ? "Found automatically" : "None"));
    }
    rows.push_back(ui::makeRow(std::string{addId}, RowKind::Folder, "Add a ROM folder",
                               "A folder with one subfolder per system", ""));
    rows.push_back(ui::makeRow(std::string{findId}, RowKind::Action,
                               "Find ROM folders automatically", "Forgets the folders you added",
                               ""));
    if (hooks_.damaged) {
        for (const fs::path& file : hooks_.damaged()) {
            rows.push_back(ui::makeRow(std::string{damagedPrefix} + file.string(), RowKind::Info,
                                       file.filename().string(), file.parent_path().string(),
                                       "Damaged, left out"));
        }
    }
    return rows;
}

void keepRomFolder(settings::Settings& settings, const config::Config& defaults,
                   const fs::path& folder) {
    if (settings.romFolders.empty() && settings.findRomFolders) {
        for (const fs::path& found : library::romRootsOf(defaults)) {
            settings.addRomFolder(found);
        }
    }
    settings.addRomFolder(folder);
}

bool RomFolderSettings::owns(const std::string& id) {
    return id == findId || id.starts_with(removePrefix);
}

void RomFolderSettings::run(const std::string& id, int step) {
    if (step != 0) {
        return;
    }
    if (id == findId) {
        findAutomatically();
        return;
    }
    ask(id.substr(removePrefix.size()));
}

void RomFolderSettings::add(const fs::path& folder) {
    keepRomFolder(preferences_.values(), defaults_, folder);
    hooks_.changed();
    const std::optional<library::roms::RootTop> top = library::roms::readRoot(*tree_, folder);
    const std::size_t leftOut = top ? top->leftOut : 0;
    const std::string waiting =
        std::format("{} {} a folder named for {} console, like ps2/", leftOut,
                    leftOut == 1 ? "file needs" : "files need", leftOut == 1 ? "its" : "their");
    if (!top || !library::roms::holdsGames(*tree_, *top)) {
        hooks_.say(std::format("No games found in {}: {}", tree_->label(folder),
                               leftOut > 0 ? waiting
                                           : "put each console's games in a folder named for it, "
                                             "like gba/"));
        return;
    }
    hooks_.say(leftOut > 0 ? "ROM folder added. " + waiting : "ROM folder added.");
}

bool RomFolderSettings::addHolding(const fs::path& path) {
    const auto named = [](const fs::path& folder) {
        return library::roms::systemForFolder(folder.filename().string()) != nullptr;
    };
    std::error_code error;
    if (fs::is_directory(path, error)) {
        const std::optional<library::roms::RootTop> top = library::roms::readRoot(*tree_, path);
        if (named(path)) {
            add(path.parent_path());
            return true;
        }
        if (!top || !library::roms::holdsGames(*tree_, *top)) {
            return false;
        }
        add(path);
        return true;
    }
    const fs::path folder = path.parent_path();
    const std::string extension = lucent::text::ascii_lower(path.extension().string());
    if (const library::roms::RomSystem* system =
            library::roms::systemForFolder(folder.filename().string());
        system != nullptr &&
        std::ranges::find(system->extensions, extension) != system->extensions.end()) {
        add(folder.parent_path());
        return true;
    }
    if (library::roms::systemForFile(path.filename().string()) == nullptr) {
        return false;
    }
    add(folder);
    return true;
}

void RomFolderSettings::ask(const fs::path& folder) {
    const std::vector<fs::path>& folders = preferences_.values().romFolders;
    if (std::ranges::find(folders, folder) == folders.end()) {
        return;
    }
    std::string detail =
        tree_->label(folder) +
        " is forgotten and no file changes. Its games leave Library, and adding it "
        "again brings them back with their saves and settings.";
    if (folders.size() == 1 && defaults_.romRoots.empty()) {
        detail += " No ROM folder is left, until you add one or find them automatically.";
    }
    sounds_.play(audio::Effect::Open);
    navigator_.push(
        gpu2d::ui::confirm("Remove this ROM folder?", std::move(detail), "Remove",
                           [this, forgotten = std::make_shared<const fs::path>(folder)] {
                               remove(*forgotten);
                           }));
}

void RomFolderSettings::remove(const fs::path& folder) {
    preferences_.values().removeRomFolder(folder);
    hooks_.changed();
    release(folder);
    hooks_.say("ROM folder removed");
}

void RomFolderSettings::findAutomatically() {
    settings::Settings& v = preferences_.values();
    const std::vector<fs::path> forgotten = std::exchange(v.romFolders, {});
    v.findRomFolders = true;
    hooks_.changed();
    for (const fs::path& folder : forgotten) {
        release(folder);
    }
    hooks_.say("ROM folders are found automatically");
}

void RomFolderSettings::release(const fs::path& folder) const {
    if (!preferences_.values().namesFolder(folder)) {
        tree_->release(folder);
    }
}

} // namespace opensu::app
