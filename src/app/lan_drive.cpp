#include "lan_drive.hpp"

#include <algorithm>
#include <utility>

#include "library/game_folder.hpp"
#include "library/own_games.hpp"
#include "lucent/log.h"
#include "secrets/crypto.hpp"
#include "secrets/secret.hpp"
#include "ui/message_text.hpp"

namespace opensu::app {
namespace {

namespace fs = std::filesystem;
using library::Source;

constexpr std::size_t keyLength = 16;

/// Whether a game of `store` starts from its folder alone, with no store's client or sign-in.
bool startsFromFolder(const std::string& store) {
    return store == library::key(Source::Own) || store == library::key(Source::Gog);
}

/// `hostId`'s install `installId` as a folder name of its own.
std::string keyOf(const std::string& hostId, const std::string& installId) {
    return secrets::hexText(secrets::crypto::sha256(hostId + "\n" + installId))
        .substr(0, keyLength);
}

} // namespace

LanDrive::LanDrive(std::shared_ptr<LanDoor> door, Places places, Hooks hooks)
    : door_{std::move(door)}, places_{std::move(places)}, hooks_{std::move(hooks)} {
}

LanDrive::~LanDrive() = default;

std::optional<std::string> LanDrive::state(const library::Game& game) const {
    if (!lan::DriveMount::built() || game.source != Source::Remote || !game.hostOnline ||
        !startsFromFolder(game.remote.source)) {
        return std::nullopt;
    }
    const auto known = states_.get().find(game.id);
    return known == states_.get().end() ? std::string{} : known->second;
}

void LanDrive::note() {
    States next;
    if (!opening_.empty()) {
        next[opening_] = "Opening";
    }
    for (const auto& [id, drive] : playing_) {
        next[drive->remote.id] = "Playing";
    }
    states_.set(std::move(next));
}

void LanDrive::play(const library::Game& game) {
    if (!opening_.empty()) {
        hooks_.say("Another game is still opening from its device.", false);
        return;
    }
    const auto playing = std::ranges::find_if(playing_, [&game](const auto& entry) {
        return entry.second->remote.id == game.id;
    });
    if (playing != playing_.end()) {
        // Back to it, or a start that was held and given up.
        if (const std::optional<library::Game>& local = playing->second->local) {
            (void)hooks_.launch(*local);
        }
        return;
    }
    opening_ = game.id;
    note();
    auto drive = std::make_unique<Drive>();
    drive->remote = game;
    opener_ = std::jthread{[door = door_, places = places_, news = news_,
                            drive = std::move(drive)](const std::stop_token& stop) mutable {
        open(*drive, door, places, news, stop);
        const std::lock_guard lock{news->mutex};
        news->opened = std::move(drive);
    }};
}

void LanDrive::open(Drive& drive, const std::shared_ptr<LanDoor>& door, const Places& places,
                    const std::shared_ptr<News>& news, const std::stop_token& stop) {
    const std::string& host = drive.remote.hostId;
    std::optional<lan::wire::InstallCopy> install;
    std::optional<std::vector<lan::wire::RomFile>> files;
    const bool entered =
        door->enter(stop, [&](const lan::LanNode& node, const std::stop_token& ending) {
            const std::optional<std::vector<lan::wire::InstallCopy>> installs =
                node.installsOf(ending, host, drive.why);
            if (!installs) {
                return;
            }
            const auto found =
                std::ranges::find(*installs, drive.remote.sourceId, &lan::wire::InstallCopy::id);
            if (found == installs->end()) {
                drive.why = drive.remote.hostName + " does not offer its files";
                return;
            }
            install = *found;
            files = node.installFilesOf(ending, host, found->id, drive.why);
        });
    if (!entered) {
        drive.why = "LAN is off";
    }
    if (!files || !install) {
        return;
    }
    if (install->platform == "mac") {
        drive.why = "it is a build for the Mac";
        return;
    }
    drive.key = keyOf(host, install->id);
    const fs::path here = places.data / drive.key;
    const lan::InstallDrive::Setup setup{
        .places = {.cache = places.cache / drive.key, .layer = here / "written"},
        .fetch = [door, host, id = install->id](const std::string& path, std::uint64_t offset,
                                                std::uint64_t length) -> net::Result<std::string> {
            std::string why = "LAN is off";
            std::optional<std::string> got;
            door->enter({}, [&](const lan::LanNode& node, const std::stop_token& ending) {
                got = node.installChunkOf(ending, host, id, path, offset, length, why);
            });
            if (!got) {
                return net::Failure{std::move(why)};
            }
            return *std::move(got);
        },
        .lost =
            [news, key = drive.key](const std::string& why) {
                const std::lock_guard lock{news->mutex};
                news->lost[key] = why;
            },
    };
    const fs::path at = here / "game";
    drive.mount = lan::DriveMount::open(*files, setup, at, places.helper, drive.why);
    if (!drive.mount) {
        return;
    }
    std::optional<library::own::Entry> entry = library::folder::gameIn(at);
    if (!entry) {
        drive.why = "no program that starts it is in its folder";
        return;
    }
    // The same each time, so its prefix and settings here are found again.
    entry->id = "lan-" + drive.key;
    entry->title = drive.remote.title;
    entry->folder = at;
    drive.local = library::own::gameOf(*entry);
    drive.local->artwork = drive.remote.artwork;
    lucent::info("lan", "{} opened from {}: {} files, starting {}", drive.remote.title,
                 drive.remote.hostName, files->size(), entry->file.string());
}

void LanDrive::service() {
    std::unique_ptr<Drive> opened;
    std::map<std::string, std::string> lost;
    {
        const std::lock_guard lock{news_->mutex};
        opened = std::move(news_->opened);
        lost.swap(news_->lost);
    }
    if (opened) {
        opening_.clear();
        if (!opened->local) {
            hooks_.say("Couldn't open " + opened->remote.title + " from " +
                           opened->remote.hostName + ". " + ui::sentence(opened->why),
                       true);
        } else if (const library::Game local = *opened->local; hooks_.launch(local)) {
            playing_[local.id] = std::move(opened);
        }
        note();
    }
    for (const auto& [key, why] : lost) {
        const auto drive = std::ranges::find_if(playing_, [&key](const auto& entry) {
            return entry.second->key == key;
        });
        if (drive != playing_.end()) {
            hooks_.end(drive->first, "its files on " + drive->second->remote.hostName +
                                         " can't be reached. " + ui::sentence(why));
        }
    }
}

void LanDrive::ended(const library::Game& game) {
    const auto drive = playing_.find(game.id);
    if (drive == playing_.end()) {
        return;
    }
    const lan::InstallDrive::Tally tally = drive->second->mount->tally();
    lucent::info("lan", "{} ended: {} bytes read from {}, {} from the blocks kept here", game.title,
                 tally.fetched, drive->second->remote.hostName, tally.kept);
    playing_.erase(drive);
    note();
}

} // namespace opensu::app
