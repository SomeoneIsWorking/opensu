// artwork_fetcher — downloads missing artwork in the background: a Steam game's library
// portrait from Steam's CDN, else the hashed art `GetItems` names, a GOG game's portrait cover from
// gamesdb (else its library tile), a ROM's box art from libretro-thumbnails and an Epic game's key
// image from its own URL. A game the player added takes the Steam app it matches, by its id or its
// exact title, then the box art `confidentMatch` is sure of, and reads its own icon from its files
// meanwhile. While a home style shows wide art, each game's hero and logo follow the covers, from
// its store (`storeWideArt`), else SteamGridDB with the player's key. Each file is kept in the
// store and handed back for the shell to use.
#pragma once

#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <variant>
#include <vector>

#include "arcade_dat.hpp"
#include "arcade_names.hpp"
#include "artwork_store.hpp"
#include "config/config.hpp"
#include "library/game.hpp"
#include "library/game_identify.hpp"
#include "library/steam_items.hpp"
#include "library/steam_store_search.hpp"
#include "libretro_index.hpp"
#include "net/web_client.hpp"
#include "rom_systems.hpp"
#include "steamgriddb.hpp"
#include "wide_art.hpp"

namespace opensu::artwork {

/// Where artwork is downloaded from; tests point these at a local server.
struct RemoteSources {
    std::string libretro{"https://thumbnails.libretro.com"};
    std::string steam{"https://cdn.cloudflare.steamstatic.com/steam/apps"};
    std::string gogdb{"https://gamesdb.gog.com/platforms/gog/external_releases"};
    std::string libretroDatabase{libretroDatabaseUrl};
    std::vector<DatPin> arcadeDats{arcadeDatPins.begin(), arcadeDatPins.end()};
    /// Steam's store (storesearch, appdetails).
    std::string steamStore{library::identify::steamStore};
    /// `GetItems` and the host of the art it names.
    std::string steamItems{library::steam_items::itemsApi};
    /// `GetTagList`, the store tags' names.
    std::string steamTagList{library::steam_items::tagListApi};
    std::string steamAssets{library::steam_items::assetHost};
    /// Whether a search of Steam's store finds adult-only games.
    library::AdultGames adultGames{library::AdultGames::Shown};
    /// Where a `.desktop` entry's icon name is looked up.
    std::vector<std::filesystem::path> iconThemes{};
    /// Where the installed programs' `.desktop` entries are.
    std::vector<std::filesystem::path> applications{};

    /// The real sources, but for the stand-ins `config` names.
    [[nodiscard]] static RemoteSources of(const config::Config& config);
    /// Where a name is searched in Steam's store.
    [[nodiscard]] library::identify::StorePlaces storePlaces() const {
        return {.store = steamStore, .items = steamItems, .adult = adultGames};
    }
    /// Where libretro's box art comes from when `libretro` fails.
    LibretroMirror libretroMirror{};
};

/// The hashed art of Steam app `appId`, portrait before header; empty when it has none.
[[nodiscard]] net::Result<std::vector<std::string>> steamArtUrls(const std::stop_token& stop,
                                                                 const net::WebClient& web,
                                                                 const RemoteSources& sources,
                                                                 const std::string& appId);

/// A game's art or the arcade names, now on disk.
struct Fetched {
    /// Runner: an emulator's icon, kept for every game it runs.
    /// Wide: a game's hero in `artwork` and its logo in `logo`, whichever it has.
    enum class Kind : std::uint8_t { Game, Names, Icon, Runner, Wide };

    Kind kind;
    /// The game's id, or a runner's emulator id; empty for the names, whose games are titled
    /// again by the next catalog read.
    std::string id;
    /// The cover, or the game's own icon.
    std::filesystem::path artwork;
    std::filesystem::path logo{};
    /// False for a game whose art will not arrive this round: its source has none (a confirmed
    /// miss), or the round ended because the network was down. `artwork` is empty then.
    bool saved{true};
};

/// Where a game's wanted artwork is in the fetcher.
enum class Stage : std::uint8_t {
    /// Not queued: on disk already, a confirmed miss, or not asked for.
    None,
    Queued,
    Downloading,
};

class ArtworkFetcher {
  public:
    /// `names` is where the arcade listing is kept; a disabled one is never fetched for. `gridDb`
    /// is asked for the wide art no store has; null for none.
    ArtworkFetcher(const ArtworkStore& store, const RemoteSources& sources,
                   library::roms::NameDb names = {}, const SteamGridDb* gridDb = nullptr);
    ~ArtworkFetcher();
    ArtworkFetcher(const ArtworkFetcher&) = delete;
    ArtworkFetcher& operator=(const ArtworkFetcher&) = delete;

