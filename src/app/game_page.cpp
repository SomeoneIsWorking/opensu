#include "game_page.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>
#include <system_error>
#include <utility>

#include "lucent/text.h"

#include "fileio/folder_size.hpp"
#include "library/game_builds.hpp"
#include "library/text_fold.hpp"
#include "ui/size_text.hpp"
#include "ui/version_names.hpp"

namespace opensu::app {
namespace {

using library::saves::EmulatorSaves;
using library::saves::SaveSlot;

/// Files that only name or start a game whose data is in others.
constexpr std::array<std::string_view, 5> partialExtensions{".cue", ".gdi", ".m3u", ".ccd", ".rpx"};
constexpr std::string_view partialName = "eboot.bin";

bool wholeGame(const std::filesystem::path& file) {
    const std::string extension = library::foldText(file.extension().string());
    return library::foldText(file.filename().string()) != partialName &&
           std::ranges::find(partialExtensions, extension) == partialExtensions.end();
}

/// The folder or file that is all of `game`; empty when none is known to be.
std::filesystem::path filesOf(const library::Game& game) {
    if (game.source == library::Source::Remote) {
        return {};
    }
    if (game.installed && !game.installFolder.empty()) {
        return game.installFolder;
    }
    const bool single = game.source == library::Source::Rom || game.appImage;
    return single && wholeGame(game.file) ? game.file : std::filesystem::path{};
}

bool ofStore(const library::Game& game) {
    return game.source.info().store;
}

/// The bytes of the folder or file at `path`; nothing when it cannot be read or `stop` was asked.
std::optional<std::uint64_t> sizeOf(const std::filesystem::path& path,
                                    const std::stop_token& stop) {
    std::error_code error;
    if (std::filesystem::is_directory(path, error)) {
        return fileio::folderSize(path, stop);
    }
    const std::uintmax_t bytes = std::filesystem::file_size(path, error);
    return error ? std::nullopt : std::optional<std::uint64_t>{bytes};
}

std::string savesText(const std::vector<EmulatorSaves>& all) {
    std::size_t held = 0;
    for (const EmulatorSaves& saves : all) {
        held +=
            static_cast<std::size_t>(std::ranges::count_if(saves.slots, [](const SaveSlot& slot) {
                return slot.modified &&
                       (slot.kind != library::saves::SlotKind::Account || slot.current);
            }));
    }
    return held == 0 ? "None yet" : lucent::text::counted(held, "slot");
}

} // namespace

GamePage::GamePage(Hooks hooks)
    : hooks_{std::move(hooks)}, worker_{[this](const std::stop_token& stop) {
          work(stop);
      }} {
}

GamePage::~GamePage() {
    const std::lock_guard lock{mutex_};
    measuring_.request_stop();
}

void GamePage::follow(const observe::Observable<ui::PageAsk>& asks) {
    asking_ = asks.subscribe([this](const ui::PageAsk& ask) {
        answer(ask);
    });
    answer(asks.get());
}

void GamePage::answer(const ui::PageAsk& ask) {
    {
        const std::lock_guard lock{mutex_};
        measuring_.request_stop();
        job_.reset();
        done_.reset();
    }
    due_.reset();
    ui::GamePageFacts next{.gameId = ask.gameId, .folder = ask.folder};
    if (ask.folder) {
        for (library::Game& game : hooks_.inside(*ask.folder)) {
            next.inside.push_back({.gameId = std::move(game.id),
                                   .title = std::move(game.title),
                                   .art = game.artwork.empty() ? game.artworkWide : game.artwork});
        }
    }
    const library::Game* game = ask.gameId.empty() ? nullptr : hooks_.game(ask.gameId);
    if (game == nullptr) {
        facts_.set(std::move(next));
        return;
    }
    // The same game shown again keeps what was found of it until that is read anew.
    const ui::GamePageFacts& known = facts_.get();
    const bool again = known.gameId == ask.gameId;
    if (again) {
        next.versions = known.versions;
    }
    next.favourite = hooks_.favourite(*game);
    next.settings = hooks_.settings(*game);
    if (!filesOf(*game).empty()) {
        next.size = again && known.size ? *known.size : std::string{};
    } else if (ofStore(*game) && !game->installed) {
        next.size = "Not installed";
    }
    if (game->cloudSaves) {
        next.saves = "In the cloud";
    } else if (hooks_.keepsSaves(*game)) {
        next.saves = again && known.saves ? *known.saves : std::string{};
    }
    due_ = Clock::now() + rest;
    facts_.set(std::move(next));
}

void GamePage::service(Clock::time_point now) {
    std::optional<Done> done;
    {
        const std::lock_guard lock{mutex_};
        done = std::exchange(done_, std::nullopt);
    }
    if (done) {
        take(std::move(*done));
    }
    if (due_ && now >= *due_) {
        due_.reset();
        findOut();
    }
}

void GamePage::findOut() {
    ui::GamePageFacts next = facts_.get();
    const library::Game* game = hooks_.game(next.gameId);
    if (game == nullptr) {
        return;
    }
    next.versions.clear();
    const std::vector<library::Game> versions = hooks_.versions(*game);
    const std::vector<std::string> names = ui::versionNames(versions);
    for (std::size_t at = 0; at < versions.size(); ++at) {
        if (library::buildKey(versions[at]) != library::buildKey(*game)) {
            next.versions.push_back(ui::pageVersionOf(versions[at], *game, names[at]));
        }
    }
    Job job{.gameId = next.gameId, .measured = filesOf(*game), .sizeKey = {}, .saves = {}};
    if (!job.measured.empty()) {
        // An update changes the size of the same folder.
        job.sizeKey = job.measured.string() + (game->updateAvailable ? "|old" : "|current");
        if (const auto known = sizes_.find(job.sizeKey); known != sizes_.end()) {
            next.size = known->second;
            job.measured.clear();
        }
    }
    if (!game->cloudSaves && hooks_.keepsSaves(*game)) {
        job.saves = hooks_.saves(*game);
    }
    if (!job.measured.empty() || job.saves) {
        const std::lock_guard lock{mutex_};
        measuring_ = std::stop_source{};
        job_ = std::move(job);
        wake_.notify_one();
    }
    facts_.set(std::move(next));
}

void GamePage::take(Done done) {
    ui::GamePageFacts next = facts_.get();
    if (next.gameId != done.gameId) {
        return;
    }
    if (!done.sizeKey.empty()) {
        if (done.size) {
            sizes_.insert_or_assign(done.sizeKey, *done.size);
        }
        next.size = std::move(done.size);
    }
    if (done.saves) {
        next.saves = std::move(done.saves);
    }
    facts_.set(std::move(next));
}

void GamePage::work(const std::stop_token& stop) {
    while (true) {
        Job job;
        std::stop_token measuring;
        {
            std::unique_lock lock{mutex_};
            wake_.wait(lock, stop, [this] {
                return job_.has_value();
            });
            if (!job_) {
                return;
            }
            job = std::move(*job_);
            job_.reset();
            measuring = measuring_.get_token();
        }
        Done done{.gameId = std::move(job.gameId), .sizeKey = {}, .size = {}, .saves = {}};
        if (job.saves) {
            done.saves = savesText(job.saves());
        }
        if (!job.measured.empty()) {
            done.sizeKey = std::move(job.sizeKey);
            if (const std::optional<std::uint64_t> bytes = sizeOf(job.measured, measuring)) {
                done.size = ui::sizeText(*bytes);
            }
        }
        const std::lock_guard lock{mutex_};
        if (!measuring.stop_requested()) {
            done_ = std::move(done);
        }
    }
}

} // namespace opensu::app
