// game_details — what a game's details page says (A on its tile, Y, or Details in its menu): its
// title, the store or system it is from, its cover, the facts known about it and the actions on
// it as rows. openSU's own; iiSU shows a game's details only on the second screen of a
// dual-display device. Pure, tested without a window.
#pragma once

#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "library/game.hpp"
#include "setting_row.hpp"

namespace opensu::ui {

/// The ids of the page's launch button and action rows.
inline constexpr std::string_view detailsLaunchId = "details.launch";
/// A row of one copy: this, the copy's game id, "#" and the row's own id.
inline constexpr std::string_view copyRowPrefix = "details.of:";
/// On a game another openSU runs: a seat beside the others, and moving the game here.
inline constexpr std::string_view detailsJoinId = "details.join";
inline constexpr std::string_view detailsContinueId = "details.continue";
inline constexpr std::string_view detailsUpdateId = "details.update";
inline constexpr std::string_view detailsInstallId = "details.install";
inline constexpr std::string_view detailsDownloadId = "details.download";
inline constexpr std::string_view detailsSettingsId = "details.settings";
/// Opens Game settings, whose first section is the emulator.
inline constexpr std::string_view detailsEmulatorId = "details.emulator";
inline constexpr std::string_view detailsWinePrefixId = "details.winePrefix";
inline constexpr std::string_view detailsRunsThroughId = "details.runsThrough";
inline constexpr std::string_view detailsLaunchOptionsId = "details.launchOptions";
inline constexpr std::string_view detailsStartsById = "details.startsBy";
inline constexpr std::string_view detailsWorkshopId = "details.workshop";
inline constexpr std::string_view detailsModsId = "details.mods";
inline constexpr std::string_view detailsAchievementsId = "details.achievements";
inline constexpr std::string_view detailsHomeId = "details.home";
inline constexpr std::string_view detailsHiddenId = "details.hidden";
inline constexpr std::string_view detailsUninstallId = "details.uninstall";
/// Its entry in Applications: add, change or remove it.
inline constexpr std::string_view detailsAppEntryId = "details.applications";
inline constexpr std::string_view detailsVerifyId = "details.verify";
inline constexpr std::string_view detailsRenameId = "details.rename";
inline constexpr std::string_view detailsChangeFileId = "details.changeFile";
inline constexpr std::string_view detailsRemoveId = "details.remove";
inline constexpr std::string_view detailsMatchId = "details.match";
inline constexpr std::string_view detailsArtworkId = "details.artwork";
inline constexpr std::string_view detailsControlsId = "details.controls";
inline constexpr std::string_view detailsSavesId = "details.saves";
inline constexpr std::string_view detailsSyncSavesId = "details.syncSaves";
inline constexpr std::string_view detailsStartFreshId = "details.startFresh";
inline constexpr std::string_view detailsLinkedId = "details.linked";
/// A Play with row's id: this and the paired openSU's id.
inline constexpr std::string_view detailsPlayWithPrefix = "details.playWith:";
inline constexpr std::string_view detailsPlayOnlineId = "details.playOnline";
inline constexpr std::string_view detailsMoreId = "details.more";
/// A paired host's ROM game copied here.
inline constexpr std::string_view detailsCopyHereId = "details.copyHere";
/// A paired host's game played here from its files there.
inline constexpr std::string_view detailsPlayFromHostId = "details.playFromHost";
/// Install here, which signs in to Steam first.
inline constexpr std::string_view detailsInstallHereId = "details.installHere";
/// An Install on row's id: this and the paired device's id, or this alone for a choice of them.
inline constexpr std::string_view detailsInstallOnPrefix = "details.installOn:";
/// A version's Make default, on Game settings.
inline constexpr std::string_view detailsDefaultId = "details.default";
/// The page naming the game an added game is a port of, and its rows: this and the row's place.
inline constexpr std::string_view detailsPortOfId = "details.portOf";
inline constexpr std::string_view detailsPortPickPrefix = "details.portPick:";
/// The list of the game's ports that are not installed.
inline constexpr std::string_view detailsPortsId = "details.ports";
inline constexpr std::string_view detailsBackId = "details.back";
/// The Wine prefix choice's options, the shared one first.
inline constexpr std::string_view sharedPrefix = "Shared";
inline constexpr std::string_view ownPrefix = "Own";

/// The launch button: "Play", or the top copy's "Play (Steam)" or "Install (Epic)", or of a game
/// with two builds "Play macOS".
struct LaunchButton {
    std::string label;
    /// The game it plays or installs (`library::buildKey`).
    std::string gameId;
    /// It plays the game streamed from another openSU, and shows the stream icon.
    bool streams{false};
    /// The mark of the library it plays from, as the game's tile shows it.
    std::optional<RunnerMark> runner;
    /// What it does, as a row of that id would: `detailsLaunchId` or `detailsJoinId`.
    std::string rowId{detailsLaunchId};

