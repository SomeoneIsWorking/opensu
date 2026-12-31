// own_games — the games the player added themselves: a Linux program, a script or an AppImage, a
// Windows `.exe` (run under Wine by `wine::prepare`, in a prefix of its own), or an entry imported
// from Steam's non-Steam shortcuts (`steam_shortcuts`) or from Lutris (`lutris_games`), which is
// kept whole and needs nothing of Lutris afterwards. openSU keeps the entries in
// `<data dir>/own-games.json` and never writes in the game's folder; removing an entry leaves the
// files alone.
#pragma once

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "game.hpp"
#include "lutris_config.hpp"
#include "port_games.hpp"

namespace opensu::library::own {

/// Where an entry came from.
enum class Origin : std::uint8_t {
    /// A file the player picked.
    File,
    /// One of Steam's non-Steam shortcuts.
    SteamShortcut,
    /// A game imported from Lutris, started as its Lutris config said then.
    Lutris,
    /// Found on this listing in a games folder (`folder::scan`) or among the installed Flatpaks
    /// (`folder::flatpakGames`), and never kept in the records.
    Folder,
};

/// The picture files a shortcut names as the game's own (`folder::coverKey`); each empty for none.
struct Pictures {
    std::filesystem::path cover{};
    std::filesystem::path wide{};
    std::filesystem::path logo{};

    bool operator==(const Pictures&) const = default;
};

/// One game the player added.
struct Entry {
    /// openSU's id for it, unique in the records; the game's `sourceId`.
    std::string id;
    std::string title;
    /// The program, script, AppImage or `.exe`; may be empty while `startUnknown`.
    std::filesystem::path file;
    /// What the file is started with.
    std::vector<std::string> args{};
    /// Where it starts; empty for the file's own folder.
    std::filesystem::path workingDirectory{};
    Origin origin{Origin::File};
    /// The game's id where it was imported from (the shortcut's app id, Lutris's game id); empty
    /// for a file.
    std::string originId{};
    /// The Steam app the game is (`identify`), whose cover it shows; empty when none matched.
    std::string steamAppId{};
    /// The picture its shortcut names: a file, or a theme icon's name; empty for none.
    std::filesystem::path icon{};
    /// Which icon of `icon`, as a shortcut counts them.
    std::int32_t iconIndex{0};
    /// What its shortcut runs, program first, when that is no file of `kindOf`'s: `file` is then
    /// the program it runs (`folder::programOf`), or the shortcut when that is no file.
    std::vector<std::string> command{};
    /// The Wine prefix the game was kept in where it was imported from, which holds its saves; it
    /// stays there. Empty for openSU's own (`wine::prefixFor`).
    std::filesystem::path winePrefix{};
    /// "NAME=value" pairs it starts with.
    std::vector<std::string> environment{};
    /// Imported when the records kept only Lutris's id for it, and not found in Lutris since: it
    /// cannot start until its file is picked.
    bool startUnknown{false};
    /// The art its shortcut names (`boxArtKey`), `<system>/<title>` in libretro-thumbnails, as
    /// a port that is named otherwise says which game's cover it shows; empty for none.
    /// It also says which game a port is.
    std::string boxArt{};
    /// Whether its entry among the installed applications says it is a game: it names its art,
    /// a port's label or games, or is in the Game category and neither an emulator nor a store or
    /// its shortcut; never saved.
    bool saysGame{false};
    /// What its shortcut says a port's Play shows (`portLabelKey`), and the games it holds
    /// (`portGamesKey`), and the players of its online games (`portOnlineKey`).
    std::string portLabel{};
    std::string portGames{};
    std::string portOnline{};
    /// The files its shortcut says its mods are described in (`modsKey`), each absolute.
    std::string modFiles{};
    Pictures pictures{};
    /// The game's own folder, every file of it inside, when a games folder holds it as one: its
    /// subfolder, or its `.app` bundle; never saved.
    std::filesystem::path folder{};

    bool operator==(const Entry&) const = default;
};

/// How a file runs.
enum class Kind : std::uint8_t {
    /// An executable Linux program.
    Native,
    /// A shell script, run by itself when executable, else by the interpreter its `#!` names.
    Script,
    AppImage,
    /// A Windows program, run under Wine.
    Windows,
};

/// Whether `file` is named as a Windows program, there or not.
[[nodiscard]] bool isWindowsProgram(const std::filesystem::path& file);

/// What `file` is, by its extension and execute bit; nothing for a file openSU cannot start.
[[nodiscard]] std::optional<Kind> kindOf(const std::filesystem::path& file);

/// Why `file` cannot be added as a game, in words for the player; empty when it can.
[[nodiscard]] std::string refusal(const std::filesystem::path& file);

/// The entry a file the player picked stands for: a shortcut's (`folder::shortcutEntry`) or the
/// file's own, untitled unless its shortcut names it; nothing, with why in `refused`, when it
/// cannot be added.
[[nodiscard]] std::optional<Entry> pickedEntry(const std::filesystem::path& file,
                                               std::string& refused);

/// `<data dir>/own-games.json`.
[[nodiscard]] std::filesystem::path recordsFile(const std::filesystem::path& dataDir);

/// The entries on disk. Every call reads or rewrites the whole file; a write is atomic, and one
/// change at a time is made in this process.
class Records {
  public:
    explicit Records(std::filesystem::path file);

