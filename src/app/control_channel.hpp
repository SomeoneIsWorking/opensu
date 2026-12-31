// control — the loopback HTTP control channel.
//
// It is how an automated run drives the shell: input, state, and frames,
// without a controller and without a compositor in the way. The shell is the
// product; this is a lens onto it, so it owns routes and nothing else, and
// every action it can take is one a controller could also take.
//
// Two things it deliberately cannot do. It never names a file to read or write:
// frames come back as bytes over the response. And it never draws: the OpenGL
// context belongs to the main loop, so a frame request is handed across and
// answered there.
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "gamepad/event.hpp"
#include "gpu2d/image/bitmap.hpp"
#include "input/key_names.hpp"
#include "input/last_device.hpp"
#include "lucent/http.h"
#include "sign_in.hpp"

namespace opensu::app {

/// One download as `/state` lists it.
struct DownloadLine {
    std::string key{};
    std::string title{};
    std::string source{};
    /// queued, downloading, paused, installing, finished, failed or cancelled.
    std::string state{};
    std::optional<int> percent{};
    /// The page's figures: bytes and rate, or why it failed.
    std::string figures{};

    bool operator==(const DownloadLine&) const = default;
};

/// One window a Wine game shows inside openSU's on macOS, lowest first.
struct GameWindowLine {
    std::string program{};
    std::string title{};
    /// "normal", "dialog" or "popup".
    std::string kind{};
    std::size_t width{0};
    std::size_t height{0};
    /// It fills the screen; the others keep their places beside it.
    bool main{false};
    bool operator==(const GameWindowLine&) const = default;
};

/// One install asked of a paired device as `/state` lists it.
struct ElsewhereLine {
    /// The device's name and the game's id there.
    std::string device{};
    std::string game{};
    std::string title{};
    /// `lan::wire::InstallStage`'s keys: asked, queued, downloading, paused, installing, licence,
    /// finished, failed or cancelled.
    std::string state{};
    std::optional<int> percent{};
    /// The device's own line, or why it failed.
    std::string note{};
    /// The device can't be reached now.
    bool away{false};

    bool operator==(const ElsewhereLine&) const = default;
};

/// One paired device in reach that lets this one install games there.
struct InstallerLine {
    std::string device{};
    /// How many games it could install; nothing until it listed them.
    std::optional<std::size_t> games{};

