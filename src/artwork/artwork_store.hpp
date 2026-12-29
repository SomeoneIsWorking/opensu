// artwork_store — downloaded artwork on disk: where each game's file goes, which games still
// want one, the misses not to ask about again soon, and libretro's listings.
//
// Layout under the root: steam/<appid>.jpg, rom/<system>/<thumbnail name>.png,
// own/<id>-<title>.jpg; hero/ and logo/ hold the same names, but every game known as a Steam app
// under steam/<appid>; a `.missed` file beside any that the source does not have (`.unkeyed` when
// SteamGridDB, which needs the player's key, was not asked),
// libretro/<system>.txt for a listing, icons/<id>-<file>.png for an added game's own icon. switch/
// is library::roms::SwitchInfo's, a Switch game's own title and icon.
#pragma once

#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "library/shelf.hpp"
#include "wide_art.hpp"

namespace opensu::artwork {

class ArtworkStore {
  public:
    using Clock = std::filesystem::file_time_type::clock;

    /// A miss is asked about again after this long.
    static constexpr std::chrono::hours missLifetime{24 * 14};
    /// A libretro listing is read again after this long.
    static constexpr std::chrono::hours indexLifetime{24 * 30};

    explicit ArtworkStore(const std::filesystem::path& root);

    /// The file a game's downloaded art is kept in; empty for a game no source can supply.
    [[nodiscard]] std::filesystem::path pathFor(const library::Game& game) const;

    /// Gives every game without art of its own its downloaded file, when there is one.
    void apply(std::vector<library::Game>& games) const;
    /// The same for the games of a shelf, which holds copies made before a later download.
    void apply(std::vector<library::ShelfItem>& shelf) const;

    /// The file of the cover found by title that stands in for a SteamGridDB game's until the
    /// player's key can fetch that one; empty for any other game.
    [[nodiscard]] std::filesystem::path standInFor(const library::Game& game) const;

    /// Whether to ask a source for a game: it has no art or a stand-in's, a source could supply it
    /// (SteamGridDB only when `keyed`), and it was not missed within `missLifetime` of `now`.
    [[nodiscard]] bool wanted(const library::Game& game, bool keyed, Clock::time_point now) const;
    /// Whether `game` has no art and none is coming: no source can supply it, or its source missed
    /// within `missLifetime` of `now`. A game whose download is still to come is not coverless.
    [[nodiscard]] bool coverless(const library::Game& game, Clock::time_point now) const;

    /// The file a game's downloaded wide art or logo is kept in; empty for a game without a name to
    /// look one up by.
    [[nodiscard]] std::filesystem::path wideFor(const library::Game& game,
                                                WidePicture picture) const;
    /// Whether to look for `picture`: `game` has none, a store or, with its key (`keyed`),
    /// SteamGridDB could supply it, and those did not miss it within `missLifetime` of `now`.
    [[nodiscard]] bool wantsWide(const library::Game& game, WidePicture picture, bool keyed,
                                 Clock::time_point now) const;
    /// Keeps a downloaded wide picture. False with `error` on failure.
    bool saveWide(const library::Game& game, WidePicture picture, std::string_view bytes,
                  std::string& error) const;
    /// Notes that nothing asked has `picture`; `keyed` when SteamGridDB was asked too.
    void recordWideMiss(const library::Game& game, WidePicture picture, bool keyed) const;

    /// The file an added game's own icon is kept in; empty for any other game.
    [[nodiscard]] std::filesystem::path iconFor(const library::Game& game) const;
    /// Whether `game` has no cover and its own icon has not been read from its files yet.
    [[nodiscard]] bool wantsIcon(const library::Game& game) const;
    /// Keeps `game`'s own icon. False with `error` on failure.
    bool saveIcon(const library::Game& game, std::string_view png, std::string& error) const;

    /// The file the icon of emulator `emulatorId` is kept in.
    [[nodiscard]] std::filesystem::path runnerIconFor(std::string_view emulatorId) const;
    /// Keeps an emulator's icon. False with `error` on failure.
    bool saveRunnerIcon(std::string_view emulatorId, std::string_view png,
                        std::string& error) const;

    /// Keeps a downloaded image, replacing the file whole. False with `error` on failure.
    bool save(const library::Game& game, std::string_view bytes, std::string& error) const;
    /// Notes that the source has nothing for the game.
    void recordMiss(const library::Game& game) const;

    /// A system's libretro listing however old, or nothing.
    [[nodiscard]] std::optional<std::vector<std::string>> keptIndex(std::string_view system) const;
    /// A system's libretro listing read within `indexLifetime` of `now`, or nothing.
    [[nodiscard]] std::optional<std::vector<std::string>> index(std::string_view system,
                                                                Clock::time_point now) const;
    void saveIndex(std::string_view system, const std::vector<std::string>& names) const;

  private:
    [[nodiscard]] std::filesystem::path indexFile(std::string_view system) const;
    /// Gives a game its downloaded files in place of what it has none of.
    void giveStored(library::Game& game) const;

    std::filesystem::path root_;
};

} // namespace opensu::artwork
