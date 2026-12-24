// downloads_board — every download openSU knows of as one list, the Downloads page's model:
// Steam's queue (its own auto-updates included), the store install, update or uninstall that runs
// (Epic, GOG, Steam's installer; a Steam update joins Steam's queue row), the emulator, core or
// shader pack download, the Wine runner download (GE-Proton, umu-launcher), the copies taken from
// paired openSUs (`LanRoms`) and the installs asked of them (`InstallElsewhere`), the arcade cores'
// romset lists (`library::roms::RomsetLists`), and the installs, updates and uninstalls waiting in
// `Installs`' queue and the emulator and core downloads waiting in `EmulatorDownloads`' queue, each
// with Remove. Each frame the sources' state goes in and one row per download comes out, with its
// state, progress and the actions its owner supports, and a game's a way to its page. A download
// that ended stays listed until openSU quits. Pure; no UI and no threads.
#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "installs.hpp"
#include "library/game.hpp"
#include "steam/downloads.hpp"

namespace opensu::app {

/// `Tool`: what Steam lists as a tool (Proton, a Steam Linux Runtime, the redistributables).
/// `WineRunner`: GE-Proton or umu-launcher, which openSU installs for Windows games.
/// `LanCopy`: a game, ROM or BIOS file copied from a paired openSU.
/// `LanInstall`: a game a paired openSU installs there because this one asked.
/// `Workshop`: a game's Steam Workshop items.
enum class DownloadKind : std::uint8_t {
    Game,
    Tool,
    Emulator,
    Core,
    ShaderPack,
    OverlayArt,
    RomsetList,
    WineRunner,
    LanCopy,
    LanInstall,
    Workshop
};

enum class DownloadState : std::uint8_t {
    Queued,
    Downloading,
    Paused,
    /// Past the transfer: Steam verifying or writing, an emulator being checked and switched to.
    Installing,
    Finished,
    Failed,
    Cancelled,
    /// A store game being removed; it has no buttons.
    Uninstalling,
    Uninstalled,
};

enum class DownloadAction : std::uint8_t {
    /// A job openSU runs, which keeps what is on disk; or Steam's queue as a whole, as Steam's own
    /// pause and resume button.
    Pause,
    Resume,
    /// Starts a waiting Steam download now.
    MoveToTop,
    MoveUp,
    MoveDown,
    /// Takes a Steam download, or a job waiting in openSU's own queue, off its queue.
    Remove,
    /// Ends an install or emulator download openSU runs, deleting what it downloaded.
    Cancel,
    /// Opens the page of the game the row downloads.
    OpenGame,
};

/// One download as the page lists it.
struct DownloadRow {
    /// `steam:<app id>`, `epic:<app name>`, `gog:<id>`, `emulator:<id>`, `wine:<id>`,
    /// `romsets:<core id>`, `update:<id>`, `peer:<import id>`, `on:<device id>:<game id>`,
    /// `workshop:<app id>`: stable across frames.
    std::string key{};
    /// The store, for a game; nothing for an emulator or a core.
    std::optional<library::Source> store{};
    DownloadKind kind{DownloadKind::Game};
    /// The owner's id: the app id, the emulator's catalog id.
    std::string id{};
    std::string title{};
    DownloadState state{DownloadState::Queued};
    /// An update rather than a first install: Steam says so of its active download, and an update
    /// openSU runs is one.
    bool update{false};
    /// A check of an install's files, which fetches what is wrong.
    bool verify{false};
    /// 0 to 1, when the owner measures it.
    std::optional<double> fraction{};
    /// Bytes moved and to move; 0 when the owner does not say.
    std::uint64_t bytesDone{0};
    std::uint64_t bytesTotal{0};
    std::optional<std::uint64_t> bytesPerSecond{};
    std::optional<int> secondsLeft{};
    /// The owner's own line: an install's stage, or why it failed.
    std::string detail{};
    /// The paired openSU a copy or an install's files come from, or that installs the game.
    std::string from{};
    /// Steam lists it, at this place of its queue (0 is the head, -1 out of the queue).
    bool inSteamQueue{false};
    int queueIndex{-1};
    /// No queued Steam download comes after it.
    bool lastInQueue{false};
    /// A game the library lists, so its page can be opened.
    bool inLibrary{false};
    /// Waiting in openSU's own queue (`Installs` or `EmulatorDownloads`) for the jobs before it.
    bool waiting{false};
    /// Paused by the player in openSU (`Installs`).
    bool held{false};
    /// Its owner can pause it.
    bool pausable{false};