    bool operator==(const InstallerLine&) const = default;
};

/// The shell's state as of the last frame, published so any thread can read it.
struct ShellSnapshot {
    std::size_t games{0};
    std::size_t installed{0};
    /// Tiles near the canvas still showing the loading placeholder.
    std::size_t artworkPending{0};
    /// Pictures the open screens (details, cover picker, giveaways) asked for and still load.
    std::size_t imagesPending{0};
    /// The longest frame of the last second, in microseconds (`FrameTiming`).
    std::size_t worstFrameUs{0};
    /// The frames the loop drew since it started.
    std::size_t framesDrawn{0};
    std::size_t focusIndex{0};
    std::size_t page{0};
    std::size_t pageCount{1};
    std::string focusedId;
    std::string focusedTitle;
    /// The dock tab on screen: "home", "library" or "folder:<id>".
    std::string section{"home"};
    /// The dock's tabs in order, spelt as `section` is, joined by ",".
    std::string tabs{"home,library"};
    /// The interface style: "tiles", "showcase", "wall" or "split".
    std::string interfaceStyle{"tiles"};
    /// The text in the search panel, or the search still applied.
    std::string searchText;
    /// Whether the search panel is up.
    bool searchOpen{false};
    /// Whether a context menu is up.
    bool contextMenuOpen{false};
    /// Whether a game's details page is up.
    bool detailsOpen{false};
    /// Whether the Settings screen is up, and whether a folder chooser or its keyboard is over it.
    bool settingsOpen{false};
    bool folderPickerOpen{false};
    /// Whether the Settings screen is waiting for a new shortcut.
    bool capturingShortcut{false};
    /// Whether the Downloads page is open.
    bool downloadsOpen{false};
    /// The mapping editor's state (`ui::MappingPage::state`), empty while it is closed.
    std::string mapping;
    /// The mapping editor's focus (`ui::MappingPage::focusName`): an item's id, or a choice's
    /// label while picking.
    std::string mappingFocus;
    /// The mapping picker's tab shown (`ui::MappingPage::tabName`), empty without tabs.
    std::string mappingTab;
    /// The check screen's pad as games get it, then as it reads: the left stick's x and y, the
    /// right's, both triggers, twice over; empty when the screen is not open.
    std::string padCheck;
    /// The system volume as last read (0 to 100) and whether it is muted.
    std::size_t volumePercent{0};
    bool volumeMuted{false};
    /// Whether the volume display is up.
    bool volumeShown{false};
    /// The empty shelf shows the spinner of a library still loading.
    bool libraryLoading{false};
    /// Whether the shell follows a pointer (a mouse, a trackpad or a finger led last), which
    /// "keyboard" alone does not tell from the keys.
    bool pointing{false};
    /// The modifier whose chord list is up ("guide"), or empty.
    std::string chordHint;
    /// The interface size in percent.
    std::size_t uiScale{100};
    /// Where the shell is, as the top bar's trail reads: "Library > GOG > Search \"had\"".
    std::string breadcrumb;
    /// iiSU's icon size level Library is laid out at.
    std::size_t iconSize{9};
    /// The open folder's key, else the section's.
    std::string shelf{"home"};
    /// Whether it shows without its folders.
    bool shelfFlat{false};
    std::string status;
    std::string toast;
    bool toastIsError{false};
    bool launching{false};
    /// Whether the shell has given the screen to a running game, as the loop applied it.
    bool inGame{false};
    std::vector<GameWindowLine> gameWindows{};
    /// Whether the home screen covers the running game, which keeps running behind it.
    bool libraryOverGame{false};
    /// The id of the game in front among those launched or running (`steam:504230`), empty for
    /// none.
    std::string gameId;
    /// Every game launched or running here, by id in the order they started, comma separated.
    std::string gameIds;
    /// The ids of the games suspended here, comma-separated.
    std::string suspended;
    /// Whether the Guide menu is open, over the home screen or a running game.
    bool guideMenuOpen{false};
    /// The button a swipe in from the left edge shows is up.
    bool edgeGuide{false};
    /// The interface toolkit's top screen (`settings`, a page's id, `dialog`, `choice`) and its
    /// focused widget; empty while none is open.
    std::string screen;
    std::string screenFocus;
    /// The question about a visual preset's missing parts, while it is up.
    std::string lookQuestion;
    /// Every download the Downloads page lists, in its order.
    std::vector<DownloadLine> downloads{};
    /// The installs asked of paired devices, and the devices that could take one.
    std::vector<ElsewhereLine> elsewhere{};
    std::vector<InstallerLine> installers{};
    /// The night light's temperature for now, and whether openSU shows it (its login
    /// session).
    std::size_t nightLightKelvin{0};
    bool nightLightShown{false};
    /// openSU turned the screen off (`ScreenOff`).
    bool screenOff{false};
    /// Whether LAN is on; it packs beside the bool above.
    bool lanOn{false};
    /// The Steam client's state: stopped, initializing, ready, failed or blocked.
    std::string steam{"stopped"};
    /// The launcher badges, as `steam=ready epic=failed`.
    std::string launchers;
    /// Which device gave the latest input (`input::name`): "pad", "keyboard" or "touch".
    std::string inputDevice{"pad"};
    /// How many other openSUs LAN finds and is paired with, and the code a pairing under way
    /// on either side shows.
    std::size_t lanSeen{0};
    std::size_t lanPaired{0};
    std::string lanCode;
    /// Where Play online stands, and in a hidden run the code on its screen.
    std::string onlineStep;
    std::string onlineCode;
    /// ROMs being imported from paired openSUs (`LanRoms::glance`); empty for none.
    std::string lanImport;
    /// The open details page's Saves fact, how its game's shared saves stand; empty for none.
    std::string lanSaves;
    /// The name of the profile played as, and how many profiles there are.
    std::string profile;
    std::size_t profiles{0};
    /// Remote play (`RemotePlay::Glance`): "", "asking", "waiting", "playing" or "hosting", with
    /// whom, and on the guest the round trip and what arrives each second; on the host how many
    /// guests play and whose ask to join waits for the player.
    std::string remotePlay;
    std::string remotePeer;
    std::size_t remoteGuests{0};
    std::size_t remoteHeld{0};
    std::string remoteAsk;
    std::size_t remoteRoundTripUs{0};
    std::size_t remoteBytesPerSecond{0};
    /// On a guest, how the host's frames and sound came (`GuestVideo`, `GuestAudio`); on a host
    /// each guest's link.
    std::string remoteVideo;
    std::string remoteAudio;
};

/// Which picture a frame request wants: the drawn shell (`/frame.png`), or remote play's newest
/// picture (`/remote/frame.png`): on a host the frame it sent last, on a guest the one it decoded
/// last.
enum class FrameKind : std::uint8_t {
    Shell,
    Remote,
};
/// A frame's pixels, and a remote picture's frame number (0 for the shell).
struct FramePixels {
    gpu2d::image::Bitmap pixels;
    std::uint32_t number{0};
};

/// A pointer event `POST /pointer` injects, in window pixels.
struct PointerInjection {
    /// A click is the left button down and up, a tap the same from a finger; down and up hold
    /// `button` across frames. A nudge is motion alone, `x` and `y` the mouse's counts, as a held
    /// pointer reports it. A finger's down, move and up are one finger held across frames.
    enum class Kind : std::uint8_t {
        Move,
        Click,
        Tap,
        Down,
        Up,
        Wheel,
        Nudge,
        FingerDown,
        FingerMove,
        FingerUp
    };
    enum class Button : std::uint8_t { Left, Middle, Right };
    Kind kind{Kind::Move};
    float x{};
    float y{};
    Button button{Button::Left};
    /// Wheel notches, positive away from the player.
    float wheel{};
    /// Sideways wheel notches, positive to the right.
    float sideways{};

