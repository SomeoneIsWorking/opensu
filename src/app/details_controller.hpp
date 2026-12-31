// details_controller — a game's details page and what its rows do: play or install the game,
// each store copy from its own button, update it, pick its emulator, open its settings
// (`LayeredEditor`), download the emulator it is missing, give a Windows install its own Wine
// prefix or the shared one, add it to Home or remove it, hide it, uninstall it (asking first),
// rename, change the file of or remove a game the player added
// (`OwnGamesController`), choose its cover, open its button mapping, copy its saves between
// emulators (`SaveCopyController`), sync them with paired openSUs (`SharedSaves`), say where
// Save and close left it and Start fresh without that (asking first), go back. Opens for the
// focused game and keeps what it shows current while the library changes under it.
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "emulator_downloads.hpp"
#include "game_settings.hpp"
#include "launch_request.hpp"
#include "library/game.hpp"
#include "observe/follows.hpp"
#include "observe/observable.hpp"
#include "port_session.hpp"
#include "preferences.hpp"
#include "retro/resume_file.hpp"
#include "shared_saves.hpp"
#include "ui/game_details.hpp"
#include "ui/row_widgets.hpp"
#include "ui/screen_stack.hpp"
#include "uninstall_prompt.hpp"
#include "update_request.hpp"

