#include "artwork_fetcher.hpp"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <set>
#include <stdexcept>
#include <utility>

#include "game_icon.hpp"
#include "gog_art.hpp"
#include "library/game_folder.hpp"
#include "library/named_art.hpp"
#include "libretro_index.hpp"
#include "lucent/log.h"
#include "rom_systems.hpp"

namespace opensu::artwork {
namespace {

/// GOG's size suffix for the library tile, the fallback when gamesdb has no portrait cover.
constexpr std::string_view gogTileSuffix = "_196.jpg";

} // namespace

RemoteSources RemoteSources::of(const config::Config& config) {
    RemoteSources sources;
    sources.adultGames = library::adultGames();
    if (!config.libretroThumbnails.empty()) {
        sources.libretro = config.libretroThumbnails;
    }
    if (!config.steamStandIn.empty()) {
        sources.steam = config.steamStandIn + "/cdn";
        sources.steamStore = config.steamStandIn;
        sources.steamItems = config.steamStandIn + "/items";
        sources.steamTagList = config.steamStandIn + "/taglist";
        sources.steamAssets = config.steamStandIn + "/assets/";
    }
    sources.iconThemes = {config.xdgDataHome / "icons"};
    sources.applications = {config.xdgDataHome / "applications"};
    for (const std::filesystem::path& share : library::folder::flatpakExports(config.xdgDataHome)) {
        sources.iconThemes.push_back(share / "icons");
        sources.applications.push_back(share / "applications");
    }
    sources.iconThemes.insert(sources.iconThemes.end(),
                              {"/usr/local/share/icons", "/usr/share/icons"});
    sources.applications.insert(sources.applications.end(),
                                {"/usr/local/share/applications", "/usr/share/applications"});
    return sources;
}

net::Result<std::vector<std::string>> steamArtUrls(const std::stop_token& stop,
                                                   const net::WebClient& web,
                                                   const RemoteSources& sources,
                                                   const std::string& appId) {
    std::uint32_t app = 0;
    std::from_chars(appId.data(), appId.data() + appId.size(), app);
    const std::string url = library::steam_items::itemsUrl({app}, sources.steamItems);
    const net::Result<std::string> answer = web.get(stop, url);
    if (!answer) {
        return answer.as<std::vector<std::string>>("GetItems: ");
    }
    std::vector<std::string> urls;
    try {
        for (const library::steam_items::Item& item :
             library::steam_items::parseItems(*answer, sources.steamAssets)) {
            for (const std::string& art : {item.portraitUrl, item.headerUrl}) {
                if (!art.empty()) {
                    urls.push_back(art);
                }
            }
        }
    } catch (const std::runtime_error& error) {
        lucent::warn("artwork", "Steam app {}: {}", appId, error.what());
    }
    return urls;
}

ArtworkFetcher::ArtworkFetcher(const ArtworkStore& store, const RemoteSources& sources,
                               library::roms::NameDb names, const SteamGridDb* gridDb)
    : store_{store}, sources_{sources}, names_{std::move(names)}, gridDb_{gridDb},
      worker_{[this](const std::stop_token& stop) {
          run(stop);
      }} {
}

ArtworkFetcher::~ArtworkFetcher() {
    worker_.request_stop();
    wake_.notify_all();
}

bool ArtworkFetcher::keyed() const {
    return gridDb_ != nullptr && gridDb_->connected() && !gridDb_->refused();
}

void ArtworkFetcher::request(const std::vector<library::Game>& games, WideArt wide) {
    const ArtworkStore::Clock::time_point now = ArtworkStore::Clock::now();
    const bool withKey = keyed();
    std::vector<Work> wanted;
    for (const library::Game& game : games) {
        if (store_.wanted(game, withKey, now) || store_.wantsIcon(game)) {
            wanted.emplace_back(game);
        }
    }
    const bool arcade = std::ranges::any_of(games, [](const library::Game& game) {
        return game.source == library::Source::Rom && game.sourceId == "arcade";
    });
    if (arcade && names_.enabled() && !names_.cached()) {
        wanted.emplace_back(NamesWork{});
    }
    if (wide != WideArt::None) {
        for (const library::Game& game : games) {
            if (store_.wantsWide(game, WidePicture::Hero, withKey, now) ||
                store_.wantsWide(game, WidePicture::Logo, withKey, now)) {
                wanted.emplace_back(WideWork{game, wide});
            }
        }
    }
    const std::lock_guard lock{mutex_};
    // An emulator's icon is read from disk, so it goes before the downloads.
    std::vector<Work> runners;
    std::set<std::string, std::less<>> queued;
    for (const library::Game& game : games) {
        const library::EmulatorOption* runs = library::runningEmulator(game);
        if (runs == nullptr || runs->builtIn || !runs->installed || runs->id.empty() ||
            runnersRead_.contains(runs->id) || !queued.insert(runs->id).second) {
            continue;
        }
        std::error_code error;
        if (!std::filesystem::is_regular_file(store_.runnerIconFor(runs->id), error)) {
            runners.emplace_back(RunnerWork{*runs});
        }
    }
    wanted.insert(wanted.begin(), std::make_move_iterator(runners.begin()),
                  std::make_move_iterator(runners.end()));
    queue_ = std::move(wanted);
    wake_.notify_all();
}

std::vector<Fetched> ArtworkFetcher::take() {
    const std::lock_guard lock{mutex_};
    return std::exchange(done_, {});
}

void ArtworkFetcher::prioritize(const std::vector<std::string>& covers,
                                const std::vector<std::string>& wide) {
    const std::lock_guard lock{mutex_};
    auto front = queue_.begin();
    const auto bring = [this, &front](const auto& holds) {
        if (const auto found = std::find_if(front, queue_.end(), holds); found != queue_.end()) {
            std::rotate(front, found, std::next(found));
            ++front;
        }
    };
    for (const std::string& id : covers) {
        bring([&id](const Work& work) {
            const auto* game = std::get_if<library::Game>(&work);
            return game != nullptr && game->id == id;
        });
    }
    for (const std::string& id : wide) {
        bring([&id](const Work& work) {
            const auto* art = std::get_if<WideWork>(&work);
            return art != nullptr && art->game.id == id;
        });
    }
}

Stage ArtworkFetcher::stageOf(std::string_view gameId) const {
    const std::lock_guard lock{mutex_};
    if (downloading_ == gameId) {
        return Stage::Downloading;
    }
    const bool queued = std::ranges::any_of(queue_, [gameId](const Work& work) {
        const auto* game = std::get_if<library::Game>(&work);
        return game != nullptr && game->id == gameId;
    });
    return queued ? Stage::Queued : Stage::None;
}

std::vector<std::string> ArtworkFetcher::pendingGames() const {
    const std::lock_guard lock{mutex_};
    std::vector<std::string> ids;
    if (!downloading_.empty()) {
        ids.push_back(downloading_);
    }
    for (const Work& work : queue_) {
        if (const auto* game = std::get_if<library::Game>(&work)) {
            ids.push_back(game->id);
        }
    }
    return ids;
}

bool ArtworkFetcher::idle() const {
    const std::lock_guard lock{mutex_};
    return queue_.empty() && !busy_;
}

void ArtworkFetcher::run(const std::stop_token& stop) {
    while (!stop.stop_requested()) {
        Work item;
        {
            std::unique_lock lock{mutex_};
            busy_ = false;
            if (!wake_.wait(lock, stop, [this] {
                    return !queue_.empty();
                })) {
                return;
            }
            item = std::move(queue_.front());
            queue_.erase(queue_.begin());
            busy_ = true;
            if (const auto* game = std::get_if<library::Game>(&item)) {
                downloading_ = game->id;
            }
        }
        const Outcome outcome = std::visit(
            [this, &stop](const auto& work) {
                return fetch(work, stop);
            },
            item);
        if (outcome == Outcome::Stopped) {
            return;
        }
        if (outcome == Outcome::Missing) {
            recordMiss(item);
        }
        const std::lock_guard lock{mutex_};
        downloading_.clear();
        if (outcome == Outcome::Saved) {
            done_.push_back(arrived(item));
            continue;
        }
        if (const auto* game = std::get_if<library::Game>(&item)) {
            done_.push_back(Fetched{Fetched::Kind::Game, game->id, {}, {}, false});
        }
        if (outcome == Outcome::Unreachable) {
            // The network or the cache is down; the next request tries again.
            for (const Work& dropped : queue_) {
                if (const auto* game = std::get_if<library::Game>(&dropped)) {
                    done_.push_back(Fetched{Fetched::Kind::Game, game->id, {}, {}, false});
                }
            }
            queue_.clear();
        }
    }
}

Fetched ArtworkFetcher::arrived(const Work& work) const {
    if (const auto* game = std::get_if<library::Game>(&work)) {
        std::vector<library::Game> kept{*game};
        kept.front().artwork.clear();
        store_.apply(kept);
        return Fetched{Fetched::Kind::Game, game->id, kept.front().artwork};
    }
    if (const auto* runner = std::get_if<RunnerWork>(&work)) {
        return Fetched{Fetched::Kind::Runner, runner->option.id,
                       store_.runnerIconFor(runner->option.id)};
    }
    if (const auto* wide = std::get_if<WideWork>(&work)) {
        std::vector<library::Game> game{wide->game};
        store_.apply(game);
        return Fetched{Fetched::Kind::Wide, wide->game.id, game.front().artworkWide,
                       game.front().logo};
    }
    return Fetched{Fetched::Kind::Names, {}, {}};
}

void ArtworkFetcher::recordMiss(const Work& work) const {
    if (const auto* game = std::get_if<library::Game>(&work)) {
        store_.recordMiss(*game);
    }
}

ArtworkFetcher::Outcome ArtworkFetcher::fetch(const library::Game& game,
                                              const std::stop_token& stop) {
    using library::CoverFrom;
    const CoverFrom from = game.source.info().cover;
    if (from != CoverFrom::Added && from != CoverFrom::BoxArt && !game.artworkKey.empty()) {
        // Matched to a Steam app: its covers, whatever the game's own source.
        return fetchSteam(game, game.artworkKey, stop);
    }
    switch (from) {
    case CoverFrom::SteamApp:
        return fetchSteam(game, game.sourceId, stop);
    case CoverFrom::BoxArt:
        return fetchRom(game, stop);
    case CoverFrom::Address:
        return game.artworkUrl.empty() ? Outcome::Missing : keep(game, game.artworkUrl, stop);
    case CoverFrom::Gog:
        return fetchGog(game, stop);
    case CoverFrom::Added:
        return fetchOwn(game, stop);
    case CoverFrom::Host:
        break;
    }
    return Outcome::Missing;
}

void ArtworkFetcher::keepIcon(const library::Game& game) {
    if (!store_.wantsIcon(game)) {
        return;
    }
    const std::optional<std::string> png = gameIcon(game, sources_.iconThemes);
    if (!png) {
        return;
    }
    std::string error;
    if (!store_.saveIcon(game, *png, error)) {
        lucent::warn("artwork", "{}", error);
        return;
    }
    const std::lock_guard lock{mutex_};
    done_.push_back(Fetched{Fetched::Kind::Icon, game.id, store_.iconFor(game)});
}

ArtworkFetcher::Outcome ArtworkFetcher::fetchOwn(const library::Game& game,
                                                 const std::stop_token& stop) {
    keepIcon(game);
    if (!store_.wanted(game, keyed(), ArtworkStore::Clock::now())) {
        return Outcome::Settled;
    }
    if (!game.boxArt.empty()) {
        return fetchBoxPick(game, stop);
    }
    // Only the Steam app the game is known as: a title names other games too (Unmade, UNMADE).
    if (!game.artworkKey.empty()) {
        const Outcome steam = fetchSteam(game, game.artworkKey, stop);
        if (steam != Outcome::Missing) {
            return steam;
        }
    }
    return fetchBoxArt(game, stop);
}

ArtworkFetcher::Outcome ArtworkFetcher::fetchBoxPick(const library::Game& game,
                                                     const std::stop_token& stop) {
    using Kind = library::NamedArt::Kind;
    const std::optional<library::NamedArt> art = library::namedArt(game.boxArt);
    if (art && art->kind == Kind::Steam) {
        return fetchSteam(game, art->of, stop);
    }
    if (art && art->kind == Kind::SteamGridDb) {
        return fetchGridPick(game, stop);
    }
    // Any name a ROM folder of the system takes: n3ds, 3ds or nintendo3ds.
    const library::roms::RomSystem* system =
        art ? library::roms::systemForFolder(art->of) : nullptr;
    if (!art || system == nullptr) {
        lucent::warn("artwork", "{}: box art \"{}\" names no art " OPENSU_DISPLAY_NAME " knows",
                     game.title, game.boxArt);
        return Outcome::Missing;
    }
    return keepBoxArt(game, *system, art->title, stop);
}

ArtworkFetcher::Outcome ArtworkFetcher::fetchGridPick(const library::Game& game,
                                                      const std::stop_token& stop) {
    if (keyed()) {
        const SteamGridDbGame lookup = steamGridDbGameOf(game);
        SteamGridDb::Covers found = gridDb_->covers(stop, web_, lookup, CoverShape::Portrait);
        if (found.status == SteamGridDb::Covers::Status::Listed && found.covers.empty()) {
            found = gridDb_->covers(stop, web_, lookup, std::nullopt);
        }
        if (stop.stop_requested()) {
            return Outcome::Stopped;
        }
        if (found.status == SteamGridDb::Covers::Status::Unreachable) {
            lucent::warn("artwork", "{}", found.error);
            return Outcome::Unreachable;
        }
        if (!found.covers.empty()) {
            const Outcome kept = keep(game, found.covers.front().url, stop);
            if (kept != Outcome::Missing) {
                return kept;
            }
        }
        if (found.status == SteamGridDb::Covers::Status::Listed) {
            store_.recordMiss(game);
        }
    }
    library::Game titled = game;
    titled.boxArt.clear();
    titled.artworkKey.clear();
    if (!store_.wanted(titled, false, ArtworkStore::Clock::now())) {
        return Outcome::Settled;
    }
    const Outcome outcome = fetchBoxArt(titled, stop);
    if (outcome != Outcome::Missing) {
        return outcome;
    }
    store_.recordMiss(titled);
    return Outcome::Settled;
}

ArtworkFetcher::Outcome ArtworkFetcher::fetchBoxArt(const library::Game& game,
                                                    const std::stop_token& stop) {
    for (const std::string_view key : boxArtSystems) {
        const library::roms::RomSystem* system = library::roms::systemByKey(key);
        if (system == nullptr) {
            continue;
        }
        const std::vector<std::string>* names = index(*system, stop);
        if (stop.stop_requested()) {
            return Outcome::Stopped;
        }
        if (names == nullptr) {
            return Outcome::Unreachable;
        }
        std::optional<std::string> match = confidentMatch(game.title, *names);
        if (!match && !game.versionOf.empty()) {
            match = confidentMatch(game.versionOf, *names);
        }
        if (!match) {
            continue;
        }
        lucent::info("artwork", "{} takes box art {} of {}", game.id, *match, key);
        const Outcome outcome = keepBoxArt(game, *system, *match, stop);
        if (outcome != Outcome::Missing) {
            return outcome;
        }
    }
    return Outcome::Missing;
}

ArtworkFetcher::Outcome ArtworkFetcher::fetch(const RunnerWork& runner,
                                              const std::stop_token& /*stop*/) {
    {
        const std::lock_guard lock{mutex_};
        runnersRead_.insert(runner.option.id);
    }
    const std::optional<std::string> png =
        emulatorIcon(runner.option, sources_.iconThemes, sources_.applications);
    if (!png) {
        lucent::info("artwork", "no icon found for {}", runner.option.name);
        return Outcome::Settled;
    }
    std::string error;
    if (!store_.saveRunnerIcon(runner.option.id, *png, error)) {
        lucent::warn("artwork", "{}", error);
        return Outcome::Settled;
    }
    return Outcome::Saved;
}

ArtworkFetcher::Outcome ArtworkFetcher::fetch(const NamesWork& /*names*/,
                                              const std::stop_token& stop) {
    const net::Result<library::roms::NameMap> names =
        fetchArcadeNames(stop, web_, sources_.libretroDatabase, sources_.arcadeDats);
    if (names.stopped()) {
        return Outcome::Stopped;
    }
    std::string error = names.error();
    if (!names || !names_.save(*names, error)) {
        lucent::warn("artwork", "arcade names: {}", error);
        return Outcome::Unreachable;
    }
    lucent::info("artwork", "{} arcade names kept", names->size());
    return Outcome::Saved;
}

ArtworkFetcher::Outcome ArtworkFetcher::fetch(const WideWork& wide, const std::stop_token& stop) {
    const auto wants = [this, &wide](WidePicture picture) {
        return store_.wantsWide(wide.game, picture, keyed(), ArtworkStore::Clock::now());
    };
    if (!wants(WidePicture::Hero) && !wants(WidePicture::Logo)) {
        // Another copy of the game brought them, under the same name.
        return Outcome::Saved;
    }
    const net::Result<WideArtUrls> urls = storeWideArt(stop, web_, sources_, wide.game, wide.size);
    if (urls.stopped()) {
        return Outcome::Stopped;
    }
    if (!urls) {
        lucent::warn("artwork", "{}", urls.error());
        return Outcome::Unreachable;
    }
    Outcome outcome = Outcome::Settled;
    for (const WidePicture picture : {WidePicture::Hero, WidePicture::Logo}) {
        if (!wants(picture)) {
            continue;
        }
        const bool withKey = keyed();
        const Outcome kept = fetchWide(wide.game, picture, urls->of(picture), stop);
        if (kept == Outcome::Stopped || kept == Outcome::Unreachable) {
            return kept;
        }
        if (kept == Outcome::Saved) {
            outcome = Outcome::Saved;
        } else {
            store_.recordWideMiss(wide.game, picture, withKey);
        }
    }
    return outcome;
}

ArtworkFetcher::Outcome ArtworkFetcher::fetchWide(const library::Game& game, WidePicture picture,
                                                  const std::vector<std::string>& urls,
                                                  const std::stop_token& stop) {
    const Save save = [this, &game, picture](std::string_view bytes, std::string& error) {
        return store_.saveWide(game, picture, bytes, error);
    };
    for (const std::string& url : urls) {
        const Outcome kept = download(url, save, stop);
        if (kept != Outcome::Missing) {
            return kept;
        }
    }
    if (!keyed()) {
        return Outcome::Missing;
    }
    const SteamGridDb::Covers found = gridDb_->wide(stop, web_, steamGridDbGameOf(game), picture);
    if (stop.stop_requested()) {
        return Outcome::Stopped;
    }
    if (found.status == SteamGridDb::Covers::Status::Unreachable) {
        lucent::warn("artwork", "{}", found.error);
        return Outcome::Unreachable;
    }
    return found.covers.empty() ? Outcome::Missing : download(found.covers.front().url, save, stop);
}

ArtworkFetcher::Outcome ArtworkFetcher::fetchSteam(const library::Game& game,
                                                   const std::string& appId,
                                                   const std::stop_token& stop) {
    const std::string base = sources_.steam + "/" + appId + "/";
    // The library portrait, else the store header, which every app has.
    const Outcome portrait = keep(game, base + "library_600x900.jpg", stop);
    if (portrait != Outcome::Missing) {
        return portrait;
    }
    const Outcome header = keep(game, base + "header.jpg", stop);
    if (header != Outcome::Missing) {
        return header;
    }
    const net::Result<std::vector<std::string>> urls = steamArtUrls(stop, web_, sources_, appId);
    if (urls.stopped()) {
        return Outcome::Stopped;
    }
    if (!urls) {
        lucent::warn("artwork", "{}", urls.error());
        return Outcome::Unreachable;
    }
    for (const std::string& url : *urls) {
        const Outcome art = keep(game, url, stop);
        if (art != Outcome::Missing) {
            return art;
        }
    }
    return Outcome::Missing;
}

ArtworkFetcher::Outcome ArtworkFetcher::fetchGog(const library::Game& game,
                                                 const std::stop_token& stop) {
    if (game.sourceId.empty()) {
        return Outcome::Missing;
    }
    // gamesdb's portrait cover, else the library's own tile.
    const std::string url = sources_.gogdb + "/" + game.sourceId;
    const net::Result<std::string> release = web_.get(stop, url);
    if (release.stopped()) {
        return Outcome::Stopped;
    }
    if (release) {
        const std::string cover = gogImageUrl(
            *release,
            {.picture = "vertical_cover", .formatter = "_glx_vertical_cover", .extension = "jpg"});
        if (!cover.empty()) {
            const Outcome portrait = keep(game, cover, stop);
            if (portrait != Outcome::Missing) {
                return portrait;
            }
        }
    } else if (!net::isNotFound(release.error())) {
        lucent::warn("artwork", "{}: {}", url, release.error());
        return Outcome::Unreachable;
    }
    return game.artworkUrl.empty() ? Outcome::Missing
                                   : keep(game, game.artworkUrl + std::string{gogTileSuffix}, stop);
}

ArtworkFetcher::Outcome ArtworkFetcher::fetchRom(const library::Game& game,
                                                 const std::stop_token& stop) {
    const library::roms::RomSystem* system = library::roms::systemByKey(game.sourceId);
    if (system == nullptr || system->libretroName.empty()) {
        return Outcome::Missing;
    }
    const std::vector<std::string>* names = index(*system, stop);
    if (stop.stop_requested()) {
        return Outcome::Stopped;
    }
    if (names == nullptr) {
        return Outcome::Unreachable;
    }
    const std::optional<std::string> match = bestMatch(game.artworkKey, *names);
    if (!match) {
        return Outcome::Missing;
    }
    return keepBoxArt(game, *system, *match, stop);
}

ArtworkFetcher::Outcome ArtworkFetcher::keep(const library::Game& game, const std::string& url,
                                             const std::stop_token& stop) {
    return download(
        url,
        [this, &game](std::string_view bytes, std::string& error) {
            return store_.save(game, bytes, error);
        },
        stop);
}

ArtworkFetcher::Outcome ArtworkFetcher::download(const std::string& url, const Save& save,
                                                 const std::stop_token& stop) {
    const net::Result<std::string> bytes = web_.get(stop, url);
    if (bytes.stopped()) {
        return Outcome::Stopped;
    }
    if (!bytes) {
        if (net::isNotFound(bytes.error())) {
            return Outcome::Missing;
        }
        lucent::warn("artwork", "{}: {}", url, bytes.error());
        return Outcome::Unreachable;
    }
    std::string error;
    if (!save(*bytes, error)) {
        lucent::warn("artwork", "{}", error);
        return Outcome::Unreachable;
    }
    return Outcome::Saved;
}

ArtworkFetcher::Outcome ArtworkFetcher::keepBoxArt(const library::Game& game,
                                                   const library::roms::RomSystem& system,
                                                   std::string_view name,
                                                   const std::stop_token& stop) {
    const net::Result<std::string> bytes =
        boxArt(stop, web_, sources_.libretro, sources_.libretroMirror, system, name);
    if (bytes.stopped()) {
        return Outcome::Stopped;
    }
    if (!bytes) {
        if (net::isNotFound(bytes.error())) {
            return Outcome::Missing;
        }
        lucent::warn("artwork", "{}", bytes.error());
        return Outcome::Unreachable;
    }
    std::string error;
    if (!store_.save(game, *bytes, error)) {
        lucent::warn("artwork", "{}", error);
        return Outcome::Unreachable;
    }
    return Outcome::Saved;
}

const std::vector<std::string>* ArtworkFetcher::index(const library::roms::RomSystem& rom,
                                                      const std::stop_token& stop) {
    const std::string_view system = rom.key;
    if (const auto found = indexes_.find(system); found != indexes_.end()) {
        return &found->second;
    }
    net::Result<std::vector<std::string>> names =
        boxArtNames(stop, web_, store_, rom, sources_.libretro, sources_.libretroMirror);
    if (names.stopped()) {
        return nullptr;
    }
    if (!names) {
        lucent::warn("artwork", "{}", names.error());
        return nullptr;
    }
    return &indexes_.emplace(std::string{system}, *std::move(names)).first->second;
}

} // namespace opensu::artwork
