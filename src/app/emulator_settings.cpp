#include "emulator_settings.hpp"

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <vector>

#include "game_overlay.hpp"
#include "library/core_bios.hpp"
#include "library/pcsx2_config.hpp"
#include "library/rom_systems.hpp"
#include "library/shader_pack.hpp"
#include "library/visual_presets.hpp"
#include "lucent/text.h"
#include "ui/size_text.hpp"

namespace opensu::app {
namespace {

using library::roms::EmulatorEntry;
using library::roms::EmulatorInstall;
using library::roms::overlayArtId;
using library::roms::overlayArtName;
using library::roms::shaderPackId;
using library::roms::shaderPackName;
using ui::RowKind;

constexpr std::string_view checkId = "emulators.check";
constexpr std::string_view noneId = "emulators.none";
constexpr std::string_view embeddedId = "emulators.embedded";
constexpr std::string_view emulatorId = "emulators.run.";
constexpr std::string_view removeId = "emulators.remove.";
constexpr std::string_view biosId = "emulators.bios.";
constexpr std::string_view downloadsPageId = "emulators.page.downloads";
constexpr std::string_view biosPageId = "emulators.page.bios";

std::string systemsOf(const EmulatorEntry& entry) {
    std::string text;
    for (const std::string& system : entry.systems) {
        text += (text.empty() ? "" : ", ") + library::roms::systemLabel(system);
    }
    return text;
}

} // namespace

bool EmulatorSettings::owns(const std::string& id) {
    return id.starts_with(std::string{categoryId} + ".");
}

void EmulatorSettings::rescan() {
    found_ = downloads_.discover();
}

std::string EmulatorSettings::noteOf(const EmulatorEntry& entry) const {
    const EmulatorInstall* install = found_.installed(entry.id);
    std::string note;
    if (install == nullptr) {
        note = "Not installed";
    } else if (!install->problem.empty()) {
        note = install->problem;
    } else {
        note = std::string{library::roms::label(install->source)} +
               (install->version.empty() ? "" : " " + install->version);
    }
    return note + " · " + systemsOf(entry);
}

std::optional<std::string> EmulatorSettings::downloadValue(std::string_view id, bool ours) const {
    if (const std::optional<EmulatorDownloads::Progress> progress = downloads_.progress();
        progress && progress->id == id) {
        const std::optional<int> percent = progress->percent();
        return "Downloading" + (percent ? " " + std::to_string(*percent) + "%" : std::string{}) +
               " · A cancels";
    }
    if (!ours) {
        return std::nullopt;
    }
    const std::optional<EmulatorDownloads::Build> newest = downloads_.latest(id);
    if (!newest) {
        return "Installed";
    }
    return downloads_.updateAvailable(id) ? "Update to " + newest->version : "Up to date";
}

std::string EmulatorSettings::valueOf(const EmulatorEntry& entry) const {
    const EmulatorInstall* install = found_.installed(entry.id);
    if (std::optional<std::string> value = downloadValue(
            entry.id, install != nullptr && library::roms::downloadedByOpenSU(install->source))) {
        return std::move(*value);
    }
    if (install != nullptr && install->problem.empty()) {
        return "Installed";
    }
    return entry.downloadable() ? "Download" : "Install it yourself";
}

std::string EmulatorSettings::checkText() const {
    if (!found_.catalog().downloadsAny()) {
        return {};
    }
    const EmulatorDownloads::Check check = downloads_.check();
    if (check.running) {
        return "Checking…";
    }
    if (!check.done) {
        return "Not checked";
    }
    return check.failures.empty() ? "Reads each emulator's latest release" : check.failures.front();
}

ui::SettingsRow EmulatorSettings::updatesRow() const {
    if (const std::size_t waiting = downloads_.updates().size(); waiting > 0) {
        return ui::makeRow(std::string{checkId}, RowKind::Action, "Emulator updates",
                           "Opens Downloads › Updates, which installs them or checks again",
                           ui::seeUpdates(waiting));
    }
    const EmulatorDownloads::Check check = downloads_.check();
    return ui::makeRow(
        std::string{checkId}, RowKind::Action, "Check for updates",
        "Reads each emulator's latest release. Only a core moving to " OPENSU_DISPLAY_NAME
        "'s build updates by itself",
        check.done && check.failures.empty() ? "Everything is up to date" : checkText());
}

ui::SettingsCategory EmulatorSettings::page(std::vector<ui::SettingsRow> layerRows) const {
    ui::SettingsCategory page{std::string{categoryId}, "Emulators", {}};
    if (found_.catalog().entries().empty()) {
        page.rows.push_back(ui::makeRow(std::string{noneId}, RowKind::Info, "No emulators",
                                        "Add Standalone emulators from Library's Add tile", ""));
        return page;
    }
    std::size_t installed = 0;
    for (const EmulatorEntry& entry : found_.catalog().entries()) {
        const EmulatorInstall* install = found_.installed(entry.id);
        installed += install != nullptr && install->problem.empty() ? 1 : 0;
    }
    // The shader pack's is on this page.
    const auto updatesInside = static_cast<std::size_t>(
        std::ranges::count_if(downloads_.updates(), [](const EmulatorDownloads::Update& update) {
            return update.id != shaderPackId;
        }));
    const bool cores = playsCores();
    const bool downloads = found_.catalog().downloadsAny();
    if (downloads) {
        page.rows.push_back(ui::makeHeading("Updates"));
        page.rows.push_back(updatesRow());
    }
    if (cores && embedsGames()) {
        page.rows.push_back(ui::makeHeading("Playing"));
        page.rows.push_back(ui::makeToggle(std::string{embeddedId}, "Embedded",
                                           "Libretro cores draw inside " OPENSU_DISPLAY_NAME
                                           "'s own window",
                                           preferences_.values().embeddedRunner));
    }
    page.rows.push_back(
        ui::makeHeading(cores ? "Settings by console and core" : "Settings by console"));
    std::ranges::move(layerRows, std::back_inserter(page.rows));
    page.rows.push_back(ui::makeHeading(downloads ? "Downloads" : "Installed"));
    page.rows.push_back(ui::withIcon(
        ui::makePage(std::string{downloadsPageId}, cores ? "Emulators and cores" : "Emulators",
                     downloads ? "Download, update or remove each one"
                               : "The ones " OPENSU_DISPLAY_NAME " knows, and which are installed",
                     std::to_string(installed) + " installed" +
                         (updatesInside > 0 ? " · " + lucent::text::counted(updatesInside, "update")
                                            : std::string{})),
        ui::Icon::Downloads));
    if (!cores) {
        return page;
    }
    addShaderPackRows(page);
    addOverlayArtRows(page);
    page.rows.push_back(ui::makeHeading("BIOS"));
    page.rows.push_back(ui::withIcon(
        ui::makePage(std::string{biosPageId}, "BIOS files", "What each libretro core runs on", ""),
        ui::Icon::Chip));
    return page;
}

std::optional<ui::SettingsCategory> EmulatorSettings::subPage(std::string_view id) const {
    if (id == downloadsPageId) {
        ui::SettingsCategory page{
            std::string{id}, playsCores() ? "Emulators and cores" : "Emulators", {}};
        addEmulatorRows(page);
        return page;
    }
    if (id == biosPageId) {
        ui::SettingsCategory page{std::string{id}, "BIOS files", {}};
        addBiosRows(page);
        if (page.rows.empty()) {
            page.rows.push_back(ui::makeRow(std::string{biosId}, RowKind::Info, "No BIOS needed",
                                            "No chosen libretro core looks for one", ""));
        }
        return page;
    }
    return std::nullopt;
}

void EmulatorSettings::addEmulatorRows(ui::SettingsCategory& page) const {
    for (const EmulatorEntry& entry : found_.catalog().entries()) {
        page.rows.push_back(ui::makeRow(std::string{emulatorId} + entry.id, RowKind::Action,
                                        entry.name, noteOf(entry), valueOf(entry)));
        const EmulatorInstall* install = found_.installed(entry.id);
        if (install != nullptr && library::roms::downloadedByOpenSU(install->source)) {
            ui::SettingsRow remove = ui::makeRow(
                std::string{removeId} + entry.id, RowKind::Action, "Remove " + entry.name,
                entry.builtIn() ? "Deletes the core " OPENSU_DISPLAY_NAME
                                  " downloaded, and saves stay"
                                : "Deletes the AppImage " OPENSU_DISPLAY_NAME
                                  " downloaded, and its settings stay",
                "");
            remove.confirm = remove.note + ".";
            page.rows.push_back(std::move(remove));
        }
    }
}

namespace {

/// What `entry`'s core runs on, naming the systems that lack the file they need.
std::string biosMode(const EmulatorEntry& entry, const library::roms::CoreBios& bios) {
    const bool used = std::ranges::any_of(bios.files, &library::roms::CoreBios::File::used);
    if (used || entry.needsBios.empty()) {
        return bios.mode();
    }
    std::string systems;
    for (const std::string& system : entry.needsBios) {
        systems += (systems.empty() ? "" : ", ") + library::roms::systemLabel(system);
    }
    return "Needed for " + systems;
}

/// A BIOS file's row value: in use (with the region a scanning core files it under), there but
/// not taken, or missing.
std::string biosValue(const library::roms::CoreBios::File& file) {
    std::string value = file.used ? "In use" : file.present ? "Not used" : "Missing";
    if (!file.region.empty()) {
        value += " · " + file.region;
    }
    return value;
}

} // namespace

std::optional<library::roms::CoreBios>
EmulatorSettings::biosOf(const library::roms::EmulatorEntry& entry) const {
    const library::roms::EmulatorSearch& search = downloads_.setup().search;
    const std::optional<std::string> info = search.cores.info(entry.core);
    if (!info) {
        return std::nullopt;
    }
    return library::roms::biosIn(library::roms::firmwareIn(*info), entry.withoutBios,
                                 entry.biosScan, search.system);
}

std::optional<library::roms::CoreBios> EmulatorSettings::biosOf(std::string_view system) const {
    const EmulatorEntry* entry = found_.catalog().findByName(found_.chosenName(system));
    if (entry == nullptr || !entry->builtIn() || !entry->romsets.empty()) {
        return std::nullopt;
    }
    std::optional<library::roms::CoreBios> bios = biosOf(*entry);
    if (bios && std::ranges::find(entry->needsBios, system) != entry->needsBios.end()) {
        bios->without = library::roms::WithoutBios::Needed;
    }
    return bios;
}

std::vector<library::roms::SharedBios>
EmulatorSettings::biosToShare(std::string_view system) const {
    using library::roms::SharedBios;
    std::vector<SharedBios> shared;
    const auto core =
        std::ranges::find_if(found_.catalog().entries(), [system](const EmulatorEntry& entry) {
            return entry.serves(system) && entry.builtIn() && entry.romsets.empty();
        });
    if (core == found_.catalog().entries().end()) {
        return shared;
    }
    const auto add = [&shared](std::string path, std::filesystem::path file) {
        std::error_code ec;
        if (std::filesystem::is_regular_file(file, ec) &&
            std::ranges::find(shared, path, &SharedBios::path) == shared.end()) {
            shared.push_back(SharedBios{std::move(path), std::move(file)});
        }
    };
    if (const std::optional<library::roms::CoreBios> bios = biosOf(*core)) {
        for (const library::roms::CoreBios::File& file : bios->files) {
            if (file.present) {
                add(file.firmware.path, biosFolder() / file.firmware.path);
            }
        }
    }
    const library::roms::EmulatorInstall* pcsx2 = found_.installed(library::pcsx2Id);
    const EmulatorEntry* standalone = found_.catalog().find(library::pcsx2Id);
    if (core->biosScan == library::roms::BiosScan::Lrps2 && pcsx2 != nullptr &&
        standalone != nullptr) {
        const std::filesystem::path folder = library::pcsx2BiosFolder(
            standalone->configOf(pcsx2->source == library::roms::InstallSource::Flatpak));
        for (const library::roms::PickedBios& image : library::roms::ps2BiosImagesIn(folder)) {
            add(image.file, folder / std::filesystem::path{image.file}.filename());
        }
    }
    return shared;
}

const std::filesystem::path& EmulatorSettings::biosFolder() const noexcept {
    return downloads_.setup().search.system;
}

void EmulatorSettings::addBiosRows(ui::SettingsCategory& page) const {
    // Each chosen built-in core once, with the systems it runs; arcade BIOS sets are romsets.
    std::vector<std::pair<const EmulatorEntry*, std::string>> chosen;
    for (const std::string& system : found_.catalog().servedSystems()) {
        const EmulatorEntry* entry = found_.catalog().findByName(found_.chosenName(system));
        if (entry == nullptr || !entry->builtIn() || !entry->romsets.empty()) {
            continue;
        }
        const auto at = std::ranges::find(chosen, entry, &decltype(chosen)::value_type::first);
        if (at == chosen.end()) {
            chosen.emplace_back(entry, library::roms::systemLabel(system));
        } else {
            at->second += ", " + library::roms::systemLabel(system);
        }
    }
    for (const auto& [entry, systems] : chosen) {
        const std::string row = std::string{biosId} + entry->id;
        const std::optional<library::roms::CoreBios> found = biosOf(*entry);
        if (!found) {
            page.rows.push_back(ui::makeHeading(systems));
            page.rows.push_back(ui::makeRow(row, RowKind::Info, entry->name,
                                            "No core info yet. Check for updates fetches it",
                                            "Not listed"));
            continue;
        }
        const library::roms::CoreBios& bios = *found;
        if (bios.files.empty()) {
            continue;
        }
        page.rows.push_back(ui::makeHeading(systems));
        page.rows.push_back(ui::makeRow(row, RowKind::Info, entry->name,
                                        "Looks in the BIOS folder " OPENSU_DISPLAY_NAME " gives it",
                                        biosMode(*entry, bios)));
        for (const library::roms::CoreBios::File& file : bios.files) {
            page.rows.push_back(ui::makeRow(
                row + "/" + file.firmware.path, RowKind::Info, file.firmware.path,
                file.firmware.description + (file.firmware.optional ? "" : " · required"),
                biosValue(file)));
        }
    }
}

void EmulatorSettings::addShaderPackRows(ui::SettingsCategory& page) const {
    const library::roms::ShaderPack& pack = downloads_.shaderPack();
    const std::optional<library::roms::ShaderPackBuild> installed = pack.installed();
    std::string note = "libretro's slang shader pack from the buildbot, about 54 MB. Each shader "
                       "keeps its own licence";
    if (installed) {
        note = std::to_string(pack.presets().size()) + " presets · " + installed->version();
    }
    page.rows.push_back(
        ui::makeRow(std::string{emulatorId} + std::string{shaderPackId}, RowKind::Action,
                    std::string{shaderPackName}, note,
                    downloadValue(shaderPackId, installed.has_value()).value_or("Download")));
    if (installed) {
        ui::SettingsRow remove = ui::makeRow(
            std::string{removeId} + std::string{shaderPackId}, RowKind::Action,
            "Remove " + std::string{shaderPackName},
            "Deletes the pack. A preset set for a game is kept and waits until the pack is back",
            "");
        remove.confirm = remove.note + ".";
        page.rows.push_back(std::move(remove));
    }
}

void EmulatorSettings::addOverlayArtRows(ui::SettingsCategory& page) const {
    const library::roms::VisualPresets& presets = downloads_.presets();
    if (presets.art().empty()) {
        return;
    }
    const std::size_t have = presets.downloadedCount();
    const std::string note = "The visual presets' art, about " + ui::sizeText(presets.totalSize()) +
                             " · " + std::string{settings::presetArtCredit};
    std::string value = "Download";
    if (std::optional<std::string> downloading = downloadValue(overlayArtId, false)) {
        value = std::move(*downloading);
    } else if (have == presets.art().size()) {
        value = "Downloaded";
    } else if (have > 0) {
        value = std::to_string(have) + " of " + std::to_string(presets.art().size());
    }
    page.rows.push_back(ui::makeRow(std::string{emulatorId} + std::string{overlayArtId},
                                    RowKind::Action, std::string{overlayArtName}, note,
                                    std::move(value)));
    if (have > 0) {
        ui::SettingsRow remove = ui::makeRow(
            std::string{removeId} + std::string{overlayArtId}, RowKind::Action,
            "Remove " + std::string{overlayArtName},
            "Deletes the frames. A preset runs without its frame until they're back", "");
        remove.confirm = remove.note + ".";
        page.rows.push_back(std::move(remove));
    }
}

void EmulatorSettings::runOverlayArt() {
    if (const std::optional<EmulatorDownloads::Progress> progress = downloads_.progress();
        progress && progress->id == overlayArtId) {
        downloads_.cancel(overlayArtId);
        return;
    }
    if (downloads_.presets().missing().empty()) {
        hooks_.say("The overlay art is all downloaded", false);
        return;
    }
    if (const std::string refused = downloads_.start(overlayArtId); !refused.empty()) {
        hooks_.say(refused, true);
    }
}

void EmulatorSettings::run(const std::string& id, int step) {
    const std::string_view row{id};
    if (row == embeddedId) {
        if (step == 0) {
            preferences_.values().embeddedRunner = !preferences_.values().embeddedRunner;
            preferences_.save();
        }
        return;
    }
    if (row == checkId) {
        if (step == 0 && !downloads_.updates().empty()) {
            hooks_.showUpdates();
        } else if (step == 0) {
            downloads_.checkUpdates();
        }
        return;
    }
    if (step != 0) {
        return;
    }
    const bool remove = row.starts_with(removeId);
    const std::string_view key = row.substr(remove ? removeId.size() : emulatorId.size());
    if (key == shaderPackId) {
        if (remove) {
            runRemove(key, std::string{shaderPackName});
        } else {
            runDownload(key, std::string{shaderPackName},
                        downloads_.shaderPack().installed().has_value());
        }
        return;
    }
    if (key == overlayArtId) {
        if (remove) {
            runRemove(key, std::string{overlayArtName});
        } else {
            runOverlayArt();
        }
        return;
    }
    const EmulatorEntry* entry = found_.catalog().find(key);
    if (entry == nullptr) {
        return;
    }
    if (remove) {
        runRemove(entry->id, entry->name);
    } else {
        runEmulator(*entry);
    }
}

void EmulatorSettings::runEmulator(const EmulatorEntry& entry) {
    const EmulatorInstall* install = found_.installed(entry.id);
    const bool ours = install != nullptr && library::roms::downloadedByOpenSU(install->source);
    const bool downloading = downloads_.progress() && downloads_.progress()->id == entry.id;
    if (!downloading && install != nullptr && install->problem.empty() && !ours) {
        hooks_.say(entry.name + " is installed as " +
                       std::string{library::roms::label(install->source)} + ": " + install->where,
                   false);
        return;
    }
    runDownload(entry.id, entry.name, ours);
}

void EmulatorSettings::runDownload(std::string_view id, const std::string& name, bool ours) {
    if (const std::optional<EmulatorDownloads::Progress> progress = downloads_.progress();
        progress && progress->id == id) {
        downloads_.cancel(id);
        return;
    }
    if (ours && !downloads_.updateAvailable(id)) {
        hooks_.say(downloads_.latest(id)
                       ? name + " is up to date"
                       : "Check for updates to see if " + name + " has a newer release",
                   false);
        return;
    }
    if (const std::string refused = downloads_.start(id); !refused.empty()) {
        hooks_.say(refused, true);
    }
}

void EmulatorSettings::runRemove(std::string_view id, const std::string& name) {
    if (const std::string refused = downloads_.remove(id); !refused.empty()) {
        hooks_.say(name + " was not removed: " + refused, true);
        return;
    }
    hooks_.say(name + " removed", false);
    rescan();
}

} // namespace opensu::app
