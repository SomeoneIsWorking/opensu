// library — the launchable catalog: everything a controller can pick from,
// independent of which backend an entry came from.
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "source.hpp"

namespace opensu::library {

/// The command that starts a game. Every source fills this in, so launching
/// needs no knowledge of which store owns a title.
/// A romset rebuilt for its core before the game starts (`romset_convert`).
struct RomConversion {
    /// The core's set it becomes.
    std::string target;
    std::string emulatorId;
    /// The zips it is read from, the game's own first.
    std::vector<std::filesystem::path> zips;
    /// Changes when any of them does.
    std::string stamp;
};

/// Processes a game shares with the other games of its place, a Wine prefix's wineserver and
/// services: started before the first game there, ended after the last.
struct SharedSession {
    /// Names the place; games with the same key share one session.
    std::string key;
    /// Brings the shared processes up and exits 0 once they are; they stay in its group.
    std::vector<std::string> start;
    /// Ends them once the last game there is over.
    std::vector<std::string> stop;
    /// "NAME=value" pairs both run with, over the display the games show on.
    std::vector<std::string> environment;
    /// Readies the place `key` before the first `start` there; false with `failure` when it cannot.
    /// A game whose session is readied otherwise cannot join.
    bool (*ready)(const std::string& key, std::string& failure){nullptr};
    /// A command this game needs run there once, with none of the shared processes up; none when
    /// empty. The game starts whether or not it succeeds.
    std::vector<std::string> once{};
    /// The environment variable that names a file to a game's program which works on other things
    /// before it needs the shared processes: it then starts beside `start` and reads `up` or
    /// `failed` there. Empty for a game that must find them up.
    std::string gate{};

    /// Whether a game may be started before this session is up.
    [[nodiscard]] bool startsBeside() const {
        return !gate.empty() && once.empty();
    }

    bool operator==(const SharedSession&) const = default;
};

/// What a program needs the player's agreement for before it starts the game.
struct LaunchConsent {
    /// The exit status that asks for it.
    int status{0};
    std::string text{};
    /// The answer that agrees; the program then runs again with `args` added.
    std::string agree{};
    std::vector<std::string> args{};

    bool operator==(const LaunchConsent&) const = default;
};

/// How a program tells of long work before the game: lines in a file named to it.
struct LaunchSteps {
    /// The environment variable that names the file.
    std::string variable{};
    /// What the player reads for a line, empty once the work is over; nothing for a line that says
    /// nothing of it.
    std::optional<std::string> (*read)(std::string_view line){nullptr};

    bool operator==(const LaunchSteps&) const = default;
};

/// What a game's program plugin says starts it.
struct AskedCommand {
    std::string program;
    std::vector<std::string> args;
    std::filesystem::path workingDirectory;
    std::vector<std::string> environment;
    std::string processHint;
};

struct LaunchSpec {
    std::string program;
    std::vector<std::string> args;
    /// The folder it starts in; empty for openSU's own.
    std::filesystem::path workingDirectory{};
    /// "NAME=value" pairs set over everything else the launch gives it.
    std::vector<std::string> environment{};
    /// Set when the game's zip must be rebuilt first; its location in `args` gives way to the
    /// rebuilt one.
    std::optional<RomConversion> conversion{};
    /// What it shares with other games of its place; none for a game that shares nothing.
    std::optional<SharedSession> shared{};
    /// Why its program ends before the game shows, for the player, by the exit status that says so.
    std::map<int, std::string> refusals{};
    std::optional<LaunchConsent> consent{};
    std::optional<LaunchSteps> steps{};
    /// Asks for the command once the game starts, on the launch's thread, until `stopped`; throws a
    /// std::runtime_error with why there is none. Empty for a command known already.
    std::function<AskedCommand(const std::function<bool()>& stopped)> ask{};
    /// What that command is started with, a Wine runner and its arguments; empty for none.
    std::vector<std::string> askedUnder{};

