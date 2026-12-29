#include "artwork_store.hpp"

#include <fstream>
#include <system_error>
#include <utility>

#include "fileio/atomic_write.hpp"
#include "library/named_art.hpp"
#include "library/titles.hpp"
#include "libretro_index.hpp"
#include "lucent/log.h"
#include "rom_systems.hpp"

namespace opensu::artwork {
namespace {

namespace fs = std::filesystem;

fs::path missMarker(const fs::path& file, bool keyed = true) {
    fs::path marker = file;
    marker += keyed ? ".missed" : ".unkeyed";
    return marker;
}

bool fresh(const fs::path& file, ArtworkStore::Clock::time_point now, std::chrono::hours lifetime) {
    std::error_code ec;
    const fs::file_time_type written = fs::last_write_time(file, ec);
    return !ec && now - written < lifetime;
}

bool isFile(const fs::path& file) {
    std::error_code ec;
    return fs::is_regular_file(file, ec);
}

bool wantedAt(const fs::path& file, ArtworkStore::Clock::time_point now) {
    return !file.empty() && !isFile(file) &&
           !fresh(missMarker(file), now, ArtworkStore::missLifetime);
}

bool saveAt(const fs::path& file, const std::string& owner, std::string_view bytes,
            std::string& error) {
    if (file.empty()) {
        error = owner + " has no artwork source";
        return false;
    }
    return fileio::writeWhole(file, bytes, error);
}

void recordMissAt(const fs::path& file, bool keyed = true) {
    std::string error;
    if (!file.empty() && !fileio::writeWhole(missMarker(file, keyed), {}, error)) {
        lucent::warn("artwork", "{}", error);
    }
}

/// The file name of the cover found by an added game's title.
std::string titledCover(const library::Game& game) {
    return game.sourceId + "-" + library::titleKey(game.title) + ".jpg";
}

/// Whether the art of `game` is a SteamGridDB game's, which takes the player's key.
bool gridNamed(const library::Game& game) {
    const auto art = library::namedArt(game.boxArt);
    return art && art->kind == library::NamedArt::Kind::SteamGridDb;
}

/// The catalog id of the emulator that runs `game` by default, here or on the openSU it is
/// listed from; empty for none, the built-in runner, or another way than that one.
std::string runnerIdOf(const library::Game& game) {
    if (game.source == library::Source::Remote) {
        const library::RemoteVersion& there = game.remote;
        const bool byDefault = there.option.empty() || there.option == there.runner;
        return there.runnerBuiltIn || !byDefault ? std::string{} : there.runnerId;
    }
    const library::EmulatorOption* runs = library::runningEmulator(game);
    return runs == nullptr || runs->builtIn ? std::string{} : runs->id;
}

} // namespace

ArtworkStore::ArtworkStore(const fs::path& root) : root_{root} {
}

fs::path ArtworkStore::pathFor(const library::Game& game) const {
    if (game.source != library::Source::Rom && !game.artworkKey.empty() && game.boxArt.empty()) {
        // The Steam app it is matched to, so another match is another file.
        return game.sourceId.empty() ? fs::path{}
                                     : root_ / library::key(game.source) /
                                           (game.sourceId + "-" + game.artworkKey + ".jpg");
    }
    const fs::path folder = root_ / library::key(game.source);
    switch (game.source.info().cover) {
    case library::CoverFrom::SteamApp:
    case library::CoverFrom::Gog:
        return game.sourceId.empty() ? fs::path{} : folder / (game.sourceId + ".jpg");
    case library::CoverFrom::BoxArt: {
        const library::roms::RomSystem* system = library::roms::systemByKey(game.sourceId);
        if (system == nullptr || system->libretroName.empty() || game.artworkKey.empty()) {
            return {};
        }
        return root_ / "rom" / game.sourceId / (thumbnailName(game.artworkKey) + ".png");
    }
    case library::CoverFrom::Address:
        return game.sourceId.empty() || game.artworkUrl.empty() ? fs::path{}
                                                                : folder / (game.sourceId + ".jpg");
    case library::CoverFrom::Added:
        if (game.sourceId.empty()) {
            return {};
        }
        // Another pick or title is another file, and another look.
        return folder / (game.boxArt.empty()
                             ? titledCover(game)
                             : game.sourceId + "-" + thumbnailName(game.boxArt) + ".png");
    case library::CoverFrom::Host:
        // Its host's cover comes with the listing.
        break;
    }
    return {};
}

fs::path ArtworkStore::standInFor(const library::Game& game) const {
    return gridNamed(game) && !game.sourceId.empty()
               ? root_ / library::key(game.source) / titledCover(game)
               : fs::path{};
}

fs::path ArtworkStore::wideFor(const library::Game& game, WidePicture picture) const {
    const bool hero = picture == WidePicture::Hero;
    const auto place = [this, hero](std::string_view source, const std::string& name) {
        return root_ / (hero ? "hero" : "logo") / source / (name + (hero ? ".jpg" : ".png"));
    };
    if (const std::optional<std::uint32_t> app = wideArtApp(game)) {
        return place("steam", std::to_string(*app));
    }
    const std::string source = library::key(game.source);
    switch (game.source.info().cover) {
    case library::CoverFrom::BoxArt:
        return game.artworkKey.empty()
                   ? fs::path{}
                   : place(source + "/" + game.sourceId, thumbnailName(game.artworkKey));
    case library::CoverFrom::Added:
        return place(source, game.sourceId + "-" + library::titleKey(game.title) +
                                 (gridNamed(game) ? "-" + thumbnailName(game.boxArt) : ""));
    case library::CoverFrom::Host:
        // The same title on two openSUs is one look-up.
        return place(source, library::titleKey(game.title));
    case library::CoverFrom::SteamApp:
    case library::CoverFrom::Address:
    case library::CoverFrom::Gog:
        break;
    }
    return game.sourceId.empty() ? fs::path{} : place(source, game.sourceId);
}

bool ArtworkStore::wantsWide(const library::Game& game, WidePicture picture, bool keyed,
                             Clock::time_point now) const {
    const fs::path& own = picture == WidePicture::Hero ? game.artworkWide : game.logo;
    if (!own.empty() || (!keyed && !storeHasWideArt(game))) {
        return false;
    }
    const fs::path file = wideFor(game, picture);
    return wantedAt(file, now) && (keyed || !fresh(missMarker(file, false), now, missLifetime));
}

bool ArtworkStore::saveWide(const library::Game& game, WidePicture picture, std::string_view bytes,
                            std::string& error) const {
    return saveAt(wideFor(game, picture), game.title, bytes, error);
}

void ArtworkStore::recordWideMiss(const library::Game& game, WidePicture picture,
                                  bool keyed) const {
    recordMissAt(wideFor(game, picture), keyed);
}

void ArtworkStore::apply(std::vector<library::ShelfItem>& shelf) const {
    for (library::ShelfItem& item : shelf) {
        if (auto* game = std::get_if<library::Game>(&item)) {
            giveStored(*game);
        }
    }
}

void ArtworkStore::apply(std::vector<library::Game>& games) const {
    for (library::Game& game : games) {
        giveStored(game);
    }
}

fs::path ArtworkStore::iconFor(const library::Game& game) const {
    if (game.source != library::Source::Own || game.sourceId.empty()) {
        return {};
    }
    return root_ / "icons" /
           (game.sourceId + "-" + library::titleKey(game.file.stem().string()) + ".png");
}

bool ArtworkStore::wantsIcon(const library::Game& game) const {
    const fs::path file = iconFor(game);
    return game.artwork.empty() && !file.empty() && !isFile(file);
}

bool ArtworkStore::saveIcon(const library::Game& game, std::string_view png,
                            std::string& error) const {
    return saveAt(iconFor(game), game.title, png, error);
}

fs::path ArtworkStore::runnerIconFor(std::string_view emulatorId) const {
    return root_ / "runners" / (std::string{emulatorId} + ".png");
}

bool ArtworkStore::saveRunnerIcon(std::string_view emulatorId, std::string_view png,
                                  std::string& error) const {
    return saveAt(runnerIconFor(emulatorId), std::string{emulatorId}, png, error);
}

void ArtworkStore::giveStored(library::Game& game) const {
    if (const fs::path icon = iconFor(game); !icon.empty() && isFile(icon)) {
        game.icon = icon;
    }
    if (const std::string runner = runnerIdOf(game); !runner.empty()) {
        if (const fs::path icon = runnerIconFor(runner); isFile(icon)) {
            game.runnerIcon = icon;
        }
    }
    if (game.artworkWide.empty()) {
        if (fs::path hero = wideFor(game, WidePicture::Hero); !hero.empty() && isFile(hero)) {
            game.artworkWide = std::move(hero);
        }
    }
    if (game.logo.empty()) {
        if (fs::path logo = wideFor(game, WidePicture::Logo); !logo.empty() && isFile(logo)) {
            game.logo = std::move(logo);
        }
    }
    if (!game.artwork.empty()) {
        return;
    }
    const fs::path file = pathFor(game);
    if (!file.empty() && isFile(file)) {
        game.artwork = file;
    } else if (fs::path standIn = standInFor(game); !standIn.empty() && isFile(standIn)) {
        game.artwork = std::move(standIn);
    }
}

bool ArtworkStore::wanted(const library::Game& game, bool keyed, Clock::time_point now) const {
    const fs::path standIn = standInFor(game);
    if (standIn.empty()) {
        return game.artwork.empty() && wantedAt(pathFor(game), now);
    }
    const bool named = keyed && wantedAt(pathFor(game), now);
    return game.artwork.empty() ? named || wantedAt(standIn, now)
                                : named && game.artwork == standIn;
}

bool ArtworkStore::coverless(const library::Game& game, Clock::time_point now) const {
    const fs::path file = pathFor(game);
    return game.artwork.empty() && !isFile(file) && !wantedAt(file, now);
}

bool ArtworkStore::save(const library::Game& game, std::string_view bytes,
                        std::string& error) const {
    return saveAt(pathFor(game), game.title, bytes, error);
}

void ArtworkStore::recordMiss(const library::Game& game) const {
    recordMissAt(pathFor(game));
}

std::optional<std::vector<std::string>> ArtworkStore::index(std::string_view system,
                                                            Clock::time_point now) const {
    if (!fresh(indexFile(system), now, indexLifetime)) {
        return std::nullopt;
    }
    return keptIndex(system);
}

fs::path ArtworkStore::indexFile(std::string_view system) const {
    return root_ / "libretro" / (std::string{system} + ".txt");
}

std::optional<std::vector<std::string>> ArtworkStore::keptIndex(std::string_view system) const {
    std::ifstream in{indexFile(system)};
    if (!in) {
        return std::nullopt;
    }
    std::vector<std::string> names;
    for (std::string line; std::getline(in, line);) {
        if (!line.empty()) {
            names.push_back(line);
        }
    }
    return names;
}

void ArtworkStore::saveIndex(std::string_view system, const std::vector<std::string>& names) const {
    std::string text;
    for (const std::string& name : names) {
        text += name;
        text += '\n';
    }
    std::string error;
    if (!fileio::writeWhole(indexFile(system), text, error)) {
        lucent::warn("artwork", "{}", error);
    }
}

} // namespace opensu::artwork
