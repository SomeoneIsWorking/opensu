// app_entry_controller — Add to Applications on a game's Game settings page: asks whether the game's entry
// starts it on its own or in openSU, writes, changes or removes it (`library::MacAppEntries`) and
// tells the player. On its own is offered only for a game that needs nothing from openSU.
#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "library/game.hpp"
#include "library/mac_app_entry.hpp"
#include "observe/observable.hpp"

namespace opensu::app {

class AppEntryController {
  public:
    struct Hooks {
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// The game with this id as the library has it now, or nothing when it is gone.
        std::function<std::optional<library::Game>(const std::string& id)> find;
    };

    AppEntryController(gpu2d::ui::Navigator& navigator, audio::SdlSoundPlayer& sounds,
                       library::MacAppEntries entries, Hooks hooks)
        : navigator_{navigator}, sounds_{sounds}, entries_{std::move(entries)},
          hooks_{std::move(hooks)} {
    }

    /// Reads the entries again, as a details page opens.
    void read();
    /// How each game's entry starts it (`MacAppEntries::starts`), to watch.
    [[nodiscard]] const observe::Observable<std::map<std::string, library::EntryStart>>&
    starts() const noexcept {
        return starts_;
    }
    /// How `game`'s entry starts it, in words, empty without an entry; nothing where the game can
    /// have none.
    [[nodiscard]] std::optional<std::string> state(const library::Game& game) const;
    /// Asks how `game`'s entry starts it, or whether to remove the one it has.
    void open(const library::Game& game);
    /// Drops the entry of a game that was uninstalled, which would start nothing.
    void uninstalled(const std::string& id);

  private:
    void add(const std::string& id, library::EntryStart start);
    void remove(const std::string& id);

    gpu2d::ui::Navigator& navigator_;
    audio::SdlSoundPlayer& sounds_;
    library::MacAppEntries entries_;
    observe::Observable<std::map<std::string, library::EntryStart>> starts_;
    Hooks hooks_;
};

} // namespace opensu::app