    [[nodiscard]] bool empty() const noexcept {
        return program.empty() && !ask;
    }
};

/// Whether an arcade core's listing has every ROM of the game's set.
enum class RomsetFit : std::uint8_t {
    /// Not an arcade core, or its listing could not be had.
    Unchecked,
    Matches,
    /// Its listing's set can be rebuilt from the zip (`RomConversion`).
    Converts,
    Mismatch,
    /// Its listing is downloading.
    Pending,
};

/// What a Switch game's control.nacp says of its saves: their owner and each kind's sizes, which
/// an emulator's new save of it is made with.
struct SwitchSaveData {
    std::uint64_t owner{0};
    std::uint64_t accountSize{0};
    std::uint64_t accountJournal{0};
    std::uint64_t deviceSize{0};
    std::uint64_t deviceJournal{0};

    bool operator==(const SwitchSaveData&) const = default;
};

/// What another openSU says about a game it lists, beyond its id and title.
struct RemoteVersion {
    /// What it runs as there (`versionPlatform`): "PlayStation 2", "Windows · Wine", "Steam".
    std::string platform;
    /// Its source there (`key(Source)`): "steam", "rom", "own".
    std::string source;
    /// The way to launch it there this version stands for (an emulator's name); empty for its
    /// only one.
    std::string option;
    /// Its place on that openSU's Home, first 0; nothing when it is not on it.
    std::optional<std::size_t> home;
    /// What launches it there by default: an emulator's name, its catalog id and whether it is the
    /// built-in runner; empty when its listing does not say.
    std::string runner;
    std::string runnerId;
    bool runnerBuiltIn{false};

    bool operator==(const RemoteVersion&) const = default;
};

/// One emulator that can run a ROM's system, installed here or not.
struct EmulatorOption {
    std::string name;
    bool installed{false};
    /// What starts the game with it; empty when it is not installed.
    LaunchSpec launch;
    /// The catalog's id; empty for a configured override.
    std::string id;
    /// Whether openSU can download it.
    bool downloadable{false};
    /// Why an emulator that is there cannot start, with what fixes it; empty otherwise.
    std::string problem;
    RomsetFit romset{RomsetFit::Unchecked};
    /// What the set lacks for this core ("lacks 2 of 16 files: a.bin, b.bin"); empty unless
    /// `romset` is `Mismatch`.
    std::string romsetGap;
    /// What its running process's command line holds: the program or AppImage it starts from, or
    /// its Flatpak's app id; empty when it is not installed.
    std::string processHint;
    /// Whether it is installed as its Flatpak, which keeps its folders under `~/.var/app`.
    bool flatpak{false};
    /// A core the built-in runner plays.
    bool builtIn{false};
    /// Its core links two players on this game's system (`EmulatorEntry::links`).
    bool links{false};
};

/// One of the ways a store's game starts, as its store names it: the game, its settings program.
struct StartRoute {
    std::string label{};
    /// What picks it on the store's launch command.
    std::vector<std::string> pick{};

    bool operator==(const StartRoute&) const = default;
};

/// Which of a store's builds of a game: this OS's own, or the Windows one.
enum class StoreBuild : std::uint8_t { Own, Windows };

/// Where a game running on another openSU is played, as its host tells it.
struct HostSeats {
    /// The other devices playing it, by name.
    std::vector<std::string> on{};
    /// It is played at its host itself.
    bool there{false};
    /// It is played on this device.
    bool here{false};
    /// It takes no more guests.
    bool full{false};
    /// It is suspended, there or, on a game of the shelf, here: played by nobody until someone
    /// resumes it.
    bool suspended{false};