    bool operator==(const DownloadRow&) const = default;
};

/// How far the row is in whole percent, rounded down; nothing when its owner does not measure it.
[[nodiscard]] std::optional<int> percentOf(const DownloadRow& row);
/// What the row's owner lets the player do with it now.
[[nodiscard]] std::vector<DownloadAction> actionsFor(const DownloadRow& row);
[[nodiscard]] std::string_view label(DownloadAction action) noexcept;
[[nodiscard]] std::string_view label(DownloadState state) noexcept;
/// `queued`, `downloading` and so on, for the control channel.
[[nodiscard]] std::string_view spelling(DownloadState state) noexcept;
/// Whether the download is over.
[[nodiscard]] bool ended(DownloadState state) noexcept;
/// The row key of emulator, core or pack `id`'s download ("emulator:<id>").
[[nodiscard]] std::string emulatorDownloadKey(const std::string& id);
/// The row key of the install `id` on a paired openSU ("on:<device id>:<game id>").
[[nodiscard]] std::string elsewhereKey(const std::string& id);

/// The emulator, core, shader pack or Wine runner downloading now.
struct EmulatorLook {
    std::string id{};
    std::string name{};
    DownloadKind kind{DownloadKind::Emulator};
    std::uint64_t received{0};
    /// 0 until the size is known.
    std::uint64_t total{0};
    /// The player paused it.
    bool paused{false};
};

/// One arcade core's romset list fetch, as `RomsetLists` has it.
struct RomsetListLook {
    /// The core's catalog id and name.
    std::string id{};
    std::string name{};
    /// Queued, Downloading, Finished or Failed.
    DownloadState state{DownloadState::Queued};
    std::uint64_t received{0};
    /// 0 until the size is known.
    std::uint64_t total{0};
    /// Why it failed and when it is tried again.
    std::string detail{};
};

/// One copy from a paired openSU, as `LanRoms` has it, one install on one, as
/// `InstallElsewhere` has it, or one game's Workshop items, as `WorkshopService` has them.
struct CopyLook {
    /// `LanCopy`, `LanInstall` or `Workshop`.
    DownloadKind kind{DownloadKind::LanCopy};
    /// The import's id, the device's and the game's, or the Steam app, which Cancel names.
    std::string id{};
    std::string title{};
    std::string from{};
    /// Queued, Downloading, Paused (waiting for the host), Installing (checking or taking over),
    /// Finished or Failed.
    DownloadState state{DownloadState::Queued};
    std::uint64_t done{0};
    std::uint64_t total{0};
    /// How far it is where its bytes are not known.
    std::optional<double> fraction{};
    std::optional<std::uint64_t> bytesPerSecond{};
    std::optional<int> secondsLeft{};
    /// Why it waits or failed.
    std::string detail{};
};

/// An emulator, core or pack download waiting for the one before it.
struct WaitingLook {
    std::string id{};
    std::string name{};
    DownloadKind kind{DownloadKind::Emulator};
};

/// How the last emulator, core, shader pack or Wine runner download ended.
struct EmulatorEnd {
    /// Counts ends, so one is applied once.
    std::uint64_t serial{0};
    std::string id{};
    std::string name{};
    DownloadKind kind{DownloadKind::Emulator};
    DownloadState state{DownloadState::Finished};
    std::string text{};
};

class DownloadsBoard {
  public:
    /// A game's title by its store and the store's id; empty when the library has none. Asked every
    /// update, so a title the library gains later replaces Steam's name or the fallback.
    using TitleOf = std::function<std::string(library::Source, const std::string&)>;

    /// One frame's look at every source.
    struct Sources {
        /// When they were looked at, which a rate its owner does not give is measured by.
        std::chrono::steady_clock::time_point now{};
        /// Steam can be asked; its queue below is current.
        bool steamReady{false};
        std::vector<steam::Download> steam{};
        std::optional<Installs::Status> install{};
        std::optional<EmulatorLook> emulator{};
        std::optional<EmulatorEnd> emulatorEnded{};
        std::optional<EmulatorLook> runner{};
        std::optional<EmulatorEnd> runnerEnded{};
        std::vector<RomsetListLook> romsetLists{};
        /// Every copy, every install on a paired openSU and every game's Workshop items asked for
        /// this run; one gone while live was cancelled.
        std::vector<CopyLook> copies{};
        /// The jobs waiting in `Installs`' queue, in order.
        std::vector<Installs::Waiting> installsWaiting{};
        /// The jobs the player paused.
        std::vector<Installs::Paused> installsPaused{};
        /// The downloads waiting in `EmulatorDownloads`' queue, in order.
        std::vector<WaitingLook> emulatorsWaiting{};
    };

    explicit DownloadsBoard(TitleOf titles) : titles_{std::move(titles)} {
    }

    /// Merges the sources into the rows.
    void update(const Sources& sources);