    /// Replaces the queue with the games the store still wants, their wide art last. A source that
    /// cannot be reached ends the round; the next request starts another.
    void request(const std::vector<library::Game>& games, WideArt wide = WideArt::None);

    /// Moves the queued covers of games `covers`, then the wide art of games `wide`, to the front,
    /// in the order given.
    void prioritize(const std::vector<std::string>& covers,
                    const std::vector<std::string>& wide = {});

    /// The artwork downloaded since the last call, and the games whose art settled as not coming.
    [[nodiscard]] std::vector<Fetched> take();

    /// Where a game's artwork is.
    [[nodiscard]] Stage stageOf(std::string_view gameId) const;

    /// Every game queued or downloading.
    [[nodiscard]] std::vector<std::string> pendingGames() const;

    /// Whether nothing is queued or downloading.
    [[nodiscard]] bool idle() const;

  private:
    /// How one download ended; Stopped when the worker's stop ended it, keeping nothing.
    /// Settled: there was only an icon to read.
    enum class Outcome : std::uint8_t { Saved, Missing, Unreachable, Stopped, Settled };

    /// The arcade name listings, as queued work.
    struct NamesWork {};
    /// An installed emulator's icon.
    struct RunnerWork {
        library::EmulatorOption option;
    };
    /// A game's wide art and logo.
    struct WideWork {
        library::Game game;
        WideArt size{WideArt::Standard};
    };
    using Work = std::variant<library::Game, NamesWork, RunnerWork, WideWork>;

    void run(const std::stop_token& stop);
    Outcome fetch(const library::Game& game, const std::stop_token& stop);
    Outcome fetch(const NamesWork& names, const std::stop_token& stop);
    Outcome fetch(const RunnerWork& runner, const std::stop_token& stop);
    Outcome fetch(const WideWork& wide, const std::stop_token& stop);
    /// `picture` from the first of `urls` that has it, else SteamGridDB's best.
    Outcome fetchWide(const library::Game& game, WidePicture picture,
                      const std::vector<std::string>& urls, const std::stop_token& stop);
    [[nodiscard]] bool keyed() const;
    /// The finished download of `work`, for the shell.
    [[nodiscard]] Fetched arrived(const Work& work) const;
    void recordMiss(const Work& work) const;
    Outcome fetchSteam(const library::Game& game, const std::string& appId,
                       const std::stop_token& stop);
    Outcome fetchGog(const library::Game& game, const std::stop_token& stop);
    Outcome fetchRom(const library::Game& game, const std::stop_token& stop);
    Outcome fetchOwn(const library::Game& game, const std::stop_token& stop);
    /// The art the game's shortcut names or the player picked.
    Outcome fetchBoxPick(const library::Game& game, const std::stop_token& stop);
    /// A SteamGridDB game's cover with the player's key; without it, box art of the title.
    Outcome fetchGridPick(const library::Game& game, const std::stop_token& stop);
    /// The box art of the game's title on whichever system `confidentMatch` finds it.
    Outcome fetchBoxArt(const library::Game& game, const std::stop_token& stop);
    /// Reads the game's own icon from its files and hands it over.
    void keepIcon(const library::Game& game);
    /// Box art `name` of `system`, from libretro-thumbnails or its GitHub mirror.
    Outcome keepBoxArt(const library::Game& game, const library::roms::RomSystem& system,
                       std::string_view name, const std::stop_token& stop);
    Outcome keep(const library::Game& game, const std::string& url, const std::stop_token& stop);
    /// Hands what `url` holds to `save`, which says in its argument why it could not keep it.
    using Save = std::function<bool(std::string_view bytes, std::string& error)>;
    Outcome download(const std::string& url, const Save& save, const std::stop_token& stop);
    /// A system's libretro listing from the store or the server; null when unreachable or stopped.
    const std::vector<std::string>* index(const library::roms::RomSystem& system,
                                          const std::stop_token& stop);

    const ArtworkStore& store_;
    RemoteSources sources_;
    net::WebClient web_;
    library::roms::NameDb names_;
    const SteamGridDb* gridDb_;
    /// The worker's listings, read once per run. Worker only.
    std::map<std::string, std::vector<std::string>, std::less<>> indexes_;

    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    std::vector<Work> queue_;
    std::vector<Fetched> done_;
    /// The emulators whose icon was looked for this run, found or not.
    std::set<std::string, std::less<>> runnersRead_;
    bool busy_{false};
    /// The game being downloaded, or empty.
    std::string downloading_;
    /// Last, so the worker stops before anything it reads is destroyed.
    std::jthread worker_;
};

} // namespace opensu::artwork