    bool operator==(const PointerInjection&) const = default;
};

/// What `POST /record` asks for: the shell's frames written raw to `path` at `fps`.
struct RecordRequest {
    std::filesystem::path path;
    int fps{60};
};

/// A record begun: the size of its RGBA frames, their rate, and when the first one was due on the
/// system clock, in microseconds since the epoch, so records made side by side can be lined up.
struct RecordStarted {
    int width{};
    int height{};
    int fps{};
    std::int64_t startedMicros{};
};

/// What a record wrote once it ended.
struct RecordTotals {
    std::uint64_t frames{};
    /// Ticks that repeated the frame before because none was drawn in time.
    std::uint64_t repeated{};
    /// Why writing stopped early, if it did.
    std::string error;
};

/// A probe: something the shell is asked to do by name rather than through presses, done on the
/// main loop by the same code the player's buttons reach.
struct ControlCommand {
    enum class Kind : std::uint8_t {
        /// `argument` is a game, by id or title, as every game probe takes it: launch it as its
        /// details page's Play does.
        LaunchGame,
        /// `argument` is a game id: play it once the library lists it, openSU's window in front, as
        /// `--play` does.
        PlayGame,
        /// `argument` is the path of a game's program or shortcut, a ROM or a folder: add it,
        /// openSU's window in front, as `--add` does.
        AddGame,
        /// End the game in front as Guide › Close game does, without its question; with an
        /// `argument`, the running game of that id instead, as Now playing's Close does.
        CloseGame,
        /// `argument` is a running game's id: put it in front as Now playing's Resume does.
        FrontGame,
        /// `argument` is a running game's id: suspend it as Guide › Suspend game does.
        SuspendGame,
        /// Open the Friends screen as its tile does; with an `argument`, that friend's page over
        /// it.
        OpenFriends,
        /// Open the Giveaways screen as its tile does.
        OpenGiveaways,
        /// `argument` is a game id: open its details page.
        OpenDetails,
        /// `argument` is a game id: open its details page, then its Game settings.
        OpenGameSettings,
        /// `argument` is a game, then the details rows to pick in turn, ` > ` between them
        /// (`Dust > more > uninstall`): open its details page and pick each row as A on it does.
        DetailsRow,
        /// `argument` is a game, a setting key and a value, ` > ` between them
        /// (`Super Metroid > scaling.sharpness > 40`): keep it as the game's own, as its Game
        /// settings row does; `default` removes the game's own value.
        GameSetting,
        /// `argument` is the text: open the search with it typed.
        Search,
        /// Close the search, as Back on it does.
        SearchClose,
        /// `argument` is "Category" or "Category/Row", by id or label: open Settings there.
        OpenSettings,
        /// `argument` is "Tab" or "Tab/Row", by id or label: open Updates on that tab and, with a
        /// row, act on it as A does.
        OpenUpdates,
        /// Opens Get more themes, or the page of the theme it names.
        OpenThemes,
        /// `argument` is a widget id on the toolkit screen on top (`/state`'s `screenFocus` names
        /// them): focus it and press it, as A on it does.
        ScreenPick,
        /// `argument` is `download` or `not now`: answer the question about a visual preset's
        /// missing parts.
        LookAnswer,
        /// `argument` is a paired device by id or name and a game by id or title, ` > ` between
        /// them (`Fedora > I Am Fish`): install it there, as Install in its question does.
        InstallOn,
        /// The same `argument`: cancel that install, as its row in Downloads does.
        InstallOnCancel,
        /// `argument` is a paired device by id or name: open its Install games page.
        InstallGames,
        /// The settings as their file holds them.
        GetSettings,
        /// `argument` is a JSON object of settings keys: set them as the Settings screen would.
        SetSettings,
        /// `argument` is a row of Library's Add page by id (`set-up:steam`): pick it there.
        LibraryAdd,
        /// `argument` is a store's key (`steam`, `epic`): Configure on its Library tile.
        LibraryConfigure,
        /// `argument` is a row id on the integration wizard's page on top: pick it.
        WizardPick,
        /// `argument` is empty, a tab's number from 1, or `customize`: open Quick settings there.
        OpenQuickSettings,
        /// `argument` is a row id and a step (`system.powerProfile 1`): step that row of the open
        /// Quick settings, as Left or Right on it does.
        QuickRow,
        /// `argument` is a Guide menu row by id or label: open the menu and pick it.
        GuidePick,
        /// `argument` is text: type it on the open on-screen keyboard, as its keys would.
        KeyboardType,
        /// `argument` is a part of the open on-screen keyboard's settings (`toggle`, `smaller`,
        /// `larger`, `daisy`, `regular`): press it, as a tap on it does.
        KeyboardSettings,
        /// `argument` is `global`, `guide chords`, `emulator:<id>` or a game: open the mapping
        /// card on it, as its row in Settings › Devices › Buttons and shortcuts or the game's
        /// Controls row
        /// does.
        MappingOpen,
        /// `argument` is an item of the open mapping card (`button.r5`), then optionally ` > ` and
        /// a picker tab (`Keyboard keys`): A on the item, then that tab.
        MappingPick,
        /// `argument` is an address or words to search: open it in openSU's browser.
        BrowserOpen,
        /// Close openSU's browser.
        BrowserClose,
        /// `argument` is `gog` or `epic`: open the store's sign-in page, as its Library tile does.
        SignInStart,
        /// Search the web on the open Choose artwork: its image search, or the page `argument`
        /// names when it names one.
        CoversWeb,
        /// What a program asks the player for: the chooser as it stands.
        GetFileRequest,
        /// `argument` is a JSON object, one step on that chooser: `{"op": "enter", "path"}`, `pick`
        /// or `tick` (`path`), `name` (`name`), `filter` (`name`), `take` or `cancel`.
        AnswerFileRequest,
        /// The player's folders.
        GetFolders,
        /// `argument` is a JSON object, one change as the folder pages make it: `{"op": "create",
        /// "name", "parent"}`, `rename` (`id`, `name`), `icon` (`id`, `icon`), `parent` (`id`,
        /// `parent`), `delete` (`id`), `pin` or `unpin` (`id`: a tab or not), `add` or `take`
        /// (`id`,
        /// `game` by id or title).
        ChangeFolders,
        /// `argument` is a folder's id: show it open in Library, inside the folders above it.
        FolderOpen,
        /// `argument` is a row id on the folder page on top (`filterTag 3`,
        /// `folder-pick:<id>`): pick it as A on it does.
        FolderPick,
        ModsAdd,
        /// `argument` is a tile on the shelf showing (a game by id or title, or a folder by id or
        /// name), ` > `, and an entry of its menu by id or label: open the tile's menu on it and
        /// pick the entry.
        MenuPick,
        /// `argument` is a dock tab as `/state` spells it ("home", "library", "folder:<id>"):
        /// show it, as a Guide place does.
        TabShow,
        /// `argument` is a JSON object, `{"dim": s, "sleep": s}`, either left out: the idle delays
        /// of openSU's own session (`host::IdleSleep`) until it quits.
        IdleDelays,
        /// Turn the screen and the stick lights off, as the Guide's Screen off does, and on again.
        ScreenOff,
        ScreenOn,
    };
    Kind kind{Kind::CloseGame};
    std::string argument;
};

/// How a probe went: an HTTP status, and its JSON body (or the reason, for a refusal).
struct ControlAnswer {
    int status{200};
    std::string body{"{}"};
};

/// The longest `POST /input` may hold a button, so no injected button stays down for good.
inline constexpr std::chrono::milliseconds longestHold{10000};

/// What the control channel may ask the shell to do. Implemented by the shell,
/// so the channel holds no shell state and can be tested on its own.
class ControlTarget {
  public:
    virtual ~ControlTarget() = default;