namespace opensu::app {

class DetailsController final : public ui::RowActions {
  public:
    /// What the rows do, in the shell app's terms.
    struct Hooks {
        /// The game the grid has focused, or null when none.
        std::function<const library::Game*()> focused;
        /// The game with this id, or the tile of its title, as the grid shows it now, or nothing
        /// when it is gone.
        std::function<std::optional<library::Game>(const std::string& id)> find;
        /// The library's game with this id, whatever the grid shows, or nothing when it is gone.
        std::function<std::optional<library::Game>(const std::string& id)> owned;
        /// Launches `game`, or installs it.
        std::function<void(const library::Game& game)> launch;
        /// Plays `game`, which runs on another openSU, from `seat` there.
        std::function<void(const library::Game& game, RemoteSeat seat)> sit;
        /// Whether `game` is suspended here.
        std::function<bool(const library::Game& game)> suspended;
        /// Asks whether to close `game`, suspended here or on another openSU.
        std::function<void(const library::Game& game)> askToClose;
        /// Hides or shows `game`.
        std::function<void(const library::Game& game, bool hidden)> setHidden;
        /// Whether `game` is on Home.
        std::function<bool(const library::Game& game)> onHome;
        /// Whether `game`, running on another openSU, has a seat of the profile played here.
        std::function<bool(const library::Game& game)> continues;
        /// Puts `game` on Home or takes it off.
        std::function<void(const library::Game& game, bool on)> setOnHome;
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// Opens `game`'s button mapping over the page.
        std::function<void(const library::Game& game)> controls;
        /// Opens `game`'s settings over the page, with `rows` in their categories.
        std::function<void(const library::Game& game,
                           std::function<std::vector<ui::SettingsCategory>()> rows)>
            openGameSettings;
        /// The labels of what `game` changes from every game; nothing when it has nothing to set.
        std::function<std::optional<std::vector<std::string>>(const library::Game& game)>
            gameSettings;
        /// Opens "Choose artwork" for `game` over the page.
        std::function<void(const library::Game& game)> chooseArtwork;
        /// A game the player added: asks for its new title, its new file, or whether to remove it.
        std::function<void(const library::Game& game)> rename;
        std::function<void(const library::Game& game)> changeFile;
        std::function<void(const library::Game& game)> remove;
        /// Asks what to add to `game`'s command.
        std::function<void(const library::Game& game)> launchOptions;
        /// Whether game `id`'s cover is downloading or being fitted.
        std::function<bool(const std::string& id)> artDownloading;
        /// Opens Match a different game for a game the player added.
        std::function<void(const library::Game& game)> matchGame;
        /// Reads `game`'s saves again off the frame, for the Copy saves row and the shared saves'
        /// fact.
        std::function<void(const library::Game& game)> readSaves;
        /// The emulators keeping a save of `game`, as Copy saves reads them; empty for no row.
        std::function<std::string(const library::Game& game)> copySavesOffer;
        /// Opens Copy saves for `game` over the page.
        std::function<void(const library::Game& game)> copySaves;
        /// How `game`'s saves stand with the openSUs sharing them, and the row that syncs
        /// them.
        std::function<SharedSaves::View(const library::Game& game)> sharedSaves;
        /// That row: syncs now, or asks which save to keep.
        std::function<void(const library::Game& game)> syncSaves;
        /// The header of the resume state Save and close left of `game`, or of a fan port that
        /// suspended itself; or nothing.
        std::function<std::optional<retro::ResumeHeader>(const library::Game& game)> resume;
        /// Throws that state away: empty when it is gone, else why not.
        std::function<std::string(const library::Game& game)> startFresh;
        /// The paired openSUs a linked game can be played with now.
        std::function<std::vector<ui::GameSettingsView::Partner>()> partners;
        /// Asks the paired openSU `peerId` to play `game` linked.
        std::function<void(const library::Game& game, const std::string& peerId)> playWith;
        /// Offers `game` to a friend over the internet.
        std::function<void(const library::Game& game)> playOnline;
        /// The versions with rows of their own on `game`'s page, top first; empty for a page of
        /// `game` alone.
        std::function<std::vector<library::Game>(const library::Game& game)> copies;
        /// How far `game`'s install or download is ("42%", empty before it is measured); nothing
        /// when none runs.
        std::function<std::optional<std::string>(const library::Game& game)> installing;
        /// What `game`'s install or update has moved and has left; empty while none runs.
        std::function<std::string(const library::Game& game)> transfer;
        /// How far `game`'s update is, as `installing`; nothing when none runs.
        std::function<std::optional<std::string>(const library::Game& game)> updating;
        /// How far the check of `game`'s files is, as `installing`; nothing when none runs.
        std::function<std::optional<std::string>(const library::Game& game)> verifying;
        /// Copies `game`, a paired host's game, to this device.
        std::function<void(const library::Game& game)> copyHere;
        /// Whether `game` can be copied here and how that stands: nothing when it cannot, empty
        /// while no copy runs.
        std::function<std::optional<std::string>(const library::Game& game)> copyState;
        /// Plays `game`, a paired host's game, here from its files there.
        std::function<void(const library::Game& game)> playFromHost;
        /// Whether `game` can be played so and how that stands: nothing when it cannot, empty
        /// while it is not.
        std::function<std::optional<std::string>(const library::Game& game)> fromHostState;
        /// `game`'s installs on paired devices, on offer or under way.
        std::function<std::vector<ui::ElsewhereInstall>(const library::Game& game)> elsewhere;
        /// Installs `game` on the paired device `deviceId`, or shows how that goes; asks which one
        /// when it is empty.
        std::function<void(const library::Game& game, const std::string& deviceId)> installOn;
        /// Makes `version` its game's default and shows the library again.
        std::function<void(const library::Game& version)> makeDefault;
        /// The games `game` could be a port of, by title, likely ones first; and makes it a port of
        /// `title`, or of none when that is empty.
        std::function<std::vector<std::string>(const library::Game& game)> portCandidates;
        std::function<void(const library::Game& game, const std::string& title)> joinGame;
        /// Reads the entries in Applications again, as the page opens.
        std::function<void()> readAppEntries;
        /// How `game`'s entry in Applications starts it, in words, empty without one; nothing for
        /// no row.
        std::function<std::optional<std::string>(const library::Game& game)> appEntry;
        /// Asks how `game`'s entry starts it, or whether to remove it.
        std::function<void(const library::Game& game)> chooseAppEntry;
        /// Whether openSU shows `game`'s Steam Workshop, and opens it over the page.
        std::function<bool(const library::Game& game)> hasWorkshop;
        std::function<void(const library::Game& game)> openWorkshop;
        /// Whether `game` takes mods, and opens them over the page.
        std::function<bool(const library::Game& game)> hasMods;
        std::function<void(const library::Game& game)> openMods;
        /// How many of `game`'s achievements are unlocked, in words, nothing for no row; and opens
        /// them over the page.
        std::function<std::optional<std::string>(const library::Game& game)> achievements;
        std::function<void(const library::Game& game)> openAchievements;
        /// `Settings::throughFumarole` changed: Steam's games are listed again.
        std::function<void()> steamCopiesPicked;
        /// Whether `game`, a paired host's, is a Steam game this device could install once signed
        /// in to Steam; and starts that sign-in.
        std::function<bool(const library::Game& game)> needsSteamHere;
        std::function<void()> signInToSteam;
    };