    bool operator==(const LaunchButton&) const = default;
};

/// Everything the page shows for one game.
struct GameDetails {
    std::string gameId;
    std::string title;
    /// The store or system the game is from.
    std::string badge;
    /// The cover, else the wide picture; empty for none.
    std::filesystem::path art;
    /// The wide picture faded behind the page when the cover is a portrait; empty for none.
    std::filesystem::path hero;
    /// The wide picture whatever the cover is, and the logo, which a page headed by the picture
    /// shows; empty for none.
    std::filesystem::path wide;
    std::filesystem::path logo;
    /// The first row, focused: Join of a game another openSU runs now, else Play of the top copy;
    /// with nothing installed here, Play of the copy another openSU can stream, else Install.
    LaunchButton launch;
    /// What is known about the game, as facts.
    std::vector<SettingsRow> facts;
    /// The rows after it, of the top copy where a row is a copy's: Continue here, the Play of every
    /// other version installed here or on another openSU with its Update, Play from host and Copy
    /// to this device, Install of a game's other build, the other ways to play, Update, Download,
    /// Add to Home and Hide, Game settings, More.
    std::vector<SettingsRow> actions;
    /// The rows on More: the Install of each version that is not here and does not lead the page,
    /// Fan ports, then each version's Uninstall or Remove from library. Empty, and no More row, for
    /// none.
    std::vector<SettingsRow> more;
    /// The rows of the Fan ports list: Install of each port that is not here. Empty, and no Fan
    /// ports row, for none.
    std::vector<SettingsRow> ports;
    /// What Game settings holds besides its settings, by the category it stands in: Controls
    /// (the button mapping), Compatibility (each copy's Wine prefix and
    /// launch options).
    std::vector<SettingsCategory> settingsRows;
    /// What it holds after them while the game does not run: Name and artwork, Versions (Make
    /// default, Port of), and each copy's Files and saves.
    std::vector<SettingsCategory> libraryRows;

    bool operator==(const GameDetails&) const = default;
};

/// The store or system the game is from, as the page badges it: "Steam", "PlayStation 2", "On
/// Desk".
[[nodiscard]] std::string badgeOf(const library::Game& game);

/// What starting the game does, in a word or two: "Play", "Install", "Play on Desk", "Join or
/// continue" for one its host plays now.
[[nodiscard]] std::string launchVerb(const library::Game& game);

/// When the game was last played, in words: "Never played", "3 days ago", or the date past a month.
[[nodiscard]] std::string
lastPlayedText(const std::optional<std::chrono::system_clock::time_point>& at,
               std::chrono::system_clock::time_point now);
/// `what` with when it happened: "Played 3 days ago", "Suspended just now".
[[nodiscard]] std::string happenedText(std::string_view what,
                                       std::chrono::system_clock::time_point at,
                                       std::chrono::system_clock::time_point now);

/// The emulator a ROM that cannot start can download: its pick when that is missing and openSU
/// can download it, else the first such emulator of its system; null for none.
[[nodiscard]] const library::EmulatorOption* emulatorToDownload(const library::Game& game);

/// The game's settings as the page shows them.
struct GameSettingsView {
    /// Where the game's emulator comes from ("Automatic (romset)", "From Super Nintendo"), added
    /// to the Emulator fact; empty for none.
    std::string emulatorSource;
    /// After the Emulator fact: the value of each setting a layer keeps and where it comes from.
    std::vector<SettingsRow> facts;
    /// What the Game settings row reads ("Same as every game", "2 changed: Shader, Button
    /// mapping"); nothing when the game has nothing to set.
    std::optional<std::string> gameSettings;
    /// What the Copy saves row reads, the emulators keeping a save of the game ("Eden, Ryujinx");
    /// empty, and no row, while fewer than two do.
    std::string copySaves;
    /// How its saves stand with the openSUs sharing them ("In sync with Desk", "Conflict with
    /// Desk"), the Saves fact, and what its row does ("Sync saves now"); both empty, and no fact or
    /// row, while no openSU shares them.
    std::string sharedSaves;
    std::string syncSaves;
    /// What the Resume fact reads while Save and close left the game a resume state ("Resumes
    /// from 2026-11-04 18:09"), with the Start fresh row; empty, and neither, while there is none.
    std::string resume;
    /// Whether the game can run on the link core: the Play linked row.
    bool linked{false};
    /// The paired openSUs to play it with, one Play with row each.
    struct Partner {
        std::string id;
        std::string name;
    };
    std::vector<Partner> partners;
    /// Whether it can be offered to a friend over the internet: the Play online row.
    bool online{false};
    /// It is being installed or downloaded, so its store's section shows and Install reads
    /// Installing; with how far it is ("42%"), empty before that is measured.
    std::optional<std::string> installing;
    /// What its install or update has moved and has left ("512.0 MB of 3.5 GB"), empty for none.
    std::string transfer{};
    /// What the player adds to its command (`library::launchOptionsOf`); empty for nothing.
    std::string launchOptions{};
    /// Which of the ways its store starts it is kept (`library::routeKept`); nothing to ask.
    std::optional<std::size_t> startsBy{};
    /// It is being updated, so Update reads Updating; with how far it is, as `installing`.
    std::optional<std::string> updating;
    /// Its files are being verified, so Verify files reads Verifying; as `installing`.
    std::optional<std::string> verifying;
    /// How its entry in Applications starts it ("Starts on its own"), empty without one; nothing,
    /// and no row, where it can have none.
    std::optional<std::string> appEntry{};
    /// openSU shows its Steam Workshop: the Workshop row.
    bool workshop{false};
    /// It takes mods, which openSU installs: the Mods row.
    bool mods{false};
    /// How many of its achievements are unlocked, in words; nothing, and no row, when it has none.
    std::optional<std::string> achievements{};
};

/// One store copy of a title two stores own, or one build of a game with two, with what its rows
/// show.
struct CopyPart {
    library::Game game;
    bool ownWinePrefix{false};
    GameSettingsView settings;
};

/// The id of row `id` acting on copy `gameId`, its `library::buildKey` where the row is a build's.
[[nodiscard]] std::string copyRowId(std::string_view gameId, std::string_view id);

/// A row's own id and the copy it acts on, empty for the page's game.
struct CopyRow {
    std::string id;
    std::string gameId;
};
[[nodiscard]] CopyRow copyRowOf(const std::string& id);

/// What the page says about the facts' setting `label` reading `value`.
/// A span of time as "1 h 5 min" or "5 min".
[[nodiscard]] std::string minutesText(int minutes);

[[nodiscard]] SettingsRow detailsFact(std::string label, std::string value);

/// A paired device that could install the game, or is installing it.
struct ElsewhereInstall {
    /// Follows `detailsInstallOnPrefix`: the device's id, or empty for a choice of several.
    std::string deviceId{};
    /// "Install on Fedora" or "Installing on Fedora · 42%".
    std::string label{};

