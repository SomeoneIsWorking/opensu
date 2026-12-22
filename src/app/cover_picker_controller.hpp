// cover_picker_controller — "Choose artwork" from the details page: lists the cover the game shows
// now, its own when another replaces it, and SteamGridDB's covers as `artwork::CoverOffers` finds
// them, or its host finds them for a game on a paired openSU; A keeps the chosen one as the
// game's choice, Y opens Settings › Artwork while SteamGridDB is not connected here, X opens Match
// a different game for a game that can be matched, B closes. Search the web opens openSU's browser
// on an image search for the game, and the picture picked there is kept the same way.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "artwork/cover_offers.hpp"
#include "artwork/cover_overrides.hpp"
#include "audio/sdl_sound_player.hpp"
#include "library/game.hpp"
#include "ui/screen_images.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

class CoverPickerController {
  public:
    struct Hooks {
        /// Game `id`'s cover changed: the shelf shows it again.
        std::function<void(const std::string& id)> changed;
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// Starts connecting SteamGridDB, on Settings › Artwork where the sign-in shows.
        std::function<void()> connect;
        /// Opens Match a different game for game `id`, one the player added.
        std::function<void(const std::string& id)> match;
        /// Opens `url` in the browser to pick a picture, whose address goes to `picked`; false with
        /// `failure` when it cannot open. Empty where there is no browser.
        std::function<bool(const std::string& url, std::function<void(const std::string&)> picked,
                           std::string& failure)>
            pickOnWeb;
    };

    /// The image search Search the web opens, the words to search appended.
    static constexpr std::string_view imageSearch = "https://www.google.com/search?tbm=isch&q=";

    /// What the picker offers and keeps.
    struct Sources {
        artwork::CoverSource& offers;
        /// For a game on a paired openSU, whose host lists and keeps its covers.
        artwork::CoverSource& hosted;
        const artwork::CoverOverrides& overrides;
    };

    /// One cover offered.
    struct Pick {
        /// Under the picture: "Now", "Own" or the picture's size.
        std::string label;
        /// The image, or empty while it downloads.
        std::filesystem::path file;

        bool operator==(const Pick&) const = default;
    };

    /// The picker goes on `navigator`'s stack under `chrome`, its pictures among `images`.
    CoverPickerController(gpu2d::ui::Navigator& navigator, const ui::Chrome& chrome,
                          ui::ScreenImages& images, audio::SdlSoundPlayer& sounds, Sources sources,
                          Hooks hooks)
        : navigator_{navigator}, chrome_{chrome}, images_{images}, sounds_{sounds},
          own_{sources.offers}, hosted_{sources.hosted}, offers_{&own_},
          overrides_{sources.overrides}, hooks_{std::move(hooks)} {
    }

    /// Opens for `game` as its source has it, its own cover in `artwork`.
    void open(const library::Game& game);
    /// Closes the picker with iiSU's Close sound.
    void close();
    [[nodiscard]] bool isOpen() const;
    /// Shows what SteamGridDB listed and ends choices. Main loop only.
    void service();

    // What the screen asks.
    [[nodiscard]] const std::string& title() const noexcept {
        return title_;
    }
    /// What the picker is doing or found, as a line.
    [[nodiscard]] std::string status() const;
    [[nodiscard]] const std::vector<Pick>& picks() const noexcept {
        return picks_;
    }
    /// Whether SteamGridDB needs connecting here before it lists covers, which Y starts.
    [[nodiscard]] bool disconnected() const;
    /// Keeps pick `index` as the game's cover; the one shown now just closes the picker.
    void choose(std::size_t index);
    /// Closes the picker and starts connecting SteamGridDB, while it is disconnected.
    void connect();
    /// Whether the game can be matched to another (one the player added), which X starts.
    [[nodiscard]] bool matchable() const noexcept {
        return matchable_;
    }
    /// Closes the picker and opens Match a different game.
    void match();
    /// Whether a picture can be picked on the web.
    [[nodiscard]] bool searchesWeb() const noexcept {
        return static_cast<bool>(hooks_.pickOnWeb);
    }
    /// Opens the browser to pick a picture: on `page`, or on an image search for the game's cover
    /// when it is empty.
    void searchWeb(const std::string& page);

  private:
    /// What a pick stands for: the cover shown now, the game's own, or offer `index`.
    struct Entry {
        enum class Kind : std::uint8_t { Now, Own, Offer } kind{Kind::Now};
        std::size_t offer{0};
    };

    /// The picker on the stack, or null.
    [[nodiscard]] const gpu2d::ui::Screen* picker() const;
    /// Reads the picks again from what is shown and listed.
    void show();
    /// Keeps the picture at `url`, picked on the web for the game kept under `keptId`.
    void webPicked(const std::string& keptId, const std::string& url);

    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
    audio::SdlSoundPlayer& sounds_;
    artwork::CoverSource& own_;
    artwork::CoverSource& hosted_;
    /// Which of the two serves the game open now.
    artwork::CoverSource* offers_;
    const artwork::CoverOverrides& overrides_;
    Hooks hooks_;
    std::string gameId_;
    /// What the game's choice is kept under.
    std::string keptId_;
    std::string title_;
    /// The game's name, which Search the web searches for.
    std::string name_;
    std::filesystem::path ownCover_;
    /// The host of the game open now; empty for one here.
    std::string host_;
    std::optional<artwork::CoverListing> listing_;
    std::vector<Pick> picks_;
    std::vector<Entry> entries_;
    bool saving_{false};
    bool matchable_{false};
};

} // namespace opensu::app