    /// What the rows act on.
    struct Services {
        Preferences& preferences;
        GameSettings& gameSettings;
        PortSession& ports;
        EmulatorDownloads& downloads;
        UninstallPrompt& uninstall;
        UpdateRequest& update;
    };

    /// Where the page goes: the stack, the chrome it leaves room for and the pictures it shows.
    struct Place {
        gpu2d::ui::Navigator& navigator;
        const ui::Chrome& chrome;
        ui::ScreenImages& images;
    };

    DetailsController(Place place, audio::SdlSoundPlayer& sounds, Services services, Hooks hooks)
        : navigator_{place.navigator}, chrome_{place.chrome}, images_{place.images},
          sounds_{sounds}, preferences_{services.preferences}, gameSettings_{services.gameSettings},
          ports_{services.ports}, downloads_{services.downloads}, uninstall_{services.uninstall},
          update_{services.update}, hooks_{std::move(hooks)} {
    }

    /// Opens the page for the focused game; nothing when no game has focus.
    void open();
    /// What `game`'s Game settings holds besides its settings, as its page lists it; this
    /// controller acts on them, the page open or not.
    [[nodiscard]] std::vector<ui::SettingsCategory> settingsRowsOf(const library::Game& game) const;
    /// Those a running game's Game settings leaves out as well: its name, versions and files.
    [[nodiscard]] std::vector<ui::SettingsCategory>
    everySettingsRowOf(const library::Game& game) const;
    /// Closes the page and what is over it with iiSU's Close sound.
    void close();
    [[nodiscard]] bool isOpen() const;

    /// The games the page was last built for.
    struct Shown {
        library::Game game;
        /// The versions with rows of their own, in the order shown.
        std::vector<library::Game> copies;

        /// What `read` gives for the game, then for each copy.
        template <typename Read> [[nodiscard]] auto each(Read read) const {
            std::vector<std::invoke_result_t<Read&, const library::Game&>> all;
            all.reserve(copies.size() + 1);
            all.push_back(read(game));
            for (const library::Game& copy : copies) {
                all.push_back(read(copy));
            }
            return all;
        }
    };
    /// Shows the game again at the next `service` after `value`, which its page reads, changes.
    template <typename T> void follow(const observe::Observable<T>& value) {
        follows_.add(value);
    }
    /// The same for a `value` that changes often or is mostly other games': only when `part`,
    /// what the page reads of it, is another.
    template <typename T, typename Part>
    void follow(const observe::Observable<T>& value, Part part) {
        follows_.add(value, [this, part = std::move(part)] {
            return part(shown_);
        });
    }
    /// Shows what changed since the last call, once for all of it; the page closes when its game
    /// is gone. Once a frame, after the owners of what it follows.
    void service();
    /// How far the download of the emulator `game` is missing is, as its row says; empty while
    /// it does not run.
    [[nodiscard]] std::string downloadOf(const library::Game& game) const;
    /// What the page shows; null while it is closed.
    [[nodiscard]] const ui::GameDetails* details() const;
    /// Whether the page, or a page of its own, has the row `id` for any copy of the game.
    [[nodiscard]] bool hasRow(std::string_view id) const;
    /// Counts each change to what the page shows.
    [[nodiscard]] std::uint64_t revision() const noexcept {
        return revision_;
    }
    /// Whether the page's cover is on its way, which its spinner shows.
    [[nodiscard]] bool artDownloading() const;
    /// Whether the page is headed by the wide picture: the player's choice, and the game has one.
    [[nodiscard]] bool headed() const;