    bool operator==(const HostSeats&) const = default;
};

/// One installed build of a game: what of `Game` is that build's and not the game's.
struct BuildInstall {
    std::filesystem::path installFolder{};
    bool windowsInstall{false};
    bool fromFumarole{false};
    bool updateAvailable{false};
    bool cloudSaves{false};
    std::string processHint{};
    LaunchSpec launch{};
    std::vector<StartRoute> routes{};
};

/// What a port says of itself, in its `.desktop` entry or its bundle.
struct PortDeclaration {
    /// The game it is a port of, by title; empty when it does not say.
    std::string game{};
    /// What its Play shows ("Revamped").
    std::string label{};
    /// The games it holds, as `X-OpenSU-Games` writes them; empty for a port of one game.
    std::string games{};
    /// The most players of an online game of its own, as `X-OpenSU-Online` writes it.
    std::string online{};
    /// The files its mods are described in, as `X-OpenSU-Mods` writes them, each absolute.
    std::string mods{};
};

/// One launchable entry.
struct Game {
    /// Source-qualified, so two stores holding the same title never collide.
    std::string id;
    Source source{Source::Steam};
    /// The store's own identifier: a Steam app id, an Epic slug, a GOG app name,
    /// or the system a ROM belongs to.
    std::string sourceId;
    /// The name the library shows: the player's (`applyNamePicks`), else the source's.
    std::string title;
    /// The source's own name when the player renamed the game, which emulators and copies know it
    /// by; empty when not renamed (`sourceTitleOf`).
    std::string sourceTitle;
    /// The title of the game this is another version of, as its source, the list of known ports or
    /// the player says (`applyPorts`); empty when none does.
    std::string versionOf;
    /// What the source says of a port.
    PortDeclaration declares{};
    /// What a port's Play shows beside its game's other versions (`applyPorts`): its label, or its
    /// title where that is not its game's; empty for one without and for any other game.
    std::string portName;
    /// It is a port whose title is not its game's (`applyPorts`).
    bool portTitled{false};
    /// The title of the port that holds this game and others (`splitPorts`); empty for any other.
    std::string portOf;
    /// The most players of the port's own online game of this (`splitPorts`); 0 for none.
    int onlinePlayers{0};
    /// The file this game's mods are described in (`splitPorts`); empty when it takes none.
    std::filesystem::path modRules{};
    /// The disc image such a port starts this game from (`applyPorts`); empty when it takes none.
    std::filesystem::path portDisc;
    /// A ROM's game file, the one its emulator starts, or the file of a game the player added;
    /// empty for a game of a store.
    std::filesystem::path file;
    /// An installed game's own folder, every file of it inside: a store's install folder, a games
    /// folder's subfolder or `.app` bundle; empty when it has none of its own (a ROM, a picked
    /// file).
    std::filesystem::path installFolder;
    /// The id a ROM's file gives itself (`DumpInfo::titleId`): a Switch game's title id; empty
    /// when it gives none.
    std::string titleId;
    /// A Switch game's own save sizes (`DumpInfo::saveData`); nothing for another game.
    std::optional<SwitchSaveData> switchSaveData;
    /// The openSU on the LAN a remote game is on: its peer id and the name it goes by; both
    /// empty for a game on this machine.
    std::string hostId;
    std::string hostName;
    /// A remote game running there: the profiles playing a seat in it, which one of them here can
    /// continue.
    std::vector<std::string> playingAs;
    /// A remote game running there: on which devices; all empty from an openSU that does not say.
    HostSeats seats;
    /// A remote game running there: when it started, as its host tells it; none when not known.
    std::optional<std::chrono::system_clock::time_point> runningSince;
    /// A remote game: what its host says it can be matched to (`matchTargetOf`).
    std::string matchAs;
    /// A remote game: how it runs there.
    RemoteVersion remote;
    /// On a tile standing for its game: the other openSUs that hold a version of it
    /// (`TitleCopies::hostsOf`).
    std::vector<std::string> alsoOn;

    /// Whether that openSU answers now; a game listed earlier stays, offline, until it is
    /// back.
    bool hostOnline{true};
    /// Whether the title can be launched now.
    bool installed{false};
    /// The store has a newer build than the installed one; set only for an installed store game.
    bool updateAvailable{false};
    /// The store keeps the game's saves in its cloud; set by Epic, whose metadata names a cloud
    /// save folder (`CloudSaveFolder` or `CloudSaveFolder_MAC`), and by GOG for an installed
    /// Windows build Galaxy's configuration names save folders of.
    bool cloudSaves{false};

