// cover_overrides — the covers shown in place of a game's own: one the player chose in "Choose
// artwork", kept under the data dir as `chosen/<id>`, or a SteamGridDB cover of the tile's shape
// fitted for a cover of another shape, kept under the cache as `fitted/<id>` (a square one; another
// shape's under a name of its own) with the SteamGridDB lookup it was found by (`<file>.for`,
// `lookupKey`). A fitted cover is shown only on tiles of its shape. The game's own file stays where
// its source put it. A choice of the game's own art is kept too (`chosen/<id>.own`), so no fitted
// cover replaces it. `<id>` is the game id percent-encoded.
#pragma once

#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

#include "artwork_store.hpp"
#include "library/game.hpp"
#include "library/shelf.hpp"
#include "steamgriddb.hpp"

namespace opensu::artwork {

class CoverOverrides {
  public:
    /// `chosenDir` survives a cleared cache; `fittedDir` is cache.
    CoverOverrides(std::filesystem::path chosenDir, std::filesystem::path fittedDir);

    /// The cover shown for game `id` on tiles of `shape` instead of its own: the one chosen under
    /// `kept`, `id` when empty, else the one fitted for `shape` unless its own was chosen. Empty
    /// when it shows its own.
    [[nodiscard]] std::filesystem::path shown(std::string_view id, CoverShape shape,
                                              std::string_view kept = {}) const;
    /// The same for `game` as its source has it; one with no cover of its own shows one fitted for
    /// another shape rather than none.
    [[nodiscard]] std::filesystem::path shown(const library::Game& game, CoverShape shape) const;
    /// Whether the player chose the game's own cover.
    [[nodiscard]] bool keptOwn(std::string_view id) const;
    /// Whether a fitted cover of `shape` should be looked for: nothing was chosen, none is kept,
    /// and none was missed within `ArtworkStore::missLifetime` of `now`.
    [[nodiscard]] bool wantsFit(std::string_view id, CoverShape shape,
                                ArtworkStore::Clock::time_point now,
                                std::string_view kept = {}) const;

    /// Puts each game's cover for tiles of `shape` in place of its own.
    void apply(std::vector<library::ShelfItem>& shelf, CoverShape shape) const;

    /// Whether a choice is kept under `id`.
    [[nodiscard]] bool holdsChoice(std::string_view id) const;
    /// Keeps the choice under `from` under `to` as well.
    void copyChoice(std::string_view from, std::string_view to) const;

    /// Keeps `bytes` as the player's choice for `id`.
    [[nodiscard]] bool choose(std::string_view id, std::string_view bytes,
                              std::string& error) const;
    /// Keeps the player's choice of the game's own cover.
    [[nodiscard]] bool chooseOwn(std::string_view id, std::string& error) const;
    /// Keeps `bytes` as the fitted cover of `id` for `shape`, found by `lookup`.
    [[nodiscard]] bool fit(std::string_view id, CoverShape shape, std::string_view bytes,
                           std::string_view lookup, std::string& error) const;
    /// Notes that SteamGridDB has no cover of `shape` for `id` by `lookup`.
    void recordFitMiss(std::string_view id, CoverShape shape, std::string_view lookup) const;
    /// Forgets the fitted cover or miss of `id` for `shape` unless it was found by `lookup`: the
    /// game is now looked up as another (a Steam app matched, a new title).
    void forgetOtherFit(std::string_view id, CoverShape shape, std::string_view lookup) const;

  private:
    [[nodiscard]] std::filesystem::path chosenPath(std::string_view id) const;
    [[nodiscard]] std::filesystem::path ownMarker(std::string_view id) const;
    [[nodiscard]] std::filesystem::path fittedPath(std::string_view id, CoverShape shape) const;
    /// Keeps `lookup` as what the fit or miss at `fitted` was found by.
    [[nodiscard]] static bool keepLookup(const std::filesystem::path& fitted,
                                         std::string_view lookup, std::string& error);

    std::filesystem::path chosenDir_;
    std::filesystem::path fittedDir_;
};

} // namespace opensu::artwork