    /// Live downloads first (downloading, paused, then queued in Steam's order), then the ended
    /// ones, latest first.
    [[nodiscard]] const std::vector<DownloadRow>& rows() const noexcept {
        return rows_;
    }
    [[nodiscard]] const DownloadRow* find(std::string_view key) const;
    /// Whether game `id` is on its way: its first install is queued, downloading or installing.
    [[nodiscard]] bool installing(std::string_view id) const;
    /// Whether game `id`'s update is queued, downloading or installing.
    [[nodiscard]] bool updating(std::string_view id) const;
    /// Whether `id`'s files are being verified now.
    [[nodiscard]] bool verifying(std::string_view id) const;
    /// A game's install, update or check under way, as its own button shows it.
    struct GameJob {
        bool update{false};
        bool verify{false};
        /// `figure`.
        std::string figure;
        /// `amounts`.
        std::string amounts{};
        /// In whole percent; 0 until it is measured.
        int percent{0};

        bool operator==(const GameJob&) const = default;
    };
    using GameJobs = std::map<std::string, GameJob, std::less<>>;
    /// Every one there is, by the game's id.
    [[nodiscard]] GameJobs gameJobs() const;
    /// What a game's own button shows of the job on row `key`: "Queued" while it waits, "Paused",
    /// its percent once measured, else nothing.
    [[nodiscard]] std::string figure(std::string_view key) const;
    /// What row `key` has moved and how long it has left, "512.0 MB of 3.5 GB  ·  3 min left",
    /// and the paired openSU a game's files come from ("  ·  from Desk"); empty while its owner
    /// says neither.
    [[nodiscard]] std::string amounts(std::string_view key) const;
    /// Row `key`'s `figure` while its download is queued, downloading, paused or installing;
    /// nothing once it is over or when there is no such row.
    [[nodiscard]] std::optional<std::string> progress(std::string_view key) const;

    /// The player took the Steam download `key` off the queue: it leaves the list now and is not
    /// listed again while Steam still reports it.
    void removed(const std::string& key);

    /// Takes every ended download off the list; one that runs and ends again comes back.
    void clearEnded();
    /// Whether any listed download has ended.
    [[nodiscard]] bool anyEnded() const;

  private:
    /// The rate of a download whose owner gives none, from the bytes it has moved since `since`.
    struct Pace {
        std::chrono::steady_clock::time_point since;
        std::uint64_t bytes{0};
        std::optional<double> perSecond;
    };
    struct Entry {
        DownloadRow row;
        /// When it was first seen and when it ended, in updates.
        std::uint64_t seen{0};
        std::uint64_t endedAt{0};
        /// The end the player cleared from the list: `endedAt` then, plus one so 0 means none.
        std::uint64_t clearedEnd{0};
        /// The install or emulator end already applied.
        std::uint64_t endSerial{0};
        bool live{false};
        std::optional<Pace> pace;
    };

    /// The entry for `key`, made when missing.
    Entry& entry(const std::string& key);
    void applyInstall(const Installs::Status& install, std::set<std::string>& live);
    void applySteam(const std::vector<steam::Download>& queue, std::set<std::string>& live);
    /// The library's title, else Steam's name, else the app id.
    [[nodiscard]] std::string steamTitle(const steam::Download& download) const;
    /// The emulator or Wine runner download running now and the last one's end, keyed by `key`.
    void applyDownload(const std::optional<EmulatorLook>& running,
                       const std::optional<EmulatorEnd>& end,
                       const std::function<std::string(const std::string&)>& key,
                       std::set<std::string>& live);
    void applyRomsetLists(const std::vector<RomsetListLook>& lists, std::set<std::string>& live);
    void applyCopies(const std::vector<CopyLook>& copies, std::set<std::string>& live);
    /// Lists the jobs and downloads waiting in openSU's own queues.
    void applyWaiting(const Sources& sources, std::set<std::string>& live);
    /// Lists the jobs the player paused.
    void applyPaused(const std::vector<Installs::Paused>& jobs, std::set<std::string>& live);
    /// Works out the rate and the time left of the downloads whose owner gives neither.
    void measure(std::chrono::steady_clock::time_point now);
    /// Marks the game rows whose game the library lists.
    void markLibraryGames();
    /// Settles what was live and is gone now.
    void settle(const std::set<std::string>& live, bool steamReady);
    void order();

    TitleOf titles_;
    std::map<std::string, Entry, std::less<>> entries_;
    /// Steam downloads the player removed that Steam may still list for a moment.
    std::set<std::string, std::less<>> removed_;
    std::vector<DownloadRow> rows_;
    std::uint64_t tick_{0};
};

} // namespace opensu::app
