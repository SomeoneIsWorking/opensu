// download_wait — the card Play opens on a game whose files, or the Wine it needs, still download:
// what comes down now with its bar and figures, Wine before the game, then Play once both are
// there, or why it failed with Try again. Back hides it and the download goes on.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "downloads_board.hpp"
#include "library/game.hpp"
#include "ui/progress_screen.hpp"

namespace opensu::app {

class DownloadWait {
  public:
    static constexpr std::string_view cardId = "download-wait";

    struct Hooks {
        /// The library's game `id` as it is now.
        std::function<std::optional<library::Game>(const std::string& id)> find;
        /// Whether no Wine is here for the Windows game `game`.
        std::function<bool(const library::Game& game)> lacksWine;
        std::function<void(const library::Game& game)> play;
        /// Asks for the download that failed again: `game`'s install, or the Wine it lacks.
        std::function<void(const library::Game& game)> again;
        /// Ends `game`'s install and the Wine download it waits for.
        std::function<void(const library::Game& game)> cancel;
    };

    /// The card goes on `navigator`; `board` lists the downloads.
    DownloadWait(gpu2d::ui::Navigator& navigator, const DownloadsBoard& board,
                 audio::SdlSoundPlayer& sounds, Hooks hooks)
        : navigator_{navigator}, board_{board}, sounds_{sounds}, hooks_{std::move(hooks)} {
    }

    /// Whether something `game` needs to start is on its way.
    [[nodiscard]] bool waitsFor(const library::Game& game) const;
    /// Puts the card up for `game`.
    void open(const library::Game& game);
    [[nodiscard]] bool isOpen() const;
    /// What the card says of the game it was opened for.
    [[nodiscard]] ui::ProgressCard card() const;
    /// Takes the card down once its download was cancelled elsewhere. Main loop only.
    void service();

  private:
    /// The download `game_` waits for now, or that ended without it; null when nothing is left.
    [[nodiscard]] const DownloadRow* row() const;
    [[nodiscard]] const DownloadRow* wineRow() const;
    /// Whether `game`, installed, cannot start for want of a Wine.
    [[nodiscard]] bool lacksWine(const library::Game& game) const;
    [[nodiscard]] bool ready() const;
    void close();

    gpu2d::ui::Navigator& navigator_;
    const DownloadsBoard& board_;
    audio::SdlSoundPlayer& sounds_;
    Hooks hooks_;
    library::Game game_;
};

} // namespace opensu::app