    /// What the records hold for a listing.
    struct Kept {
        std::vector<Entry> entries;
        /// How the `.exe` files Lutris had start where a games folder holds them, by `file`.
        std::vector<Entry> folderStarts;
    };
    /// The records, first writing down from `lutris` what they lack: how the games imported before
    /// they were kept whole start, and once `Kept::folderStarts`. Lutris is not read when they lack
    /// nothing; while it is not there they stay as they are.
    [[nodiscard]] Kept keepLutris(const lutris::Folders& lutris) const;

    /// Every entry, in the order added. Throws when the file is there but unreadable.
    [[nodiscard]] std::vector<Entry> all() const;
    [[nodiscard]] std::optional<Entry> find(std::string_view id) const;
    /// Adds `entry` under an id never given before and returns it, so nothing kept by a removed
    /// game's id (its cover, last played, Wine prefix) reaches a new one.
    std::string add(Entry entry) const;
    /// Removes entry `id`; false when there was none.
    bool remove(std::string_view id) const;
    /// Points entry `id` at another file; false when there is no such entry.
    bool setFile(std::string_view id, const std::filesystem::path& file) const;
    /// Gives entry `id` another title; false when there is no such entry.
    bool rename(std::string_view id, const std::string& title) const;

  private:
    struct Document {
        /// The id the next entry gets.
        long long next{1};
        std::vector<Entry> entries;
        /// Nothing until Lutris was read for them.
        std::optional<std::vector<Entry>> folderStarts;
    };
    [[nodiscard]] Document read() const;
    void write(const Document& document) const;
    /// Writes the records as `change` leaves them; false, writing nothing, when it returns false.
    template <typename Change> bool edit(Change change) const;
    /// `edit` for entry `id`; false when there is none.
    template <typename Change> bool editEntry(std::string_view id, Change change) const;

    /// Held over a read and the write that follows it: the shell and a listing both change them.
    static inline std::mutex writing_;
    std::filesystem::path file_;
};

/// The game an entry stands for: `own:<id>`, always installed, its Steam app id as its
/// `artworkKey`, its launch built from the file
/// (a Windows one marked `windowsInstall`, prepared by `wine::prepare`) or its shortcut's
/// `command`. A file that is gone, not known or cannot start leaves `launch` empty and says why in
/// `unavailable`.
[[nodiscard]] Game gameOf(const Entry& entry);

/// Whether `game` is one of the player's own that runs as a program of this OS: not a Windows one
/// under Wine.
[[nodiscard]] bool nativeOwn(const Game& game) noexcept;

/// The program that runs `game`, one of the player's own in an AppImage, where its name is not the
/// game's ("Country-Box" for Tropical Freeze); empty for any other game.
[[nodiscard]] std::string programOf(const Game& game);

/// Lists the entries, what the games folders hold as games and the Flatpak games `flatpakExports`
/// export; absent while there are none. A found game whose file is an entry's already is that
/// entry. An entry added from a shortcut takes how it starts from the shortcut on each listing.
/// What the records still lack of `lutris`'s games is written down first (`Records::keepLutris`); a
/// found `.exe` among their `folderStarts` starts so, in the prefix with its saves, and one
/// deeper in a games folder than a scan reads is found by it. A
/// found game one of the player's `.desktop` entries in `applications` runs (its program, or
/// another in its folder) takes that entry's program, name, icon, box art and command.
/// Such an entry that names its box art is a game of its own when none of these is it.
/// A found program that several entries start is a game for each, and none for one already added. A
/// port known to hold several games lists each (`splitPorts`). The file of
/// a game's mods may be under `home`.
class Provider final : public library::Provider {
  public:
    Provider(Records records, lutris::Folders lutris,
             std::vector<std::filesystem::path> gameFolders,
             std::vector<std::filesystem::path> flatpakExports, std::filesystem::path applications,
             KnownPorts ports = {}, std::filesystem::path home = {})
        : records_{std::move(records)}, lutris_{std::move(lutris)},
          gameFolders_{std::move(gameFolders)}, flatpakExports_{std::move(flatpakExports)},
          applications_{std::move(applications)}, ports_{std::move(ports)}, home_{std::move(home)} {
    }

    [[nodiscard]] Source source() const override {
        return Source::Own;
    }
    [[nodiscard]] std::vector<Game> list(const std::stop_token& stop) override;

  private:
    Records records_;
    lutris::Folders lutris_;
    std::vector<std::filesystem::path> gameFolders_;
    std::vector<std::filesystem::path> flatpakExports_;
    std::filesystem::path applications_;
    KnownPorts ports_;
    std::filesystem::path home_;
};

} // namespace opensu::library::own