    /// Artwork on disk. The shell reads it through the artwork service rather
    /// than opening these itself.
    std::filesystem::path artwork;
    /// `artwork` came with the game, whose shortcut names it: no other cover is looked for.
    bool ownCover{false};
    std::filesystem::path artworkWide;
    /// The game's name as a picture with nothing behind it.
    std::filesystem::path logo;
    /// The name artwork is looked up by remotely: a ROM's file or folder name without its
    /// extension, dump tags and all, or the box art title picked for it; for any other game, the
    /// Steam app id it is matched to. Empty for a game looked up by `sourceId`.
    std::string artworkKey;
    /// The title of the Steam app or box art the player matched the game to (Match a different
    /// game); empty when they picked none or it is not known.
    std::string matchTitle;
    /// A store's image for the game, as `https://host/stem` with no size suffix. GOG's takes
    /// `_<size>.jpg`; Epic's is a complete image URL. Empty for a source whose art is looked up
    /// another way.
    std::string artworkUrl;
    /// A store's own URLs for the wide art and the logo; set by Epic, whose metadata names them.
    std::string heroUrl;
    std::string logoUrl;

    /// The platforms the store lists builds for; set by GOG, which installs the one that runs here
    /// (`gogInstallPlatform`), and for a Steam game fumarole lists as owned.
    struct Builds {
        bool windows{false};
        bool linuxNative{false};
        bool mac{false};
    } builds;
    /// The installed build is a Windows one this OS runs under Wine (`wine::prepare`); GOG, Epic
    /// and an added `.exe`. Never on Windows, which runs them itself (`windowsBuildsNative`).
    bool windowsInstall{false};
    /// The second build installed here, where the store keeps this OS's own and the Windows one
    /// side by side; what the game itself says is of the build Play starts (`swapBuilds`).
    std::optional<BuildInstall> otherBuild{};
    /// The player's default build is the Windows one (`applyBuildPicks`).
    bool windowsFirst{false};
    /// The one build this stands for, where a game's builds are listed apart (`buildsOf`); nothing
    /// for the whole game.
    std::optional<StoreBuild> build{};
    /// The Wine prefix another launcher kept the game in, which it stays in; empty when openSU
    /// picks one (`wine::prefixFor`).
    std::filesystem::path winePrefix;
    /// A picture of the game's own that a shortcut names: a file, or a theme icon's name; empty
    /// for none, its program's own icon then standing in.
    std::filesystem::path iconSource;
    /// Which icon of `iconSource`, as a shortcut counts them.
    std::int32_t iconIndex{0};
    /// Its own icon on disk, drawn small on a tile with no cover; empty for none.
    std::filesystem::path icon;
    /// The icon of the emulator it runs on, kept by the artwork store; empty until one is read,
    /// and for a game openSU runs itself.
    std::filesystem::path runnerIcon;
    /// The art an added game shows, picked or named by its shortcut (`namedArt`); empty for none.
    std::string boxArt;
    /// A game a games folder holds: it comes and goes with its file, so it has no entry to rename,
    /// repoint or remove.
    bool fromGameFolder{false};
    /// A Steam game fumarole installed, started by `fumarole launch` under the player's Wine.
    bool fromFumarole{false};
    /// A Steam game installed twice, by Steam and by fumarole, each in a folder of its own.
    bool steamAndFumarole{false};
    /// One of the player's own games that is an AppImage.
    bool appImage{false};

    int playtimeMinutes{0};
    std::optional<std::chrono::system_clock::time_point> lastPlayed;
    /// Steam's store tags' ids, most voted first (`SteamFacts::apply`); the automatic folders'
    /// rules.
    std::vector<std::uint32_t> tags{};
    /// Who made it and the year it came out, where a store says (`SteamFacts::apply`, Epic's
    /// metadata); empty and 0 where none does.
    std::string developer{};
    int releaseYear{0};
    /// Steam says it has a Workshop (`SteamFacts::apply`).
    bool workshop{false};
    bool favourite{false};
    /// A store copy of a title two stores own, so what names it says which (`markCopies`).
    bool severalStores{false};
    /// A tile of the title with an update on any copy. Set by `visibleShelf`.
    bool updateOnCopy{false};

