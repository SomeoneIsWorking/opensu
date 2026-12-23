// mac_app_entry — games as macOS apps of their own (Add to Applications): a small `.app` whose
// script starts the game's own launch command with no openSU, or hands the game to openSU
// (`--play`). Each entry's Info.plist names its game and how it starts, so the folder itself is
// the record; a bundle without that is never replaced or removed.
#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>

#include "game.hpp"

namespace opensu::library {

/// How an entry starts its game.
enum class EntryStart : std::uint8_t {
    /// The game's own launch command, with no openSU.
    Standalone,
    InOpenSu,
};

/// Whether `game`'s launch needs nothing openSU sets up: an installed build of this OS's own that a
/// store's launcher or its own program starts. A ROM, a game under Wine, one through the Steam
/// client and one on another openSU need openSU.
[[nodiscard]] bool startsStandalone(const Game& game);

/// The icon file of the app bundle in `game`'s install folder, or the bundle that folder is; empty
/// when there is none.
[[nodiscard]] std::filesystem::path appIconOf(const Game& game);

/// `png`, 512 pixels square, as an `.icns` file's bytes.
[[nodiscard]] std::string icnsOf(const std::string& png);

class MacAppEntries {
  public:
    /// Entries in `folder`, none offered when it is empty. `openSu` is the program that plays a
    /// game in openSU; a standalone game's output goes to a file in `logs`.
    MacAppEntries(std::filesystem::path folder, std::filesystem::path openSu,
                  std::filesystem::path logs);

    [[nodiscard]] bool available() const noexcept {
        return !folder_.empty();
    }
    /// Reads the folder's entries again.
    void read();
    /// How the entry of game `id` starts it, as last read; nothing without one.
    [[nodiscard]] std::optional<EntryStart> startOf(const std::string& id) const;
    /// How each game's entry starts it, by the id as the entry spells it, as last
    /// read.
    [[nodiscard]] std::map<std::string, EntryStart> starts() const;
    /// Writes `game`'s entry with `icns` as its icon (none when empty), over the one it had. Why
    /// not, or empty.
    [[nodiscard]] std::string add(const Game& game, EntryStart start, const std::string& icns);
    /// Removes the entry of game `id`. Why not, or empty.
    [[nodiscard]] std::string remove(const std::string& id);

  private:
    struct Entry {
        std::filesystem::path bundle;
        EntryStart start{EntryStart::Standalone};
    };

    [[nodiscard]] std::string script(const Game& game, EntryStart start) const;

    std::filesystem::path folder_;
    std::filesystem::path openSu_;
    std::filesystem::path logs_;
    /// By game id.
    std::map<std::string, Entry> entries_;
};

} // namespace opensu::library
