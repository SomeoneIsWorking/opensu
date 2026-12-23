// install_games_controller — a paired device's Install games page: the store games it could install
// and has not (`lan::RemoteInstalls`), by name, narrowed by the text typed, each with its cover and
// how its install stands. A game picked is asked about and installed there (`InstallElsewhere`).
// The list is long and its covers are the other device's, so rows are added as the page is
// scrolled and a cover is fetched once it is on screen. Main loop only.
#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "install_elsewhere.hpp"
#include "lan/remote_installs.hpp"
#include "observe/observable.hpp"
#include "ui/screen_images.hpp"
#include "ui/screen_stack.hpp"

namespace opensu::app {

class InstallGamesController {
  public:
    /// Where the page goes: the stack, the chrome it leaves room for and the pictures it shows.
    struct Place {
        gpu2d::ui::Navigator& navigator;
        const ui::Chrome& chrome;
        ui::ScreenImages& images;
    };
    /// Gives the paired devices' side; null while LAN is off.
    using Remote = std::function<lan::RemoteInstalls*()>;

    InstallGamesController(Place place, audio::SdlSoundPlayer& sounds, InstallElsewhere& elsewhere,
                           Remote remote)
        : navigator_{place.navigator}, chrome_{place.chrome}, images_{place.images},
          sounds_{sounds}, elsewhere_{elsewhere}, remote_{std::move(remote)} {
    }

    /// Opens the page of the device `hostId`; false when none in reach of that id lets this one
    /// install there.
    bool open(const std::string& hostId);
    void close();
    [[nodiscard]] bool isOpen() const;
    /// Shows the list and the installs again whenever `value`, which says how they stand, changes.
    template <typename T> void follow(const observe::Observable<T>& value) {
        followed_.push_back(value.subscribe([this](const T&) {
            refresh();
        }));
    }
    /// Adds the rows the page scrolled near.
    void service();

    /// One game as the page shows it.
    struct Cell {
        std::string gameId;
        std::string title;
        /// What it runs as there, or how its install stands.
        std::string note;
        bool installing{false};
        /// The cover's token there, and its file once it was fetched.
        std::string token;
        std::filesystem::path cover;
        bool coverComing{false};

        bool operator==(const Cell&) const = default;
    };
    // What the screen asks.
    [[nodiscard]] const std::string& deviceName() const noexcept {
        return host_.name;
    }
    [[nodiscard]] const std::string& text() const noexcept {
        return text_;
    }
    void edit(std::string text);
    /// How many there are, or why there are none.
    [[nodiscard]] const std::string& status() const noexcept {
        return status_;
    }
    [[nodiscard]] const std::vector<Cell>& cells() const noexcept {
        return cells_;
    }
    /// The cell at `index` is on screen: its cover is wanted, and more rows as it nears the end.
    void seen(std::size_t index);
    /// A on the cell at `index`: asks before installing it, or shows how its install goes.
    void choose(std::size_t index);

  private:
    /// Reads the list and the installs again while the page is open.
    void refresh();
    [[nodiscard]] const gpu2d::ui::Screen* screen() const;
    [[nodiscard]] Cell cellOf(const lan::RemoteInstalls& remote,
                              const lan::wire::ListedGame& game) const;

    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
    audio::SdlSoundPlayer& sounds_;
    InstallElsewhere& elsewhere_;
    Remote remote_;
    InstallElsewhere::Host host_;
    std::string text_;
    std::string status_;
    std::vector<Cell> cells_;
    /// How many of the games found have a cell, and how many were found.
    std::size_t shown_{0};
    std::size_t found_{0};
    /// The page scrolled near the last cell while there are more.
    bool grow_{false};
    std::vector<observe::Subscription> followed_;
};

} // namespace opensu::app