    /// The version the player made its game's default (`VersionDefaults`).
    bool versionDefault{false};

    /// What the copies of its title keep their settings, controls and chosen cover under; empty
    /// for a game that keeps them under its id (`shareTitleData`).
    std::string sharedId;

    /// A substring of the running game's command line, used to notice that it
    /// has exited. Empty when the source cannot identify its own process.
    std::string processHint;

    /// The stores a tile of the title carries icons for, in Steam, GOG, Epic order. Set by the
    /// shelf builders; empty in the catalog, on a launcher page and for a ROM.
    std::vector<Source> ownedIn;

    LaunchSpec launch;
    /// The ways it starts where the store offers more than one, the usual one first; else empty.
    std::vector<StartRoute> routes;
    /// A ROM's emulators for its system and the name of the one `launch` runs; empty for a game of
    /// a store, and `emulator` empty when none is installed.
    std::vector<EmulatorOption> emulatorOptions;
    std::string emulator;
    /// Why `launch` is empty for a game that is there to play, in words for the player.
    std::string unavailable;
    /// An arcade zip's romset: the cores it matches, that none does, or that it is being checked;
    /// empty when it was not checked.
    std::string romset;
    /// An arcade zip's set as its file is named ("avspu"); empty for every other game. A picked
    /// folder's `file` is a document URI, which names no set.
    std::string romsetName;
    /// With no core matching, the nearest one and what the set lacks for it.
    std::string romsetNearest;
};

/// Thrown by a provider whose store is not on this machine at all, which is not a fault.
class SourceAbsent : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

/// Thrown through a store's code by a request its stop ended, which is not a fault: what it was
/// for is dropped and nothing is logged. Not a runtime_error, so a failure's handler passes it on.
class RequestStopped : public std::exception {
  public:
    [[nodiscard]] const char* what() const noexcept override {
        return "stopped";
    }
};

/// The option of `game.emulatorOptions` its `emulator` names, the one it runs on; null for none.
[[nodiscard]] const EmulatorOption* runningEmulator(const Game& game) noexcept;

/// How a store fared on the last read.
enum class Availability : std::uint8_t {
    /// Not on this machine.
    Absent,
    Ready,
    /// There but unusable until the player acts, such as signing in.
    Attention,
    /// Present, and its first listing has not come back yet.
    Loading,
};

/// What the player is to know about a listing whose games stand.
struct Notice {
    std::string text;
    /// Only signing in again helps, so a sign-in is offered.
    bool signInAgain{false};
};

struct SourceStatus {
    Source source{Source::Steam};
    Availability availability{Availability::Ready};
    /// Why the store is absent or needs attention; for a ready one its `Provider::notice`.
    std::string detail;
    /// A ready store whose sign-in has to be made again (`Notice::signInAgain`).
    bool signInAgain{false};
    /// A ready store that lists the player's friends (`Provider::hasFriends`).
    bool friends{false};
};

/// Whether `source` listed its games in the last read: there and signed in.
[[nodiscard]] bool isReady(const std::vector<SourceStatus>& sources, Source source);

/// One read of every provider.
struct CatalogSnapshot {
    std::vector<Game> games;
    std::vector<SourceStatus> sources;
};

/// What one provider listed, or why it could not.
struct SourceListing {
    SourceStatus status;
    std::vector<Game> games;
};

/// A backend that can list launchable games. Each store has its own type; the
/// catalog only knows this shape.
class Provider {
  public:
    virtual ~Provider() = default;
    [[nodiscard]] virtual Source source() const = 0;
    /// The store's games; a listing that waits on the network ends once `stop` is requested.
    [[nodiscard]] virtual std::vector<Game> list(const std::stop_token& stop) = 0;
    /// How long after its last listing it wants to list again: when that listing kept an old part
    /// for one that failed, or stands for a time only; nothing when it has no reason to.
    [[nodiscard]] virtual std::optional<std::chrono::seconds> listAgainIn() const {
        return std::nullopt;
    }
    /// What the player is to know about the last listing though its games stand; nothing mostly.
    [[nodiscard]] virtual std::optional<Notice> notice() const {
        return std::nullopt;
    }
    /// Whether openSU can show the player's friends of this store.
    [[nodiscard]] virtual bool hasFriends() const {
        return false;
    }
    /// The next listing asks the store anew for what this one keeps from an earlier listing.
    virtual void askAnew() {
    }
};

/// Reads one provider. A provider that fails is reported in the status, with no games, so one
/// broken store cannot empty the grid. Blocks as long as the provider does; nothing when `stop`
/// ended the listing.
[[nodiscard]] std::optional<SourceListing> readProvider(Provider& provider,
                                                        const std::stop_token& stop);

/// The providers of every store the catalog reads, in the order the stores are shown.
class Catalog {
  public:
    void add(std::unique_ptr<Provider> provider);

