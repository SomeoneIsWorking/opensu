// steamgriddb_covers — SteamGridDB's covers on the shelf: the covers the player chose or that were
// fitted in place of a game's own (`artwork::CoverOverrides`), the fitting of covers whose shape
// is not that of the home style's tiles (`artwork::CoverFitter`), and "Choose artwork"
// (`CoverPickerController`), for games here and, through `lan::CoverDesk`, for the games a paired
// guest picks on this host. The game's own cover stays on disk throughout.
#pragma once

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "artwork/artwork_store.hpp"
#include "artwork/cover_fitter.hpp"
#include "artwork/cover_offers.hpp"
#include "artwork/cover_overrides.hpp"
#include "artwork/steamgriddb.hpp"
#include "audio/sdl_sound_player.hpp"
#include "cover_picker_controller.hpp"
#include "lan/cover_desk.hpp"
#include "library/game.hpp"
#include "library/shelf.hpp"
#include "library/titles.hpp"
#include "remote_cover_offers.hpp"
#include "ui/shell.hpp"

namespace opensu::app {

class SteamGridDbCovers {
  public:
    struct Places {
        /// The player's choices, kept with the data.
        std::filesystem::path chosen;
        /// Fitted covers and the picker's thumbnails, both cache.
        std::filesystem::path fitted;
        std::filesystem::path thumbs;
    };

    struct Hooks {
        /// Game `id` as its source has it, its own cover in `artwork`; null when it is gone.
        std::function<const library::Game*(const std::string& id)> original;
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// Starts connecting SteamGridDB, on Settings › Artwork where the sign-in shows.
        std::function<void()> connect;
        /// Game `id`'s tile shows another cover: pages showing the game read it again.
        std::function<void(const std::string& id)> shown;
        /// Opens Match a different game for game `id`.
        std::function<void(const std::string& id)> match;
        /// Opens a page in the browser to pick a picture (`CoverPickerController::Hooks`).
        decltype(CoverPickerController::Hooks::pickOnWeb) pickOnWeb;
        /// What a host's guests are shown changed: a cover was kept or fitted.
        std::function<void()> shared;
        /// Runs work on the LAN node off the loop, for a game on a paired openSU.
        RemoteCoverOffers::Ask askHost;
    };

    /// `store` says which games have no art and none coming.
    SteamGridDbCovers(ui::Shell& shell, audio::SdlSoundPlayer& sounds,
                      const artwork::SteamGridDb& source, const artwork::ArtworkStore& store,
                      const Places& places, Hooks hooks);

    /// A new catalog, or a home style of another tile shape: the covers are checked against its
    /// tiles.
    void catalogChanged(const std::vector<library::Game>& games);
    /// Puts each shelf item's shown cover in place of its own.
    void apply(std::vector<library::ShelfItem>& shelf) const;
    /// Game `id`'s own cover was saved as `file`: shows it, or what replaces it, and checks it.
    void coverArrived(const std::string& id, const std::filesystem::path& file);
    /// Game `id`'s source came back without a cover: one without any is fitted by title.
    void coverMissing(const std::string& id);
    /// Chosen covers as data a title's copies share.
    [[nodiscard]] library::KeptData keptData() const;
    /// `games` with the covers they show here, for the guests.
    [[nodiscard]] std::vector<library::Game> shown(std::vector<library::Game> games) const;
    /// Answers the guests' asks at `desk`. Main loop only.
    void serve(lan::CoverDesk& desk);
    /// Opens "Choose artwork" for game `id`.
    void choose(const std::string& id);
    [[nodiscard]] CoverPickerController& picker() noexcept {
        return picker_;
    }
    [[nodiscard]] const CoverPickerController& picker() const noexcept {
        return picker_;
    }
    /// The games with no art of their own whose cover is being fitted or queued.
    [[nodiscard]] std::vector<std::string> pendingGames() const {
        return fitter_.pendingGames();
    }
    /// Shows fitted covers and what the picker found, and which tiles wait for a fitted cover.
    /// Main loop only.
    void service();

  private:
    /// Shows game `id`'s cover as it stands.
    void show(const std::string& id);
    /// The shape of the home style's tiles.
    [[nodiscard]] artwork::CoverShape shape() const {
        return shell_.home().coverShape();
    }
    /// The cover shown for game `id` instead of its own; empty for none.
    [[nodiscard]] std::filesystem::path replaced(const std::string& id) const;

    ui::Shell& shell_;
    Hooks hooks_;
    artwork::CoverOverrides overrides_;
    artwork::CoverFitter fitter_;
    artwork::CoverOffers offers_;
    RemoteCoverOffers hosted_;
    /// What the guests are offered, apart from the player's own picker here.
    artwork::CoverOffers guestOffers_;
    /// The game the guests' listing is for, and that listing.
    std::string guestGame_;
    std::optional<artwork::CoverListing> guestListing_;
    /// The games the guests' picks under way are for, by what each is kept under.
    std::map<std::string, std::string> guestPicks_;
    CoverPickerController picker_;
    /// The games whose tiles wait for a fitted cover, as last shown.
    std::vector<std::string> pending_;
};

} // namespace opensu::app