    bool operator==(const ElsewhereInstall&) const = default;
};

/// Where the player put a game.
struct GameMarks {
    /// Whether the player hid it.
    bool hidden{false};
    /// Whether it is on Home.
    bool onHome{false};
    /// The page's paired hosts' games this device can copy, by id: how each copy stands, empty
    /// while none runs.
    std::map<std::string, std::string, std::less<>> copying{};
    /// Those this device can play from their files there, by id: how each stands, empty while it
    /// is not played.
    std::map<std::string, std::string, std::less<>> fromHost{};
    /// The game's installs on paired devices, on offer or under way.
    std::vector<ElsewhereInstall> elsewhere{};
    /// A paired host's Steam game this device could install once signed in to Steam.
    bool needsSteamHere{false};
};

/// Whether a version starts at a press: installed here, or streamed from an openSU that can now.
[[nodiscard]] bool playsNow(const library::Game& game);

/// What the Play of a version beside others reads, `name` its `versionNames` name: "Play (Steam)",
/// "Play macOS", "Play on Desk: DuckStation", or its verb alone for one its host plays now.
[[nodiscard]] std::string versionPlayLabel(const library::Game& game, const std::string& name);

/// What the page shows for `game`, as `marks` place it. `download` is what the Download row reads:
/// the running download's progress, or empty. `ownWinePrefix` is whether a Windows install runs in
/// a Wine prefix of its own. `copies`, top copy first, gives a title two stores own rows named for
/// each copy; empty, the page is `game`'s alone.
[[nodiscard]] GameDetails detailsOf(const library::Game& game, const GameMarks& marks,
                                    std::chrono::system_clock::time_point now,
                                    const std::string& download = {}, bool ownWinePrefix = false,
                                    const GameSettingsView& settings = {},
                                    const std::vector<CopyPart>& copies = {});

/// The fact labelled `label`, or null.
[[nodiscard]] const SettingsRow* factOf(const GameDetails& details, std::string_view label);
/// The row `id` of `gameId` on the Game settings page or More, or null.
[[nodiscard]] const SettingsRow* settingsRowOf(const GameDetails& details, std::string_view gameId,
                                               std::string_view id);
/// The action row `id`, or null.
[[nodiscard]] const SettingsRow* actionOf(const GameDetails& details, std::string_view id);

} // namespace opensu::ui