    /// Hands the providers over, to whatever reads them.
    [[nodiscard]] std::vector<std::unique_ptr<Provider>> release() &&;

  private:
    std::vector<std::unique_ptr<Provider>> providers_;
};

/// The listings merged into the single catalog the home screen shows: games of the same id once,
/// ordered by `order`, and each store's status in the order of `sources`. A store in `sources`
/// without a listing is `Loading`. While Steam is ready here, a paired openSU's Steam game
/// Steam does not list here gets a not installed Steam copy, to install here.
[[nodiscard]] CatalogSnapshot assemble(const std::vector<Source>& sources,
                                       const std::vector<SourceListing>& listings);

/// Sorts the catalog the way the home screen reads it: installed before uninstalled when
/// `installedFirst`, most recently played first, then by title.
void order(std::vector<Game>& games, bool installedFirst = true);

/// Whether `text` can be a Steam app id: digits only, so a Steam script takes it as a number.
[[nodiscard]] bool isSteamAppId(std::string_view text) noexcept;

/// `text` as a Steam app number: digits only and not 0; nothing otherwise.
[[nodiscard]] std::optional<std::uint32_t> steamAppNumber(std::string_view text) noexcept;

/// The Steam app `game` is: a Steam game's, here or on another openSU, or the one a GOG, Epic
/// or added game is matched to; nothing for any other game.
[[nodiscard]] std::optional<std::uint32_t> steamAppOf(const Game& game);

/// What `game` keeps its settings, controls and chosen cover under.
[[nodiscard]] inline const std::string& dataId(const Game& game) {
    return game.sharedId.empty() ? game.id : game.sharedId;
}

/// The name `game`'s source gave it, whatever the player renamed it (`applyNamePicks`).
[[nodiscard]] inline const std::string& sourceTitleOf(const Game& game) {
    return game.sourceTitle.empty() ? game.title : game.sourceTitle;
}

/// Whether playing `game` streams it from the openSU it is installed on (remote play) rather
/// than starting it here; every Play of such a game shows the stream icon.
[[nodiscard]] inline bool playsStreamed(const Game& game) noexcept {
    return game.source == Source::Remote;
}

/// Whether `game` is installed, and on which openSU when that is another.
[[nodiscard]] inline std::string installText(const Game& game) {
    if (!game.installed) {
        return "Not installed";
    }
    return playsStreamed(game) && !game.hostName.empty() ? "Installed on " + game.hostName
                                                         : "Installed";
}

/// Whether `game` is another openSU's and runs there now: its listing says since when, or names who
/// plays it. A player whose profile is not linked with the host's is not named.
[[nodiscard]] inline bool runsOnItsHost(const Game& game) noexcept {
    return game.source == Source::Remote &&
           (game.runningSince.has_value() || !game.playingAs.empty());
}

/// Whether `game` starts through the Steam client (`steam -applaunch`) rather than its own
/// command; fumarole runs its installs itself.
[[nodiscard]] inline bool startsThroughSteam(const Game& game) noexcept {
    return game.source == Source::Steam && !game.fromFumarole;
}

} // namespace opensu::library