    /// The shell's state. Callable from any thread.
    [[nodiscard]] virtual ShellSnapshot snapshot() const = 0;

    /// Types `text` as a physical keyboard would: through the window's event queue.
    virtual void typeText(std::string text) = 0;

    /// Puts `text` on the system clipboard, which Ctrl+V then reads as a player's paste does.
    virtual void setClipboard(std::string text) = 0;

    /// Queues `buttons` held together, as if from `device`: pressed in order, then released in
    /// reverse once `hold` has passed. One button is a tap; Guide then A is the Guide + A chord.
    /// With `stick`, the directions among them come from the left stick instead of the d-pad.
    virtual void inject(const std::vector<gamepad::Button>& buttons, input::Device device,
                        std::chrono::milliseconds hold, bool stick) = 0;

    /// Queues a key combination pressed and released on the keyboard: through the window's event
    /// queue, so a field being edited types it and anything else reads the shortcut table.
    virtual void injectKey(input::Combo combo) = 0;

    /// Queues a pointer event, routed as the mouse's would be.
    virtual void injectPointer(PointerInjection pointer) = 0;

    /// Caps what remote play's guest receives at `bitsPerSecond` (0 for none), as a slow link
    /// would; false, and nothing capped, outside a hidden run.
    [[nodiscard]] virtual bool capRemoteLink(std::uint64_t bitsPerSecond) = 0;
    /// Ends remote play as a guest, as the Guide's End remote play (or Leave game) does.
    virtual void endRemotePlay() = 0;

