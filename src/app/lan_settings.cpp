#include "lan_settings.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "lan/dns_sd.hpp"
#include "lan/peer_book.hpp"
#include "lan_profiles.hpp"
#include "lan_roms.hpp"
#include "lucent/log.h"
#include "ui/entry_screen.hpp"

namespace opensu::app {
namespace {

using ui::RowKind;

constexpr std::string_view nameId = "lan.name";
constexpr std::string_view streamMeterId = "lan.streamMeter";
constexpr std::string_view shareGamesId = "lan.shareGames";
constexpr std::string_view idleId = "lan.suspendIdle";
constexpr std::string_view pairPrefix = "lan.pair.";
constexpr std::string_view forgetPrefix = "lan.forget.";
constexpr std::string_view copyPrefix = "lan.copy.";
constexpr std::string_view nameCardId = "lan-name";

/// The minutes offered until an idle streamed game is suspended; 0 for never.
constexpr std::array<int, 6> idleTimes{10, 15, 30, 60, 120, 0};

/// The time offered nearest to the saved one, which the settings file may hold as any other.
int idleTimeOf(const settings::Settings& values) {
    if (values.suspendIdleStreamed == 0) {
        return 0;
    }
    const auto end = idleTimes.end() - 1;
    const auto found = std::find_if(idleTimes.begin(), end, [&values](int minutes) {
        return minutes >= values.suspendIdleStreamed;
    });
    return found == end ? *(end - 1) : *found;
}

std::string idleLabel(int minutes) {
    if (minutes == 0) {
        return "Off";
    }
    if (minutes < 60) {
        return "After " + std::to_string(minutes) + " minutes";
    }
    return minutes == 60 ? "After an hour" : "After " + std::to_string(minutes / 60) + " hours";
}

std::string rowOf(std::string_view prefix, const std::string& peerId) {
    return std::string{prefix} + peerId;
}

} // namespace

ui::SettingsCategory LanSettings::page() const {
    ui::SettingsCategory page{std::string{categoryId}, "LAN", {}};
    const LanService::Standing& standing = lan_.observed().get();
    page.rows.push_back(ui::makeRow(std::string{nameId}, RowKind::Action, "Name",
                                    "How other " OPENSU_DISPLAY_NAME "s"
                                    " on the LAN list this one",
                                    lan_.name()));
    page.rows.push_back(ui::makeToggle(
        std::string{streamMeterId}, "Stream meter",
        "Latency, bitrate and frames over a game streamed from another " OPENSU_DISPLAY_NAME,
        preferences_.values().streamMeter));
    if (!standing.on) {
        page.rows.push_back(ui::makeRow("lan.status", RowKind::Info, "Not running",
                                        "LAN couldn't start. The log says why", "Off"));
        return page;
    }
    const lan::LanNode::Status& status = standing.status;
    if (!status.problem.empty()) {
        page.rows.push_back(ui::makeRow("lan.status", RowKind::Info, "Not found by others",
                                        status.problem, "Not available"));
    } else {
        page.rows.push_back(
            ui::makeRow("lan.status", RowKind::Info, "Found on the LAN",
                        "As " + status.name + ", port " + std::to_string(status.port), "On"));
    }

    const std::vector<lan::Peer>& paired = standing.paired;
    const std::vector<lan::Sighting>& seen = standing.seen;
    page.rows.push_back(ui::makeHeading("Found here"));
    std::size_t unpaired = 0;
    for (const lan::Sighting& sighting : seen) {
        if (std::ranges::find(paired, sighting.id, &lan::Peer::id) != paired.end()) {
            continue;
        }
        ++unpaired;
        page.rows.push_back(ui::makeRow(rowOf(pairPrefix, sighting.id), RowKind::Action,
                                        sighting.name, "At " + sighting.address, "Pair"));
    }
    if (unpaired == 0) {
        page.rows.push_back(
            ui::makeRow("lan.found.none", RowKind::Info,
                        "No other " OPENSU_DISPLAY_NAME "s"
                        " found",
                        "Each " OPENSU_DISPLAY_NAME " on this network with LAN on shows here", ""));
    }

    page.rows.push_back(ui::makeHeading("Paired"));
    for (const lan::Peer& peer : paired) {
        const bool online = std::ranges::find(seen, peer.id, &lan::Sighting::id) != seen.end();
        page.rows.push_back(ui::makeRow(
            rowOf(forgetPrefix, peer.id), RowKind::Action, peer.name,
            online ? "On the LAN, and its games are in Library" : "Not on the LAN now", "Remove"));
        page.rows.push_back(ui::makeToggle(rowOf(copyPrefix, peer.id),
                                           "Lets " + peer.name + " copy from here",
                                           "Games, ROMs and BIOS files", peer.copy));
        page.rows.push_back(ui::withIcon(
            ui::makePage(LanRoms::pageOf(peer.id), "ROMs on " + peer.name,
                         online ? "Its ROMs by console, to import here" : "Not on the LAN now", ""),
            ui::Icon::Books));
        page.rows.push_back(
            ui::withIcon(ui::makePage(LanProfiles::pageOf(peer.id), "Profiles on " + peer.name,
                                      online ? "Copy one here, and its saves stay the same on both"
                                             : "Not on the LAN now",
                                      ""),
                         ui::Icon::People));
    }
    if (paired.empty()) {
        page.rows.push_back(
            ui::makeRow("lan.paired.none", RowKind::Info, "None yet",
                        "Pair with any " OPENSU_DISPLAY_NAME " found here to list its games", ""));
    }
    return page;
}

ui::SettingsRow LanSettings::hostingRow() const {
    return ui::makeToggle(
        std::string{shareGamesId}, "Host games for other devices",
        "Paired " OPENSU_DISPLAY_NAME "s"
        " play, close and install games here. This device stays awake for them, and "
        "closing its window leaves it running. It plays theirs either way",
        preferences_.values().lanShareGames);
}

ui::SettingsRow LanSettings::idleRow() const {
    return ui::makeChoice(
        std::string{idleId}, "Suspend idle streamed games",
        "A game another device plays from here, once nobody has touched it for this long. It "
        "warns a minute before, and Resume goes on where it was",
        ui::optionsOf(idleTimes, idleTimeOf(preferences_.values()), idleLabel));
}

bool LanSettings::owns(const std::string& id) {
    return id == nameId || id == streamMeterId || id == shareGamesId || id == idleId ||
           id.starts_with(pairPrefix) || id.starts_with(forgetPrefix) || id.starts_with(copyPrefix);
}

void LanSettings::run(const std::string& id, int step) {
    if (id == idleId) {
        settings::Settings& values = preferences_.values();
        const std::vector<int> all{idleTimes.begin(), idleTimes.end()};
        values.suspendIdleStreamed = ui::stepped(all, idleTimeOf(values), step);
        preferences_.save();
        return;
    }
    if (step != 0) {
        return;
    }
    if (id == nameId) {
        askName();
        return;
    }
    if (id == streamMeterId) {
        preferences_.values().streamMeter = !preferences_.values().streamMeter;
        preferences_.save();
        return;
    }
    if (id == shareGamesId) {
        preferences_.values().lanShareGames = !preferences_.values().lanShareGames;
        preferences_.save();
        lan_.offerGames();
        return;
    }
    if (id.starts_with(pairPrefix)) {
        lan_.pair(id.substr(pairPrefix.size()));
        return;
    }
    if (id.starts_with(copyPrefix)) {
        allow(id);
        return;
    }
    const std::string peerId = id.substr(forgetPrefix.size());
    const std::vector<lan::Peer>& paired = lan_.observed().get().paired;
    const auto peer = std::ranges::find(paired, peerId, &lan::Peer::id);
    if (peer == paired.end()) {
        return;
    }
    sounds_.play(audio::Effect::Open);
    navigator_.push(gpu2d::ui::confirm(
        "Remove " + peer->name + "?",
        "This " OPENSU_DISPLAY_NAME " forgets the pairing, and tells " + peer->name +
            " to forget it too. Its games leave Library. Pairing again shows a new code.",
        "Remove", [this, forgotten = std::make_shared<const std::string>(peerId)] {
            lan_.forget(*forgotten);
        }));
}

void LanSettings::allow(const std::string& id) {
    const std::string peerId = id.substr(copyPrefix.size());
    const std::vector<lan::Peer>& paired = lan_.observed().get().paired;
    const auto found = std::ranges::find(paired, peerId, &lan::Peer::id);
    if (found == paired.end()) {
        return;
    }
    // The change replaces the list `found` is in.
    const std::string name = found->name;
    const bool mayCopy = !found->copy;
    std::string error;
    if (!lan_.allow(peerId, mayCopy, error)) {
        lucent::warn("lan", "cannot change what {} may do here: {}", name, error);
    }
}

void LanSettings::askName() {
    draft_ = lan_.name();
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<ui::EntryScreen>(ui::Entry{
        .id = std::string{nameCardId},
        .title = "Name this " OPENSU_DISPLAY_NAME,
        .note = "Other " OPENSU_DISPLAY_NAME "s"
                " on the LAN list this one, and its games, under this name.",
        .label = "Name",
        .placeholder = lan::machineName(),
        .secret = false,
        .mostBytes = lan::longestName,
        .text = [this]() -> const std::string& {
            return draft_;
        },
        .changed =
            [this](std::string text) {
                draft_ = std::move(text);
            },
        .submitted =
            [this] {
                closeName();
                const std::string chosen = lan::shownName(draft_);
                preferences_.values().lanName = chosen == lan::machineName() ? "" : chosen;
                preferences_.save();
                lan_.rename();
            },
        .cancelled =
            [this] {
                closeName();
            }}));
    keyboard_.open();
}

void LanSettings::closeName() {
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (screen->id() == nameCardId) {
            sounds_.play(audio::Effect::Close);
            navigator_.closeFrom(*screen);
            return;
        }
    }
}

} // namespace opensu::app
