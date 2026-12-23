#include "lan_roms.hpp"

#include <algorithm>
#include <utility>

#include "fileio/relative_path.hpp"
#include "library/catalog.hpp"
#include "library/rom_systems.hpp"
#include "library/titles.hpp"
#include "lucent/log.h"
#include "lucent/text.h"
#include "settings/install_folders.hpp"
#include "ui/message_text.hpp"
#include "ui/size_text.hpp"

namespace opensu::app {
namespace {

namespace fs = std::filesystem;
using lan::RomImport;
using ui::RowKind;

constexpr std::string_view pagePrefix = "lanroms:";
constexpr std::string_view hostsId = "lanroms";
constexpr std::string_view gamePrefix = "lanroms.game:";
constexpr std::string_view allPrefix = "lanroms.all:";
constexpr std::string_view biosPrefix = "lanroms.bios:";
constexpr std::string_view importPrefix = "lanroms.import:";
constexpr std::string_view cancelPrefix = "lanroms.cancel:";
constexpr std::string_view againPrefix = "lanroms.again:";
/// How often the pages are shown again while an import runs.
constexpr std::chrono::milliseconds showEvery{250};

/// `text` split at its first `:`; the rest empty when there is none.
std::pair<std::string, std::string> splitFirst(std::string_view text) {
    const std::size_t colon = text.find(':');
    if (colon == std::string_view::npos) {
        return {std::string{text}, {}};
    }
    return {std::string{text.substr(0, colon)}, std::string{text.substr(colon + 1)}};
}

std::string percentOf(std::uint64_t done, std::uint64_t total) {
    return std::to_string(total == 0 ? 100 : done * 100 / total) + " %";
}

std::string valueOf(const RomImport::Progress& progress) {
    switch (progress.state) {
    case RomImport::State::Queued:
        return "Queued";
    case RomImport::State::Fetching:
        return percentOf(progress.done, progress.total);
    case RomImport::State::Waiting:
        return "Waiting · " + percentOf(progress.done, progress.total);
    case RomImport::State::Checking:
        return "Checking";
    case RomImport::State::Done:
        return "Done";
    case RomImport::State::Failed:
        return "Failed";
    }
    return {};
}

bool ended(const RomImport::Progress& progress) {
    return progress.state == RomImport::State::Done || progress.state == RomImport::State::Failed;
}

} // namespace

lan::RomImport::Setup LanRoms::importSetup(fs::path staging,
                                           std::shared_ptr<const library::roms::RomTree> tree) {
    return RomImport::Setup{
        .selfId = {},
        .staging = std::move(staging),
        .link = {},
        .place =
            [tree = std::move(tree)](const RomImport::Item& /*item*/, const RomImport::File& file,
                                     const fs::path& staged, std::string& error) {
                if (!tree->place(file.folder, file.place, staged, error)) {
                    return false;
                }
                if (file.executable) {
                    std::error_code ec;
                    fs::permissions(file.folder / file.place,
                                    fs::perms::owner_exec | fs::perms::group_exec |
                                        fs::perms::others_exec,
                                    fs::perm_options::add, ec);
                    if (ec) {
                        error = "cannot let " + file.place + " run: " + ec.message();
                        return false;
                    }
                }
                return true;
            },
        .changed = {}};
}

void LanRoms::share(const std::vector<library::Game>& games) {
    lan::RomShelf::Contents contents{.roots = hooks_.romFolders(), .games = {}, .bios = {}};
    std::set<std::string, std::less<>> romsHere;
    for (const library::Game& game : games) {
        // Every game: the shelf offers ROMs and, apart, the installs a store here can take over.
        contents.games.push_back(game);
        if (game.source != library::Source::Rom) {
            continue;
        }
        romsHere.insert(game.sourceId + "\n" + library::titleKey(game.title));
        romsHere.insert(game.sourceId + "\nfile:" + game.file.filename().string());
        if (!contents.bios.contains(game.sourceId)) {
            contents.bios[game.sourceId] = hooks_.biosToShare(game.sourceId);
        }
    }
    romsHere_.set(std::move(romsHere));
    lan_.shareRoms(std::move(contents));
}

bool LanRoms::here(const std::string& system, const lan::wire::RomGame& game) const {
    // By title, or by file name where this catalog has not named the game yet (an arcade set).
    const std::set<std::string, std::less<>>& roms = romsHere_.get();
    return roms.contains(system + "\n" + library::titleKey(game.title)) ||
           roms.contains(system + "\nfile:" + fs::path{game.entry}.filename().string());
}

std::string LanRoms::pageOf(const std::string& peerId) {
    return std::string{pagePrefix} + peerId;
}

bool LanRoms::owns(const std::string& id) {
    return id.starts_with(gamePrefix) || id.starts_with(allPrefix) || id.starts_with(biosPrefix) ||
           id.starts_with(importPrefix) || id.starts_with(cancelPrefix) ||
           id.starts_with(againPrefix);
}

std::optional<std::string> LanRoms::entry() const {
    const lan::LanNode* node = lan_.node();
    if (node == nullptr) {
        return std::nullopt;
    }
    const std::vector<lan::Peer> paired = node->paired();
    if (paired.empty()) {
        return std::nullopt;
    }
    return paired.size() == 1 ? pageOf(paired.front().id) : std::string{hostsId};
}

std::string LanRoms::gameKey(std::uint32_t root, const std::string& entry) {
    return std::to_string(root) + ":" + entry;
}

std::string LanRoms::itemId(const std::string& peerId, const std::string& key) {
    return "rom:" + peerId + ":" + key;
}

bool LanRoms::copyHere(const library::Game& game) {
    const std::string prefix = "lan:" + game.hostId + ":";
    if (game.source != library::Source::Remote || !game.id.starts_with(prefix)) {
        return true;
    }
    if (copying(game.id)) {
        return false;
    }
    if (hooks_.installing(game)) {
        hooks_.say(game.title + " is already being installed on this device", false);
        return false;
    }
    copies_.erase(game.id);
    // The host's own id: a game it runs more than one way is listed here once per way.
    wanted_[game.id] = Wanted{game.hostId, game.sourceId, game.id, game.title};
    ask(game.hostId);
    look();
    return true;
}

bool LanRoms::copying(const std::string& remoteId) const {
    if (wanted_.contains(remoteId) || listingFiles_.contains(remoteId)) {
        return true;
    }
    const auto copy = copies_.find(remoteId);
    const lan::LanNode* node = lan_.node();
    if (copy == copies_.end() || node == nullptr) {
        return false;
    }
    if (adopting_.contains(copy->second)) {
        return true;
    }
    return std::ranges::any_of(node->imports().progress(),
                               [&](const RomImport::Progress& progress) {
                                   return progress.id == copy->second && !ended(progress);
                               });
}

std::vector<CopyLook> LanRoms::downloads() const {
    const lan::LanNode* node = lan_.node();
    if (node == nullptr) {
        return {};
    }
    std::vector<CopyLook> out;
    for (const RomImport::Progress& progress : node->imports().progress()) {
        CopyLook look{.id = progress.id,
                      .title = progress.title,
                      .from = lan_.peerName(progress.host),
                      .state = DownloadState::Queued,
                      .done = progress.done,
                      .total = progress.total,
                      .detail = progress.note};
        switch (progress.state) {
        case RomImport::State::Queued:
            break;
        case RomImport::State::Fetching:
            look.state = DownloadState::Downloading;
            break;
        case RomImport::State::Waiting:
            look.state = DownloadState::Paused;
            break;
        case RomImport::State::Checking:
            look.state = DownloadState::Installing;
            break;
        case RomImport::State::Done:
            look.state = adopting_.contains(progress.id) ? DownloadState::Installing
                                                         : DownloadState::Finished;
            break;
        case RomImport::State::Failed:
            look.state = DownloadState::Failed;
            break;
        }
        out.push_back(std::move(look));
    }
    return out;
}

void LanRoms::cancelCopy(const std::string& id) {
    lan::LanNode* node = lan_.node();
    if (node == nullptr) {
        return;
    }
    lucent::info("lan", "copy {} cancelled", id);
    node->imports().drop(id);
    if (const auto copy = adopting_.find(id); copy != adopting_.end()) {
        const fs::path& folder = copy->second.folder;
        std::error_code ec;
        for (const std::string& file : copy->second.files) {
            fs::path at = folder / file;
            fs::remove(at, ec);
            // The folders the copy made, emptied, go too.
            for (at = at.parent_path(); at != folder.parent_path() && fs::is_empty(at, ec);
                 at = at.parent_path()) {
                fs::remove(at, ec);
            }
        }
        adopting_.erase(copy);
    }
    look();
}

void LanRoms::copyListed(const Wanted& wanted) {
    const std::string host = lan_.peerName(wanted.peerId);
    const Listing& listing = listings_.get().at(wanted.peerId);
    if (!listing.error.empty()) {
        hooks_.say("Couldn't copy " + wanted.title + " from " + host + ". " +
                       ui::sentence(listing.error),
                   true);
        return;
    }
    for (const lan::wire::RomConsole& console : listing.consoles) {
        for (const lan::wire::RomGame& game : console.games) {
            if (game.id != wanted.hostGameId) {
                continue;
            }
            Picks picks;
            picks.games.insert(gameKey(game.root, game.entry));
            copies_[wanted.remoteId] = itemId(wanted.peerId, gameKey(game.root, game.entry));
            startImport(wanted.peerId, picks);
            return;
        }
    }
    const auto install =
        std::ranges::find(listing.installs, wanted.hostGameId, &lan::wire::InstallCopy::id);
    if (install == listing.installs.end()) {
        hooks_.say(host + " does not offer " + wanted.title + " to copy", true);
        return;
    }
    std::string why;
    const std::optional<fs::path> folder = hooks_.copyFolder(*install, why);
    if (!folder) {
        hooks_.say("Couldn't copy " + wanted.title + " here. " + ui::sentence(why), true);
        return;
    }
    const std::string& remoteId = wanted.remoteId;
    const bool asked = lan_.askInstallFiles(
        wanted.peerId, install->id,
        [arrived = arrived_, remoteId = remoteId](
            std::optional<std::vector<lan::wire::RomFile>> files, std::string error) {
            const std::lock_guard lock{arrived->mutex};
            arrived->files.emplace_back(remoteId, std::move(files), std::move(error));
        });
    if (!asked) {
        hooks_.say("Another copy is being set up. Try copying " + wanted.title +
                       " again in a moment.",
                   false);
        return;
    }
    listingFiles_[remoteId] = InstallCopy{wanted.peerId, *install, *folder};
}

void LanRoms::copyFiles(const std::string& remoteId, const InstallCopy& copy,
                        const std::vector<lan::wire::RomFile>& files) {
    lan::LanNode* node = lan_.node();
    if (node == nullptr) {
        return;
    }
    const std::string host = lan_.peerName(copy.peerId);
    RomImport::Item item{"copy:" + copy.peerId + ":" + copy.install.id,
                         copy.peerId,
                         host,
                         copy.install.title,
                         copy.install.store,
                         {}};
    InstallCopy placed = copy;
    for (const lan::wire::RomFile& file : files) {
        placed.files.push_back(file.path);
        item.files.push_back(RomImport::File{
            lan::wire::RomKind::Install, 0, copy.install.id + "/" + file.path, file.bytes,
            copy.folder.parent_path(), copy.folder.filename().generic_string() + "/" + file.path,
            file.executable});
    }
    lucent::info("lan", "copying {} ({} files) from {} into {}", copy.install.title, files.size(),
                 host, copy.folder.string());
    copies_[remoteId] = item.id;
    adopting_[item.id] = std::move(placed);
    node->imports().add({std::move(item)});
    look();
    hooks_.say("Copying " + copy.install.title + " from " + host, false);
}

bool LanRoms::adoptCopies() {
    const lan::LanNode* node = lan_.node();
    if (adopting_.empty() || node == nullptr) {
        return false;
    }
    const std::size_t before = adopting_.size();
    const std::vector<RomImport::Progress> all = node->imports().progress();
    for (auto copy = adopting_.begin(); copy != adopting_.end();) {
        const auto progress = std::ranges::find(all, copy->first, &RomImport::Progress::id);
        if (progress == all.end() || progress->state == RomImport::State::Failed) {
            copy = adopting_.erase(copy);
            continue;
        }
        if (progress->state != RomImport::State::Done) {
            ++copy;
            continue;
        }
        const lan::wire::InstallCopy& install = copy->second.install;
        library::Game game;
        game.source = library::sourceOfKey(install.store).value_or(library::Source::Own);
        game.sourceId = install.storeId;
        game.id = install.store + ":" + install.storeId;
        game.title = install.title;
        game.fromFumarole = game.source == library::Source::Steam;
        const std::optional<std::string> refused =
            hooks_.adopt(game, copy->second.folder, install.platform);
        if (!refused) {
            // Another install runs; taken over once it ends.
            ++copy;
            continue;
        }
        if (refused->empty()) {
            lucent::info("lan", "{} copied into {}, taken over here", install.title,
                         copy->second.folder.string());
            hooks_.say(install.title + " copied", false);
            hooks_.reloadCatalog();
        } else {
            hooks_.say("Couldn't take over " + install.title + ". " + ui::sentence(*refused), true);
        }
        copy = adopting_.erase(copy);
    }
    return adopting_.size() != before;
}

std::optional<std::string> LanRoms::copyState(const library::Game& game) const {
    if (game.source != library::Source::Remote ||
        (game.remote.source != library::key(library::Source::Rom) &&
         !hooks_.takesCopy(game.remote.source))) {
        return std::nullopt;
    }
    const auto copy = copyStates_.get().find(game.id);
    return copy == copyStates_.get().end() ? std::string{} : copy->second;
}

void LanRoms::opening(const std::string& id) {
    if (!id.starts_with(pagePrefix)) {
        return;
    }
    const auto [peerId, system] = splitFirst(std::string_view{id}.substr(pagePrefix.size()));
    const Listings& listings = listings_.get();
    const auto known = listings.find(peerId);
    if (system.empty() || known == listings.end() || !known->second.error.empty()) {
        ask(peerId);
    }
}

void LanRoms::ask(const std::string& peerId) {
    Listings next = listings_.get();
    Listing& listing = next[peerId];
    if (listing.asking) {
        return;
    }
    const bool asked =
        lan_.askRoms(peerId, [arrived = arrived_, peerId = peerId](
                                 std::optional<lan::wire::Shelf> got, std::string error) {
            Listing answer;
            if (got) {
                answer.consoles = std::move(got->consoles);
                answer.installs = std::move(got->installs);
            } else {
                answer.error = error.empty() ? std::string{"it did not answer"} : std::move(error);
            }
            const std::lock_guard lock{arrived->mutex};
            arrived->listings.emplace_back(peerId, std::move(answer));
        });
    listing.asking = asked;
    if (!asked && lan_.node() == nullptr) {
        listing.error = "LAN is off";
    }
    listings_.set(std::move(next));
}

void LanRoms::look() {
    const lan::LanNode* node = lan_.node();
    imports_.set(node == nullptr ? std::vector<RomImport::Progress>{} : node->imports().progress());
    Copies copies;
    for (const auto& [id, wanted] : wanted_) {
        copies.emplace(id, "Asking " + lan_.peerName(wanted.peerId));
    }
    for (const auto& [id, copy] : listingFiles_) {
        copies.emplace(id, "Asking " + lan_.peerName(copy.peerId));
    }
    for (const auto& [id, item] : copies_) {
        const auto progress = std::ranges::find(imports_.get(), item, &RomImport::Progress::id);
        if (progress != imports_.get().end()) {
            copies.emplace(id, progress->state == RomImport::State::Done && adopting_.contains(item)
                                   ? std::string{"Taking over"}
                                   : valueOf(*progress));
        }
    }
    copyStates_.set(std::move(copies));
}

void LanRoms::service() {
    std::vector<std::pair<std::string, Listing>> listings;
    decltype(Arrived::files) files;
    {
        const std::lock_guard lock{arrived_->mutex};
        listings.swap(arrived_->listings);
        files.swap(arrived_->files);
    }
    bool show = !listings.empty() || !files.empty();
    for (auto& [remoteId, got, error] : files) {
        const auto copy = listingFiles_.find(remoteId);
        if (copy == listingFiles_.end()) {
            continue;
        }
        if (got) {
            copyFiles(remoteId, copy->second, *got);
        } else {
            hooks_.say("Couldn't copy " + copy->second.install.title + ". " + ui::sentence(error),
                       true);
        }
        listingFiles_.erase(copy);
    }
    show = adoptCopies() || show;
    for (auto& [peerId, listing] : listings) {
        if (listing.error.empty()) {
            lucent::info("lan", "{} offers ROMs of {} consoles", lan_.peerName(peerId),
                         listing.consoles.size());
        } else {
            lucent::warn("lan", "the ROMs of {} cannot be listed: {}", lan_.peerName(peerId),
                         listing.error);
        }
        Listings next = listings_.get();
        next[peerId] = std::move(listing);
        listings_.set(std::move(next));
        for (auto wanted = wanted_.begin(); wanted != wanted_.end();) {
            if (wanted->second.peerId != peerId) {
                ++wanted;
                continue;
            }
            const Wanted copy = wanted->second;
            wanted = wanted_.erase(wanted);
            copyListed(copy);
        }
    }
    show = show || (lan_.node() == nullptr && !imports_.get().empty());
    const auto now = std::chrono::steady_clock::now();
    if (news_->load() && now - shown_ >= showEvery) {
        news_->store(false);
        shown_ = now;
        look();
        const auto done = static_cast<std::size_t>(std::ranges::count(
            imports_.get(), RomImport::State::Done, &RomImport::Progress::state));
        if (done > done_) {
            hooks_.reloadCatalog();
        }
        done_ = done;
    }
    if (show) {
        look();
    }
}

std::vector<LanRoms::OfferedBios> LanRoms::offeredBios(const std::string& peerId,
                                                       const Picks& picks) const {
    std::vector<OfferedBios> offered;
    const auto listing = listings_.get().find(peerId);
    if (listing == listings_.get().end()) {
        return offered;
    }
    std::set<std::string> systems;
    for (const lan::wire::RomConsole& console : listing->second.consoles) {
        // Its games picked, or here already without their BIOS.
        const bool picked = std::ranges::any_of(console.games, [&](const lan::wire::RomGame& game) {
            return picks.games.contains(gameKey(game.root, game.entry)) ||
                   here(console.system, game);
        });
        if (!picked || !systems.insert(console.system).second) {
            continue;
        }
        const std::optional<library::roms::CoreBios> here = hooks_.bios(console.system);
        if (!here) {
            continue;
        }
        for (const lan::wire::RomConsole& from : listing->second.consoles) {
            if (from.system != console.system) {
                continue;
            }
            for (const lan::wire::RomFile& file : from.bios) {
                // A core that takes any image of a folder lists the folder.
                const auto wanted =
                    std::ranges::find_if(here->files, [&](const library::roms::CoreBios::File& f) {
                        return !f.present && (f.firmware.path == file.path ||
                                              file.path.starts_with(f.firmware.path + "/"));
                    });
                if (wanted == here->files.end() ||
                    std::ranges::any_of(offered, [&](const OfferedBios& kept) {
                        return kept.file.path == file.path;
                    })) {
                    continue;
                }
                // Picked unless the core starts without it.
                const bool byDefault = here->without == library::roms::WithoutBios::Needed &&
                                       !wanted->firmware.optional;
                const bool picked = byDefault ? !picks.biosOff.contains(file.path)
                                              : picks.biosOn.contains(file.path);
                offered.push_back(OfferedBios{console.system, file, picked});
            }
        }
    }
    return offered;
}

std::optional<ui::SettingsCategory> LanRoms::subPage(const std::string& id) const {
    if (id == hostsId) {
        return hostsPage();
    }
    if (!id.starts_with(pagePrefix)) {
        return std::nullopt;
    }
    const auto [peerId, system] = splitFirst(std::string_view{id}.substr(pagePrefix.size()));
    ui::SettingsCategory page = system.empty() ? hostPage(peerId) : consolePage(peerId, system);
    // What comes here from a paired device is picked on its page, never from Quick settings.
    for (ui::SettingsRow& row : page.rows) {
        row.pinnable = false;
    }
    return page;
}

ui::SettingsCategory LanRoms::hostsPage() const {
    ui::SettingsCategory page{std::string{hostsId}, "Import ROMs from", {}};
    const LanService::Standing& standing = lan_.observed().get();
    const std::vector<lan::Sighting>& seen = standing.seen;
    for (const lan::Peer& peer : standing.paired) {
        const bool online = std::ranges::find(seen, peer.id, &lan::Sighting::id) != seen.end();
        page.rows.push_back(ui::makePage(
            pageOf(peer.id), peer.name,
            online ? "Its ROMs by console, to import here" : "Not on the LAN now", ""));
    }
    return page;
}

ui::SettingsCategory LanRoms::hostPage(const std::string& peerId) const {
    const std::string host = lan_.peerName(peerId);
    ui::SettingsCategory page{pageOf(peerId), "ROMs on " + host, {}};
    const auto listing = listings_.get().find(peerId);
    const auto picks = picks_.get().find(peerId);
    if (listing == listings_.get().end() || listing->second.asking) {
        page.rows.push_back(ui::makeRow("lanroms.status", RowKind::Info, "Asking " + host,
                                        "For the ROMs it has", ""));
    } else if (!listing->second.error.empty()) {
        page.rows.push_back(
            ui::makeRow(std::string{againPrefix} + peerId, RowKind::Action, "Ask again",
                        "It could not list its ROMs: " + listing->second.error, ""));
    } else {
        // Consoles by key; the host may keep one console's games in more than one folder.
        std::map<std::string, std::pair<std::size_t, std::uint64_t>> consoles;
        std::map<std::string, std::size_t> picked;
        for (const lan::wire::RomConsole& console : listing->second.consoles) {
            for (const lan::wire::RomGame& game : console.games) {
                auto& [count, size] = consoles[console.system];
                ++count;
                size += game.bytes();
                if (picks != picks_.get().end() && !here(console.system, game) &&
                    picks->second.games.contains(gameKey(game.root, game.entry))) {
                    ++picked[console.system];
                }
            }
        }
        page.rows.push_back(ui::makeHeading("Consoles"));
        for (const auto& [key, facts] : consoles) {
            const std::size_t chosen = picked.contains(key) ? picked.at(key) : 0;
            page.rows.push_back(ui::makePage(
                pageOf(peerId) + ":" + key, library::roms::systemLabel(key),
                lucent::text::counted(facts.first, "game") + " · " + ui::sizeText(facts.second),
                chosen == 0 ? "" : std::to_string(chosen) + " picked"));
        }
        if (consoles.empty()) {
            page.rows.push_back(ui::makeRow("lanroms.none", RowKind::Info, "No ROMs",
                                            host + " lists no ROMs to import", ""));
        }
        const std::vector<OfferedBios> bios =
            offeredBios(peerId, picks != picks_.get().end() ? picks->second : Picks{});
        if (!bios.empty()) {
            page.rows.push_back(ui::makeHeading("BIOS"));
        }
        for (const OfferedBios& file : bios) {
            page.rows.push_back(ui::makeToggle(
                std::string{biosPrefix} + peerId + ":" + file.file.path, file.file.path,
                "For " + library::roms::systemLabel(file.system) + " · " +
                    ui::sizeText(file.file.bytes) + " · the runner here lacks it",
                file.picked));
        }
        if (std::optional<ui::SettingsRow> import = importRow(peerId)) {
            page.rows.push_back(std::move(*import));
        }
    }
    std::vector<RomImport::Progress> imports = imports_.get();
    std::erase_if(imports, [&](const RomImport::Progress& progress) {
        return progress.host != peerId;
    });
    if (imports.empty()) {
        return page;
    }
    std::uint64_t done = 0;
    std::uint64_t total = 0;
    bool running = false;
    for (const RomImport::Progress& progress : imports) {
        done += progress.done;
        total += progress.total;
        running = running || !ended(progress);
    }
    page.rows.push_back(ui::makeHeading("Importing"));
    page.rows.push_back(ui::makeRow("lanroms.total", RowKind::Info, "All",
                                    ui::sizeText(done) + " of " + ui::sizeText(total),
                                    percentOf(done, total)));
    for (const RomImport::Progress& progress : imports) {
        std::string note = progress.note;
        if (note.empty()) {
            note =
                library::roms::systemLabel(progress.system) + " · " + ui::sizeText(progress.total);
        }
        page.rows.push_back(ui::makeRow("lanroms.item:" + progress.id, RowKind::Info,
                                        progress.title, note, valueOf(progress)));
    }
    if (running) {
        page.rows.push_back(ui::makeRow(std::string{cancelPrefix} + peerId, RowKind::Action,
                                        "Stop importing", "What has not arrived is dropped", ""));
    }
    return page;
}

std::optional<ui::SettingsRow> LanRoms::importRow(const std::string& peerId) const {
    const auto listing = listings_.get().find(peerId);
    const auto picks = picks_.get().find(peerId);
    if (listing == listings_.get().end() || picks == picks_.get().end()) {
        return std::nullopt;
    }
    std::size_t games = 0;
    std::uint64_t bytes = 0;
    for (const lan::wire::RomConsole& console : listing->second.consoles) {
        for (const lan::wire::RomGame& game : console.games) {
            if (!here(console.system, game) &&
                picks->second.games.contains(gameKey(game.root, game.entry))) {
                ++games;
                bytes += game.bytes();
            }
        }
    }
    std::size_t bios = 0;
    for (const OfferedBios& file : offeredBios(peerId, picks->second)) {
        if (file.picked) {
            ++bios;
            bytes += file.file.bytes;
        }
    }
    if (games == 0 && bios == 0) {
        return std::nullopt;
    }
    return ui::makeRow(std::string{importPrefix} + peerId, RowKind::Action,
                       "Import " + (games > 0 ? lucent::text::counted(games, "game")
                                              : lucent::text::counted(bios, "BIOS file")),
                       ui::sizeText(bytes) + (games > 0 ? " into this " OPENSU_DISPLAY_NAME
                                                          "'s ROM folder"
                                                        : " into the runner's BIOS folder"),
                       "");
}

ui::SettingsCategory LanRoms::consolePage(const std::string& peerId,
                                          const std::string& system) const {
    ui::SettingsCategory page{
        pageOf(peerId) + ":" + system, library::roms::systemLabel(system), {}};
    const auto listing = listings_.get().find(peerId);
    if (listing == listings_.get().end()) {
        return page;
    }
    const auto picks = picks_.get().find(peerId);
    std::vector<const lan::wire::RomGame*> games;
    std::vector<const lan::wire::RomGame*> already;
    for (const lan::wire::RomConsole& console : listing->second.consoles) {
        if (console.system == system) {
            for (const lan::wire::RomGame& game : console.games) {
                (here(system, game) ? already : games).push_back(&game);
            }
        }
    }
    std::ranges::sort(games, {}, &lan::wire::RomGame::title);
    std::ranges::sort(already, {}, &lan::wire::RomGame::title);
    const auto isPicked = [&](const lan::wire::RomGame& game) {
        return picks != picks_.get().end() &&
               picks->second.games.contains(gameKey(game.root, game.entry));
    };
    std::uint64_t bytes = 0;
    for (const lan::wire::RomGame* game : games) {
        bytes += game->bytes();
    }
    if (!games.empty()) {
        page.rows.push_back(ui::makeToggle(
            std::string{allPrefix} + peerId + ":" + system, "Whole console",
            lucent::text::counted(games.size(), "game") + " · " + ui::sizeText(bytes),
            std::ranges::all_of(games, [&](const lan::wire::RomGame* game) {
                return isPicked(*game);
            })));
    }
    if (std::optional<ui::SettingsRow> import = importRow(peerId)) {
        page.rows.push_back(std::move(*import));
    }
    const std::vector<RomImport::Progress>& imports = imports_.get();
    if (!games.empty()) {
        page.rows.push_back(ui::makeHeading("Games"));
    }
    for (const lan::wire::RomGame* game : games) {
        const std::string key = gameKey(game->root, game->entry);
        std::string rowId{gamePrefix};
        rowId.append(peerId).append(":").append(key);
        std::string note =
            ui::sizeText(game->bytes()) +
            (game->files.size() > 1 ? " · " + lucent::text::counted(game->files.size(), "file")
                                    : "");
        const auto progress =
            std::ranges::find(imports, itemId(peerId, key), &RomImport::Progress::id);
        if (progress != imports.end() && progress->state != RomImport::State::Failed) {
            // On its way: how far, in place of its switch.
            page.rows.push_back(ui::makeRow(std::move(rowId), RowKind::Info, game->title,
                                            std::move(note), valueOf(*progress)));
            continue;
        }
        if (progress != imports.end()) {
            note = "Failed: " + progress->note + " · switch it on and Import to try again";
        }
        page.rows.push_back(
            ui::makeToggle(std::move(rowId), game->title, std::move(note), isPicked(*game)));
    }
    if (!already.empty()) {
        page.rows.push_back(ui::makeHeading("Already here"));
    }
    for (const lan::wire::RomGame* game : already) {
        page.rows.push_back(
            ui::makeRow(std::string{gamePrefix} + peerId + ":" + gameKey(game->root, game->entry),
                        RowKind::Info, game->title, ui::sizeText(game->bytes()), ""));
    }
    return page;
}

void LanRoms::run(const std::string& id) {
    const std::string_view row{id};
    if (row.starts_with(againPrefix)) {
        ask(std::string{row.substr(againPrefix.size())});
        return;
    }
    if (row.starts_with(importPrefix)) {
        const std::string peerId{row.substr(importPrefix.size())};
        const auto picked = picks_.get().find(peerId);
        // A copy: the import takes what it imports off the picks.
        startImport(peerId, picked != picks_.get().end() ? Picks{picked->second} : Picks{});
        return;
    }
    if (row.starts_with(cancelPrefix)) {
        if (lan::LanNode* node = lan_.node()) {
            node->imports().cancel(std::string{row.substr(cancelPrefix.size())});
        }
        look();
        return;
    }
    const std::string_view prefix = row.starts_with(gamePrefix)  ? gamePrefix
                                    : row.starts_with(allPrefix) ? allPrefix
                                                                 : biosPrefix;
    const auto [peerId, rest] = splitFirst(row.substr(prefix.size()));
    AllPicks next = picks_.get();
    Picks& picks = next[peerId];
    if (prefix == gamePrefix) {
        if (!picks.games.erase(rest)) {
            picks.games.insert(rest);
        }
    } else if (prefix == biosPrefix) {
        for (const OfferedBios& file : offeredBios(peerId, picks)) {
            if (file.file.path != rest) {
                continue;
            }
            if (file.picked) {
                picks.biosOff.insert(rest);
                picks.biosOn.erase(rest);
            } else {
                picks.biosOn.insert(rest);
                picks.biosOff.erase(rest);
            }
        }
    } else if (const auto listing = listings_.get().find(peerId);
               listing != listings_.get().end()) {
        std::vector<std::string> keys;
        for (const lan::wire::RomConsole& console : listing->second.consoles) {
            if (console.system == rest) {
                for (const lan::wire::RomGame& game : console.games) {
                    if (!here(console.system, game)) {
                        keys.push_back(gameKey(game.root, game.entry));
                    }
                }
            }
        }
        const bool all = std::ranges::all_of(keys, [&](const std::string& key) {
            return picks.games.contains(key);
        });
        for (const std::string& key : keys) {
            if (all) {
                picks.games.erase(key);
            } else {
                picks.games.insert(key);
            }
        }
    }
    picks_.set(std::move(next));
}

void LanRoms::startImport(const std::string& peerId, const Picks& picks) {
    for (const fs::path& folder : hooks_.romFolders()) {
        if (tree_->writeRefusal(folder).empty()) {
            importInto(peerId, folder, picks);
            return;
        }
    }
    const std::string host = lan_.peerName(peerId);
    PathEditor::Request request;
    request.title = "A ROM folder for the games from " + host;
    request.start = home_;
    request.refusal = [](const fs::path& folder) {
        return settings::refusal(folder, settings::Need::Write);
    };
    request.done = [this, peerId = peerId, picks = picks](const std::optional<fs::path>& folder) {
        if (!folder) {
            return;
        }
        if (const std::string refused = tree_->writeRefusal(*folder); !refused.empty()) {
            hooks_.say(refused, true);
            return;
        }
        hooks_.addRomFolder(*folder);
        importInto(peerId, *folder, picks);
    };
    paths_.begin(std::move(request));
}

std::string LanRoms::consoleFolder(const fs::path& folder, const std::string& system,
                                   const std::string& host) const {
    for (const library::roms::RomNode& node :
         tree_->children(folder).value_or(std::vector<library::roms::RomNode>{})) {
        const library::roms::RomSystem* holds = library::roms::systemForFolder(node.name);
        if (node.folder && holds != nullptr && holds->key == system &&
            fileio::staysInside(node.name)) {
            return node.name;
        }
    }
    return host;
}

void LanRoms::importInto(const std::string& peerId, const fs::path& folder, const Picks& picks) {
    lan::LanNode* node = lan_.node();
    const auto listing = listings_.get().find(peerId);
    if (node == nullptr || listing == listings_.get().end()) {
        return;
    }
    const std::string host = lan_.peerName(peerId);
    std::vector<RomImport::Item> items;
    std::map<std::string, std::string> folders;
    for (const lan::wire::RomConsole& console : listing->second.consoles) {
        const std::string key = console.system + "\n" + console.folder;
        if (!folders.contains(key)) {
            folders[key] = consoleFolder(folder, console.system, console.folder);
        }
        const std::string& mine = folders[key];
        for (const lan::wire::RomGame& game : console.games) {
            if (!picks.games.contains(gameKey(game.root, game.entry)) ||
                here(console.system, game)) {
                continue;
            }
            RomImport::Item item{itemId(peerId, gameKey(game.root, game.entry)),
                                 peerId,
                                 host,
                                 game.title,
                                 console.system,
                                 {}};
            for (const lan::wire::RomFile& file : game.files) {
                item.files.push_back(
                    RomImport::File{lan::wire::RomKind::Rom, game.root, file.path, file.bytes,
                                    folder, mine + file.path.substr(console.folder.size())});
            }
            items.push_back(std::move(item));
        }
    }
    const std::size_t games = items.size();
    for (const OfferedBios& file : offeredBios(peerId, picks)) {
        if (file.picked) {
            items.push_back(RomImport::Item{
                "bios:" + peerId + ":" + file.file.path,
                peerId,
                host,
                file.file.path,
                file.system,
                {RomImport::File{lan::wire::RomKind::Bios, 0, file.file.path, file.file.bytes,
                                 hooks_.biosFolder(), file.file.path}}});
        }
    }
    const std::size_t bios = items.size() - games;
    lucent::info("lan", "importing {} games and {} BIOS files from {} into {}", games, bios, host,
                 tree_->label(folder));
    node->imports().add(std::move(items));
    look();
    // What was imported is no longer picked on the host's page.
    AllPicks left = picks_.get();
    if (const auto page = left.find(peerId); page != left.end()) {
        std::erase_if(page->second.games, [&picks](const std::string& key) {
            return picks.games.contains(key);
        });
        picks_.set(std::move(left));
    }
    hooks_.say("Importing " +
                   (games > 0 ? lucent::text::counted(games, "game")
                              : lucent::text::counted(bios, "BIOS file")) +
                   " from " + host,
               false);
}

std::string LanRoms::glance() const {
    const lan::LanNode* node = lan_.node();
    if (node == nullptr) {
        return {};
    }
    std::string out;
    for (const RomImport::Progress& progress : node->imports().progress()) {
        if (!out.empty()) {
            out += "; ";
        }
        out += progress.title + " " + std::string{lan::label(progress.state)} + " " +
               std::to_string(progress.done) + "/" + std::to_string(progress.total);
    }
    return out;
}

} // namespace opensu::app