    /// The next frame of `kind`'s pixels, which the caller encodes off the main loop. Blocks
    /// until the main loop has drawn or read it, or fails if it cannot.
    [[nodiscard]] virtual bool captureFrame(FrameKind kind, FramePixels& frame) = 0;

    /// Starts writing every frame the shell draws to `request.path` as raw RGBA, one per tick of
    /// `request.fps` and the last repeated for a tick with none; nothing when a record runs
    /// already or no frame can be drawn. Blocks until the main loop has begun it.
    [[nodiscard]] virtual std::optional<RecordStarted> startRecord(RecordRequest request) = 0;

    /// Ends the record, its file closed: what it wrote, or nothing when none ran.
    [[nodiscard]] virtual std::optional<RecordTotals> stopRecord() = 0;

    /// Runs `command` on the main loop and waits for its answer; a 503 when the loop does not
    /// answer in time or another probe is waiting.
    [[nodiscard]] virtual ControlAnswer run(ControlCommand command) = 0;

    /// Asks the main loop to shut down cleanly.
    virtual void requestClose() = 0;

    /// Asks the main loop to read the library again and show `toast`. Callable from any thread.
    virtual void requestCatalogReload(std::string toast) = 0;
};

/// Owns the listener. Loopback only.
class ControlChannel {
  public:
    /// `token` is what every request but `GET /state` has to carry (`controlTokenHeader`), and a
    /// store's code unless `signIn` awaits one; empty where the channel asks for none. While
    /// `agentsAllowed`, asked on the listener's thread, says no, only the player's own ways in are
    /// answered (`playersOwn`).
    ControlChannel(ControlTarget& target, SignInService& signIn, std::uint16_t port,
                   std::string token = {}, std::function<bool()> agentsAllowed = {});
    ~ControlChannel();

    ControlChannel(const ControlChannel&) = delete;
    ControlChannel& operator=(const ControlChannel&) = delete;

    /// Binds the listener. False means the shell still runs without a channel,
    /// which is a logged error rather than a reason to refuse to start.
    bool start();

    void stop();

    [[nodiscard]] std::uint16_t port() const noexcept;

    /// Routes a request. Exposed so the routing is testable without a socket.
    [[nodiscard]] lucent::http::Response handle(const lucent::http::Request& request);

  private:
    /// `/signin/<store>` finishes a sign-in with the code in the body, `/signin/<store>/start`
    /// opens the store's sign-in page.
    [[nodiscard]] lucent::http::Response signIn(const lucent::http::Request& request);

    /// Whether `path` brings a store's code that openSU waits for.
    [[nodiscard]] bool awaited(std::string_view path) const;
    /// Whether anyone may ask `request`, token or not.
    [[nodiscard]] bool open(const lucent::http::Request& request) const;
    /// Whether `request` is one the player's own shortcuts and browser extension make: a game
    /// played or added from outside openSU, or a store's code it waits for.
    [[nodiscard]] bool playersOwn(const lucent::http::Request& request) const;

    ControlTarget& target_;
    SignInService& signIn_;
    std::string token_;
    std::function<bool()> agentsAllowed_;
    lucent::http::Server server_;
};

} // namespace opensu::app