    // What the page asks.
    /// The launch button of game `id`, the page's or a copy of it: Play or Install.
    void launch(const std::string& id);
    void run(const std::string& id, int step) override;
    void setLevel(const std::string& id, int level) override;
    void openPage(const std::string& id) override;

  private:
    /// Plays or installs `game`, or opens Downloads while it installs.
    void start(const library::Game& game);
    /// The page on the stack, or null.
    [[nodiscard]] const gpu2d::ui::Screen* page() const;
    [[nodiscard]] ui::GameDetails detailsOf(const Shown& shown) const;
    /// `game` with the copies its page has rows for.
    [[nodiscard]] Shown shownOf(const library::Game& game) const;
    /// Shows the game again as the grid has it now; the page closes when the game is gone.
    void refresh();
    /// Has the page show `game` as it is now, counting a change; returns what it shows.
    const ui::GameDetails& show(const library::Game& game);
    /// The game's emulator source, on a built-in core its video settings, and what the Game
    /// settings row reads when the game has anything to set.
    [[nodiscard]] ui::GameSettingsView settingsOf(const library::Game& game) const;
    /// What is under way on `game`, or on the build of it that it stands for.
    [[nodiscard]] ui::GameSettingsView jobsOf(const library::Game& game) const;
    /// The page's game as the grid shows it now; the page closes when it is gone.
    [[nodiscard]] std::optional<library::Game> current();
    /// The game a row or button names: the page's when `gameId` is empty, else that copy of it;
    /// nothing when it is gone.
    [[nodiscard]] std::optional<library::Game> rowGame(const std::string& gameId) const;
    /// The copies with a button, in the order the page opened with.
    [[nodiscard]] std::vector<library::Game> copiesOf(const library::Game& game) const;
    /// The options of each of `shown`'s versions that is a port with the SDK.
    [[nodiscard]] std::vector<ui::SettingsCategory> portRows(const Shown& shown) const;
    /// Closes what is over the open page and puts the focus on Play.
    void showPlay();
    /// Starts downloading the emulator `game` is missing, or cancels its download.
    void downloadEmulator(const library::Game& game);
    /// Moves a Windows install between its own Wine prefix and the shared one.
    void toggleOwnPrefix(const library::Game& game);
    /// Plays `game` from the other of Steam's and fumarole's copies.
    void toggleRunsThrough(const library::Game& game);
    /// Steps the way `game` starts, asking being the first.
    void stepStartsBy(const library::Game& game, int step);
    /// Lists the games `game` could be a port of over the page, and takes the one at `place`.
    void askPortOf(const library::Game& game);
    void pickPortOf(const library::Game& game, std::size_t place);
    /// Asks before uninstalling `game`, saying what goes, or says why it cannot be.
    void uninstall(const library::Game& game);

    gpu2d::ui::Navigator& navigator_;
    const ui::Chrome& chrome_;
    ui::ScreenImages& images_;
    audio::SdlSoundPlayer& sounds_;
    Preferences& preferences_;
    GameSettings& gameSettings_;
    PortSession& ports_;
    EmulatorDownloads& downloads_;
    UninstallPrompt& uninstall_;
    UpdateRequest& update_;
    Hooks hooks_;
    /// What the page shows, as last read.
    std::optional<ui::GameDetails> details_;
    Shown shown_;
    observe::Follows follows_;
    std::uint64_t revision_{0};
    /// The copies' ids as the page opened, or as Make default left them: buttons never swap
    /// under a pointer by themselves.
    std::vector<std::string> openOrder_;
    /// What Port of lists: no game, then the candidates.
    std::vector<ui::SettingsRow> portRows_;
};

} // namespace opensu::app
