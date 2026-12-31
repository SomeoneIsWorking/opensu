// app — composition. Owns the catalog, the controller reader and the drawn
// shell, and is the only place the two halves meet.
#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

#include "achievement_book.hpp"
#include "achievement_settings.hpp"
#include "achievement_watch.hpp"
#include "achievements_controller.hpp"
#include "agent_access.hpp"
#include "app_entry_controller.hpp"
#include "artwork/web_pictures.hpp"
#include "artwork_delivery.hpp"
#include "artwork_fetcher.hpp"
#include "artwork_settings.hpp"
#include "artwork_store.hpp"
#include "audio/sdl_sound_player.hpp"
#include "audio_devices.hpp"
#include "background_games.hpp"
#include "battery_warning.hpp"
#include "bluetooth_session.hpp"
#include "breadcrumb_trail.hpp"
#include "brightness_control.hpp"
#include "browser_pad.hpp"
#include "browser_shortcuts.hpp"
#include "busy_host.hpp"
#include "catalogue/downloads.hpp"
#include "close_asks.hpp"
#include "config/config.hpp"
#include "console_themes.hpp"
#include "context_menu_controller.hpp"
#include "control_bridge.hpp"
#include "control_channel.hpp"
#include "controller_roster.hpp"
#include "copy_places.hpp"
#include "details_controller.hpp"
#include "device/handheld.hpp"
#include "device_pages.hpp"
#include "devices_controller.hpp"
#include "download_hold.hpp"
#include "download_wait.hpp"
#include "downloads_controller.hpp"
#include "edge_touch.hpp"
#include "embed_socket.hpp"
#include "emulator_downloads.hpp"
#include "emulator_settings.hpp"
#include "file_request_controller.hpp"
#include "fileio/frame_record.hpp"
#include "focus_follow.hpp"
#include "frame_timing.hpp"
#include "friends_controller.hpp"
#include "friends_service.hpp"
#include "fumarole_sign_in.hpp"
#include "game_backdrop.hpp"
#include "game_launch.hpp"
#include "game_match_controller.hpp"
#include "game_mouse.hpp"
#include "game_page.hpp"
#include "game_presentation.hpp"
#include "game_screen.hpp"
#include "game_settings.hpp"
#include "game_typing.hpp"
#include "game_versions.hpp"
#include "gamepad/direction_repeat.hpp"
#include "gamepad/pad_source.hpp"
#include "giveaways/giveaway_board.hpp"
#include "giveaways_controller.hpp"
#include "given_files.hpp"
#include "given_port.hpp"
#include "guest_files.hpp"
#include "guide_menu_controller.hpp"
#include "hidden_game_sound.hpp"
#include "home_screen.hpp"
#include "home_shelf.hpp"
#include "host_files.hpp"
#include "host_services.hpp"
#include "hosted_input.hpp"
#include "hosted_picture.hpp"
#include "input/keyboard_bindings.hpp"
#include "install_elsewhere.hpp"
#include "install_games_controller.hpp"
#include "integration_options.hpp"
#include "integration_settings.hpp"
#include "integration_switch.hpp"
#include "integration_wizard.hpp"
#include "integrations_in_force.hpp"
#include "interface_sound_settings.hpp"
#include "interface_sounds.hpp"
#include "interface_theme_settings.hpp"
#include "job_questions.hpp"
#include "keyboard_pad.hpp"
#include "lan/remote_library.hpp"
#include "lan_drive.hpp"
#include "lan_login_asks.hpp"
#include "lan_netplay.hpp"
#include "lan_profiles.hpp"
#include "lan_roms.hpp"
#include "lan_service.hpp"
#include "lan_settings.hpp"
#include "launch/command.hpp"
#include "launch/handoff.hpp"
#include "launch/process_table.hpp"
#include "launch/process_tree.hpp"
#include "launch_mailbox.hpp"
#include "launch_options_prompt.hpp"
#include "launch_questions.hpp"
#include "launch_request.hpp"
#include "layered_editor.hpp"
#include "layered_settings.hpp"
#include "library/catalog.hpp"
#include "library/catalog_loader.hpp"
#include "library/epic.hpp"
#include "library/flatpak_watch.hpp"
#include "library/fumarole_installs.hpp"
#include "library/game_builds.hpp"
#include "library/game_folder.hpp"
#include "library/game_saves.hpp"
#include "library/linked_play.hpp"
#include "library/lossless_scaling.hpp"
#include "library/port_games.hpp"
#include "library/romset_convert.hpp"
#include "library/shelf.hpp"
#include "library/steam_copy_picks.hpp"
#include "library/steam_facts.hpp"
#include "library_additions.hpp"
#include "library_filters.hpp"
#include "link_keeper.hpp"
#include "listed_library.hpp"
#include "look_parts.hpp"
#include "loop_cost.hpp"
#include "loop_rest.hpp"
#include "lost_games.hpp"
#include "lucent/log.h"
#include "machine_status.hpp"
#include "mapping_editor.hpp"
#include "menu_music.hpp"
#include "message_notices.hpp"
#include "mods_controller.hpp"
#include "mouse_mode.hpp"
#include "netplay_run.hpp"
#include "night_light.hpp"
#include "notification_settings.hpp"
#include "now_playing_controller.hpp"
#include "observe/observable.hpp"
#include "offer_claim.hpp"
#include "online_achievements.hpp"
#include "online_play.hpp"
#include "opening_splash.hpp"
#include "own_games_controller.hpp"
#include "package_installer.hpp"
#include "pad_mouse.hpp"
#include "pad_owner.hpp"
#include "panel_flow.hpp"
#include "passed_asks.hpp"
#include "path_editor.hpp"
#include "peer_installs.hpp"
#include "play_wait.hpp"
#include "player_files.hpp"
#include "player_profiles.hpp"
#include "plugin/plugin_catalogue.hpp"
#include "plugin_service.hpp"
#include "plugin_settings.hpp"
#include "pointing_pads.hpp"
#include "polkit_prompt_controller.hpp"
#include "port_invites.hpp"
#include "port_online.hpp"
#include "preferences.hpp"
#include "prefix_updates.hpp"
#include "profile_settings.hpp"
#include "quick_settings_panel.hpp"
#include "remote_actions.hpp"
#include "remote_frame_gen.hpp"
#include "remote_input.hpp"
#include "remote_mouse.hpp"
#include "remote_picture.hpp"
#include "remote_play.hpp"
#include "remote_touch.hpp"
#include "retro/resume_file.hpp"
#include "retro_session.hpp"
#include "retroachievements_account.hpp"
#include "root_helper_words.hpp"
#include "root_install_controller.hpp"
#include "route_ask.hpp"
#include "runner_relay.hpp"
#include "save_copy_controller.hpp"
#include "save_sharing.hpp"
#include "screen_off.hpp"
#include "screen_resolution.hpp"
#include "screen_sound.hpp"
#include "screenshots.hpp"
#include "search_controller.hpp"
#include "secrets/secret.hpp"
#include "self_update.hpp"
#include "session_mode_words.hpp"
#include "settings_controller.hpp"
#include "setup_window_follow.hpp"
#include "shared_saves.hpp"
#include "shell_session.hpp"
#include "shell_window.hpp"
#include "shortcut_editor.hpp"
#include "shortcut_router.hpp"
#include "shortcut_settings.hpp"
#include "sign_in.hpp"
#include "stage_front.hpp"
#include "steam/client.hpp"
#include "steam_library_settings.hpp"
#include "steamgriddb_covers.hpp"
#include "theme/theme_catalogue.hpp"
#include "themes_controller.hpp"
#include "together_questions.hpp"
#include "trigger_follow.hpp"
#include "tv_controls.hpp"
#include "ui/message_text.hpp"
#include "ui/shell.hpp"
#include "ui/style_picker.hpp"
#include "uninstall_prompt.hpp"
#include "update_request.hpp"
#include "updates_controller.hpp"
#include "volume_control.hpp"
#include "web_browser.hpp"
#include "wifi_session.hpp"
#include "window_away.hpp"
#include "workshop_controller.hpp"
#include "workshop_launch.hpp"
#include "workshop_refresh.hpp"
#include "workshop_service.hpp"

namespace opensu::app {

/// What the shell needs from the host, so the shell can be drawn without a
/// running store client.
struct Settings {
    int width{1280};
    int height{800};
    /// Where the display's pixels per dp come from; the window adds whether it is hidden.
    display::ScaleSource scale;
    /// Where the loopback control channel listens. Zero asks for a free port.
    std::uint16_t controlPort{0};
    /// Where other openSUs on the LAN reach this one while LAN is on. Zero asks for a free
    /// port.
    std::uint16_t lanPort{0};
    /// Whether the control channel runs. It is how an automated run drives the
    /// shell, so it is on unless configuration turns it off.
    bool controlChannel{true};
    /// Whether its callers have to show the token only the player's account can read
    /// (`control_token.hpp`).
    bool guardsControl{false};
    /// The home grid's dashboard mode the environment set, before the player's and the theme's.
    std::optional<config::HomeMode> homeMode;
    /// The screen is taken for a television's, whatever SDL calls it.
    bool television{false};
    /// The window is never mapped and no pad is read, for maintainer runs and tests.
    bool hidden{false};
    /// openSU is the login session (`--session`), not an app on a desktop.
    bool loginSession{false};
    /// Whether `run` starts the Steam client, when a Steam install exists.
    bool startSteam{true};
    /// Whether the shell opens the session its games run in (`openShellSession`).
    bool opensSession{true};
    /// Whether the UI sounds open the audio device; a hidden run only with `--sound`.
    bool playSounds{true};
    /// Whether nobody may hear the games: a hidden run without `--sound` whose environment names
    /// no sink.
    bool silencesGames{false};
    /// The game to play once the library lists it (`--play`).
    std::optional<std::string> play{};
    /// The game, ROM or folder to add once the shell is up (`--add`).
    std::optional<std::string> add{};
};

/// The running shell.
class ShellApp final {
  public:
    /// `environment` outlives the app; it is what `config::read` returned at start.
    ShellApp(const Settings& settings, const config::Config& environment);

    /// Loads the library, then runs the window loop until it closes.
    int run();

    /// Renders one frame offscreen and writes it to `path`, behind a window that is never mapped.
    /// This is what makes the layout checkable from a test.
    bool renderToFile(const std::string& path, bool keyboardPrompts = false);

    /// The catalog as last read.
    [[nodiscard]] const std::vector<library::Game>& games() const noexcept {
        return library_.games();
    }

  private:
    /// Publishes state for the control channel, and serves any pending request.
    /// Main loop only.
    void publishSnapshot();
    void serviceControlRequests();
    /// The shell and what of the opening splash is left over it.
    void drawShell(ui::Canvas& canvas, const gpu2d::Surface& target);
    /// The next frame's pixels.
    [[nodiscard]] gpu2d::image::Bitmap capture();
    /// Begins or ends the control channel's record.
    void serviceRecord();
    /// Runs a control-channel probe (shell_probes.cpp).
    [[nodiscard]] ControlAnswer runProbe(const ControlCommand& command);
    /// The grid's tile of game `id` or a copy of it on the shelf shown now.
    [[nodiscard]] std::optional<std::size_t> tileOfGame(const std::string& id) const;
    /// The id of the game a probe names, by its id or its title (whole, else the one title that
    /// holds it, ignoring case); else why not, as the probe's refusal.
    [[nodiscard]] std::variant<std::string, ControlAnswer>
    probeGame(const std::string& named) const;
    /// Opens game `id`'s details page over its tile, searched for by its title when it is off the
    /// shelf shown now; else why not.
    [[nodiscard]] std::optional<ControlAnswer> openDetailsOf(const std::string& id);
    /// Opens the details page of the library's game `id` of `store`, from the Downloads page.
    void openGameOf(library::Source store, const std::string& id);
    /// Hands the record a frame when one is due. After the frame is presented.
    void recordFrame();
    void serviceRequests();

    /// Asks every store to list again; the listings reach the shell as they arrive.
    void reloadCatalog();
    /// The player's Refresh library: every store is asked anew, for games bought since too.
    void refreshLibrary();
    /// The player's ROM folders changed: the catalog reads them from now on.
    void libraryFoldersChanged();
    /// Keeps `folder` with the player's ROM folders, which the catalog reads from now on.
    void addRomFolder(const std::filesystem::path& folder);
    /// Takes the listings that arrived and shows them. Main loop only.
    void serviceCatalog();
    /// Lists every store and waits for all of them; for a still render only.
    void loadCatalogNow();
    /// The catalog of `stores`: the stores' providers, and the paired openSUs' games with LAN
    /// on.
    [[nodiscard]] library::Catalog catalogOf(const library::CatalogStores& stores);
    /// The files of the ROMs in the library.
    [[nodiscard]] std::vector<PluginInstallJob::LibraryFile> romFiles() const;
    void applyCatalog(library::CatalogSnapshot snapshot);
    /// Shows the chosen console art and asks the fetcher for what the store still wants.
    void requestArtwork();
    /// Puts the installs and updates under way on the games' tiles.
    void showInstallsOnTiles();
    void handleEvents(const std::vector<gamepad::Event>& events);
    /// Maps held keys onto the buttons they stand in for, so the keyboard reaches
    /// the same actions a controller does rather than a parallel set.
    void handleKeyboard();
    /// Notes the device of this frame's keys, which on a television may be a remote's.
    void noteKeys();
    /// OK and Menu on a TV remote.
    void handleRemote();
    /// OK held: lists what the screen in front does that a remote has no key for; on the keyboard,
    /// capitals, and on a mapping's list, its next tab.
    void openRemoteActions();
    /// Keyboard shortcuts pressed while a game has the keyboard (Shift+Tab is Guide).
    void handleGameKeys();
    /// Takes the pass's pad events and lets the screen go off or come back: a touch that only
    /// wakes it is dropped before anything but Swap screens acts on it.
    void followScreenOff();
    /// Pad events, noting the pad as the device in use.
    void handlePads();
    /// The window's pointer this frame. Main loop only.
    void handlePointer();
    /// Notes the pointer as the device in use and hands one frame of it to the navigator, which
    /// is the only way the pointer reaches the shell.
    void pointer(const PointerFrame& frame);
    /// A click on a launcher's badge in the top bar: the store's tile in Library.
    void selectLauncher(library::Source source);
    /// Opens the Downloads page in place of any other page.
    /// Opens Downloads, on game or download `key`'s row when it has one.
    void openDownloads(const std::string& key = {});
    /// Starts what failed again: `game`'s install, or the Wine it lacks.
    void downloadAgain(const library::Game& game);
    /// Installing on paired openSUs; null while LAN is off.
    [[nodiscard]] lan::RemoteInstalls* remoteInstalls();
    /// The devices paired over the LAN, as Devices lists them.
    [[nodiscard]] std::vector<DevicesController::PairedDevice> pairedDevices() const;
    /// The probes about installing on a paired openSU.
    [[nodiscard]] ControlAnswer runInstallProbe(const ControlCommand& command);
    /// Opens the page's layout, sort and filters over the shelf, as Select on Home does.
    void openShelfPanel();
    /// Shows the page without its folders, or with them again; the game in focus stays in focus.
    void toggleFlat();
    /// Whether the style lists the page's folders beside its tiles, so there is nothing to flatten.
    [[nodiscard]] bool foldersBeside() const;
    /// Opens the on-screen keyboard over the game running here, typing into it; refused with a
    /// toast saying why where it cannot.
    void openGameKeyboard();
    /// Whether a game has the player's input to itself and the shell shows nothing and serves
    /// nobody.
    [[nodiscard]] bool gameKeepsInput();
    /// A click on a level of the breadcrumb trail: go back to it.
    void activateCrumb(std::size_t index);
    /// A dock tab chosen, by a click or L1 and R1: moves along the dock to it.
    void clickSection(const library::Tab& tab);
    /// Moves along the dock to `tab` from wherever the dock stands.
    void moveToSection(const library::Tab& tab);
    /// A Guide place: `section`'s shelf, with the pages closed and out of any search or folder. The
    /// menu is still on the stack, so `clickSection`'s check would refuse.
    void goToSection(const library::Tab& tab);
    /// `folder`'s games, opened in Library from wherever the shell is.
    void goToFolder(const library::Folder& folder);
    void actOn(gamepad::Button button);
    /// B on Home: out of the search or the folder, else ESC opens the Guide menu.
    void backOnHome();
    /// Along Split's list, a letter or a screenful at once; nothing with a game in view or a page
    /// open.
    void leapOnHome(int by);
    /// Home, at the bottom of the navigator, and the chrome's hooks.
    void buildHome();
    /// L1 and R1 where the home style draws its own tabs: one step, Settings among them where it
    /// stands there.
    void stepSection(int by);
    /// Settings as the entry after the last tab: a step past its categories goes on to the tabs.
    void openSettingsFromTabs();
    /// Moves `delta` sections along the dock and shows the section's shelf, with iiSU's
    /// domino cue sized by what the section shows at once.
    void cycleSection(int delta);
    /// Launches `game` as `request` asks, or offers to install it; the request's profile's saves
    /// are synced with the openSUs sharing them first, and another openSU's game is
    /// asked of it; the game already running behind the library comes back instead. False when it
    /// was refused.
    bool launch(const library::Game& game, LaunchRequest request);
    /// A press on `game`'s Play or Install button.
    void playOrInstall(const library::Game& game);
    /// The rest of `launch` once its visual preset is settled: which way it starts.
    bool launchReady(const library::Game& game, LaunchRequest request);
    /// Starts `game` here and streams it to the friend at `way`; why it did not, or empty.
    std::string streamOnline(const library::Game& game, OnlineWay way);
    /// Plays the host's game `title` at `way` from here.
    void playOnline(const std::string& title, OnlineWay way);
    /// The rest of `launch` once its way is picked: its Workshop items on their way, its saves.
    bool launchRouted(const library::Game& game, LaunchRequest request);
    /// The rest of `launch` once the game can start: its saves synced, then started.
    bool launchWithSaves(const library::Game& game, LaunchRequest request);
    /// The Steam apps installed here through fumarole.
    [[nodiscard]] std::vector<std::uint32_t> fumaroleApps() const;
    /// Whether Steam is used through fumarole, which has the player's friends.
    [[nodiscard]] bool throughFumarole() const;
    /// Whether somebody can see what the interface shows.
    [[nodiscard]] bool seesInterface() const;
    /// The installed game here with this id.
    [[nodiscard]] std::optional<library::Game> localGame(const std::string& id) const;
    /// Starts `game` now as `request` asks with `saves` as its save folder; false when it was
    /// refused.
    bool startLaunch(const library::Game& game, LaunchRequest request,
                     const std::filesystem::path& saves);
    /// Starts a netplay session's `game` as the active profile with its saves in `saves`, never
    /// synced with the profile's; false when it was refused.
    bool launchSession(const library::Game& game, const std::filesystem::path& saves);
    /// The core options `game` would run with on the link core.
    [[nodiscard]] std::map<std::string, std::string>
    netplayOptionsOf(const library::Game& game) const;
    /// The BIOS files `game`'s built-in core boots from here.
    [[nodiscard]] std::vector<std::filesystem::path> netplayBiosOf(const library::Game& game) const;
    /// The folder `profile`'s games save in.
    [[nodiscard]] std::filesystem::path profileRunnerSaves(const std::string& profile) const;
    /// Abandons a launch whose game has not appeared yet, such as one waiting on a Steam update.
    void cancelLaunch();
    /// Where the active profile's resume state of ROM `game` is kept.
    [[nodiscard]] std::filesystem::path resumeFileOf(const library::Game& game) const;
    /// The header of the resume state Save and close left of `game` on the built-in runner.
    [[nodiscard]] std::optional<retro::ResumeHeader> resumeOf(const library::Game& game) const;
    /// Throws that state away for Start fresh: empty when it is gone, else why not.
    [[nodiscard]] std::string startFresh(const library::Game& game);
    /// Whether the running `game` can write down where it is and close, now.
    [[nodiscard]] bool suspendsItself(const library::Game& game) const;
    /// Has the game `id` running here suspend itself; false when it cannot.
    bool suspendGameHere(const std::string& id);
    /// Whether game `id` runs here and can suspend itself now.
    [[nodiscard]] bool suspendsHere(const std::string& id) const;
    /// The `device` the game `id` was played from went quiet: it suspends itself, else it closes.
    void lostByPlayer(const std::string& id, const std::string& device);
    void followSuspension(const PortSession::Suspension& suspension);
    /// Takes the library down from over the running game, which has the input again.
    void resumeGame();
    /// Marks the library's games with the player's default versions and shows it again.
    void applyVersions();
    /// Opens a console, a launcher or the combined library on its games.
    void openFolder(const library::Folder& folder);
    /// Focuses game `gameId` on the page shown, when it is there.
    void focusGame(const std::string& gameId);
    /// Shows the player's folder `id` open in Library, inside the folders above it, with the game
    /// `gameId` focused when it is there.
    void showPlayerFolder(const std::string& id, const std::string& gameId);
    /// Where `game` sits among the player's folders, for the tile menu.
    [[nodiscard]] FolderPlace folderPlace(const library::Game& game) const;
    /// The running game that `process` is one of.
    [[nodiscard]] std::optional<FileRequestController::Asker> askerOf(launch::ProcessId process);
    /// The control channel's probe of what a program asks the player for.
    [[nodiscard]] ControlAnswer fileRequest();
    /// The card that shows a game's request to the player here; null while none does.
    [[nodiscard]] PathCardOwner* fileRequestCard();
    [[nodiscard]] ControlAnswer answerFileRequest(const std::string& change);
    /// The control channel's folder probes.
    ControlAnswer changeFolders(const std::string& argument);
    ControlAnswer pickFromMenu(const std::string& argument);
    /// Gives the screen the style, layout, pin and icon size the preferences hold.
    void applyLayout();
    /// Takes the interface size and the resolution of the screen openSU shows on now, once it is
    /// another one.
    void sizeFor(SizedScreen shown);
    /// The tiles the grid shows, as lines of the search results.
    [[nodiscard]] std::vector<SearchResult> searchResults() const;
    /// The Settings categories and rows `text` names, as lines of the search results.
    /// Opens the search card on a menu alone.
    [[nodiscard]] OpenSearch openSearch();
    /// Focuses tile `index` and opens it.
    void openTile(std::size_t index);
    /// A on Home: what the style's focus does.
    void pressHome();
    /// Opens the focused tile: its folder, the giveaways or its details.
    void openFocusedTile();
    /// Hides or shows `game` everywhere, and keeps it.
    void setHidden(const library::Game& game, bool hidden);
    /// Plays as the profile `id` from now on: its saves are the ones games load, Copy saves copies
    /// and save sync shares. Refused while a game runs.
    void switchProfile(const std::string& id);
    /// Asks which profile plays, the active one focused, once there is more than one.
    void askProfile();
    /// Whether `item` is on Home; nothing for a tile that cannot be put there.
    [[nodiscard]] std::optional<bool> onHome(const library::ShelfItem& item) const;
    /// Puts `item` on Home or takes it off, and keeps it.
    void setOnHome(const library::ShelfItem& item, bool on);
    /// Notes that `game` was launched now, for the recently played sort.
    void recordLaunch(const library::Game& game);
    /// Gives the pads `game`'s Vibration strength, or Global's without one.
    void applyRumble(const library::Game* game);
    /// Which pad `game` is shown: what its emulator is bound to, or the player's choice for it.
    [[nodiscard]] gamepad::PadShown padShownFor(const library::Game& game) const;
    /// Feeds a physical keyboard's text into the focused text field: typed text, Backspace as
    /// Erase, Enter as Submit, Escape as Back, and Up and Down to move off the field.
    void typeIntoField(const input::TextInput& typed);
    /// Opens a store's sign-in page: in openSU's browser on its stage, which the pad then drives
    /// and which finishes the sign-in; without a stage in the player's own browser, off the loop.
    /// Empty when it opens, else why not, which the player is told too.
    std::string startSignIn(Store store);
    /// Finishes a sign-in with what its page ended on, off the loop.
    void finishSignIn(Store store, const std::string& reached);
    /// Runs `work`, which signs in to `store`, off the loop: the library is listed again once it
    /// has, else the player is told why not.
    void runSignIn(Store store, std::function<SignInResult()> work);
    /// Where the store sign-ins are kept here and looked for.
    [[nodiscard]] StoreSignIn::Options signInPlaces() const;
    /// Why there is no sign-in of `store` here to give a paired openSU, empty when there is one,
    /// and that sign-in (a secret). On the LAN listener's thread.
    [[nodiscard]] std::string missingLogin(lan::wire::LoginStore store) const;
    [[nodiscard]] std::optional<std::string> exportedLogin(lan::wire::LoginStore store,
                                                           std::string& why) const;
    /// The Steam client's state while Steam comes through it; none through fumarole or off.
    [[nodiscard]] std::optional<launch::SteamState> steamClientState() const;
    /// The stores in force that list nothing until they sign in.
    [[nodiscard]] std::vector<library::Source> unsignedStores() const;
    /// Whether `game` is a paired openSU's Steam game that this device has no copy of because it is
    /// not signed in to Steam.
    [[nodiscard]] bool needsSteamHere(const library::Game& game) const;
    /// Opens the sign-in of `source`, a store in force that lists nothing until it signs in.
    void signInTo(library::Source source);
    /// Signs the player in to or out of the plugin `source`'s account.
    void changePluginAccount(library::Source source, PluginAccountJob::Task task);
    /// Has the plugin of `offer`'s store take the player to its order.
    void orderOffer(const giveaways::Offer& offer);
    /// Tells how that went, and lists the plugin's games anew.
    void servicePluginAccount();
    /// Whether a menu cannot open now: a launch, a chooser, the search or a typed field has the
    /// buttons.
    [[nodiscard]] bool menusBlocked();
    /// Asks once for this openSU's root helper, back at home after a stream that went without it.
    void offerRootHelper();
    /// Ends the game in front from a menu.
    void closeRunningGame();
    /// Ends the running game `id` from a menu; false when no such game runs here.
    bool closeGameHere(const std::string& id, const std::string& why = {});
    /// Ends every game here, for openSU's close or a paired openSU that wants this device.
    void closeEveryGame();
    /// Puts the running game `id` in front and takes the library down from over it; false when no
    /// such game runs here.
    bool resumeGameHere(const std::string& id);
    /// Whether the loop goes on, `closeAsked` when the OS asked openSU to close: a close,
    /// from the OS, the Guide's Quit openSU or the control channel, ends the running game
    /// first and openSU once it is gone; a second one while it ends leaves at once.
    [[nodiscard]] bool stillOpen(bool closeAsked);
    /// The time a remote game's next picture is chosen by: its vblank while frames are generated
    /// here, else now.
    [[nodiscard]] std::chrono::steady_clock::time_point
    pictureVblank(std::chrono::nanoseconds refresh);
    /// Hands the shell the game's picture as it stands, a remote game's or the stage's, with all
    /// that lies over it.
    void followGamePicture();
    /// Notes when the game's next picture is due (`pictureDue_`), after `followGamePicture`.
    void followPictureDue();
    /// Whether `pictureDue_` has come.
    [[nodiscard]] bool pictureIsDue() const;
    /// Shows the game's next picture, where one is due by now; whether one was.
    bool takeGamePicture();
    /// Opens the stage's picture while it has the screen (`stageInFront`); false without a stage,
    /// outside it, or where it cannot be shown (logged once a game).
    bool followStagePicture();
    /// Whether the stage has the screen: a game runs there or Steam has the pads.
    [[nodiscard]] bool stageInFront() const;
    /// Whether the stage has the keyboard and mouse: its picture shows and no menu is up over a
    /// game.
    [[nodiscard]] bool stageHasControls();
    /// Sends the keys and pointer to the game on the stage, or lets go of them while a menu is up.
    void sendStageInput();
    /// Once a frame after the pads: the pads as the mouse of the game in front (`PadMouse`), while
    /// the game has the controls.
    void followPadMouse();
    /// Whether the game in front, here or remote, has the controls, no menu over it.
    [[nodiscard]] bool gameHasControls();
    /// Draws the pad's pointer over the stage's picture: the browser's, else the game's mouse.
    void showPadPointer();
    /// The mapping `game` plays with on this device: what would be the mouse is itself where a
    /// game's mouse cannot be moved.
    [[nodiscard]] input::ButtonMap playedMap(const library::Game& game) const;
    /// That mapping as a host applies it to the pad this openSU sends it.
    [[nodiscard]] stream::wire::PadMapping remoteMap(const library::Game& game) const;
    /// The game in front takes its mapping up again at once, as after a change to it.
    void replayMapping();
    /// Puts a game in mouse mode while its setup window is in front.
    void followSetupWindow();
    /// Turns the mouse mode of the game in front on or off.
    void chooseMouseMode(bool on);
    /// How a page in openSU's browser ends: with its run's result, or left without one.
    struct WebPageEnds {
        std::function<void(const std::string&)> reached{};
        std::function<void()> left{};
    };
    /// Opens `url` in openSU's browser for `run`, one of `ends` told of its end; false with
    /// `failure` when it cannot open.
    [[nodiscard]] bool openWebPage(const std::string& url, const BrowserRun& run, WebPageEnds ends,
                                   std::string& failure);
    /// Forgets the page's ends, telling the one it was left by.
    void leaveWebPage();
    /// A job's questions over this shell, their pages in openSU's browser.
    [[nodiscard]] JobQuestions::Hooks
    questionHooks(std::function<std::optional<InstallJob::Status>()> job,
                  std::function<void(std::string)> answer, std::function<void()> cancel);
    /// Opens a page in openSU's browser to pick a picture, for Choose artwork; empty where there is
    /// no browser.
    [[nodiscard]] decltype(SteamGridDbCovers::Hooks::pickOnWeb) webPicturePicker();
    /// Whether a game on the stage hides its cursor, so the window holds the pointer and sends its
    /// motion; never while the browser is in front. Needs `hostedInput_`.
    [[nodiscard]] bool stageLocksPointer();
    /// Whether the browser is open in front, which the pad then drives.
    [[nodiscard]] bool browserInFront() const;
    /// Whether this machine hosts games for other devices (`lanShareGames` with LAN running).
    [[nodiscard]] bool hostsForOthers() const;
    /// Keeps the browser in front while it is open, and hands its run's result on.
    void serviceWebBrowser();
    /// How often the window presents: the display's refresh, else `ShellWindow::shellHz`.
    [[nodiscard]] std::chrono::nanoseconds presentInterval() const;
    /// The player's Lossless.dll in their Steam libraries, or nothing.
    [[nodiscard]] std::optional<std::filesystem::path> losslessDll() const;
    /// Whether a remote game has the player's controls: it streams and no menu is up.
    [[nodiscard]] bool remoteHasControls();
    /// Sends the player's controls to the remote game, or lets go of them while a menu is up.
    void sendRemoteInput();
    /// Where the remote picture is drawn in the window.
    [[nodiscard]] display::Placed remotePlacement() const;
    /// Posts an injected pointer event to the window's queue, as the mouse would make it.
    void postPointer(const PointerInjection& injected);
    /// Guide touched on the screen: a tap of it, or the second of a double tap.
    void touchGuide();
    /// Guide: opens the Guide menu, Quick settings closed first, or closes it.
    void toggleGuide();
    /// Pauses and silences the games behind the one in front.
    void followBackgroundGames();
    /// Opens Now playing, the open games to switch between, over whatever page is up.
    void openNowPlaying();
    /// The Quick settings shortcut: opens the panel, the Guide menu closed first, or closes it.
    void toggleQuickSettings();
    /// Closes the details, Settings, Devices and Downloads pages, which a Guide menu entry leaves.
    void closePages();
    /// Opens Settings on its page `page`, closing what is open.
    void openSettingsAt(const std::string& page);
    /// Shows the window over a running game while a menu or page is up, and only then.
    void syncOverlay();
    /// Keeps Bluetooth and Wi-Fi read while something shows them.
    /// Main loop only.
    void serviceDevices(std::chrono::steady_clock::time_point now);
    /// Keeps the Updates screen current and checks for a newer openSU once a day while openSU
    /// idles on Home with no game here and no guest. Main loop only.
    void serviceUpdates(std::chrono::steady_clock::time_point now);
    /// openSU's own update over `packageInstaller_`, or null without one.
    [[nodiscard]] std::unique_ptr<update::SelfUpdate> makeSelfUpdate();
    /// The Flatpak updates over the `flatpak` on PATH, or null without one.
    [[nodiscard]] std::unique_ptr<update::FlatpakUpdates> makeFlatpakUpdates() const;
    /// The output's size and refresh rate, for Settings › Display.
    [[nodiscard]] std::string outputLine() const;
    /// Opens the window and attaches the shell to its device; false, logged, when it cannot.
    bool openWindow(const std::string& title, bool hidden);
    /// Gives the shell what its chrome shows now: prompts, launcher badges, title and trail.
    void syncChrome();
    /// The trail the top bar shows for where the shell is now.
    [[nodiscard]] ui::Trail currentTrail() const;
    /// Opens `game`'s settings in the layered editor, as a page or a panel beside the game, with
    /// the details page's `more` rows.
    void openGameSettings(const library::Game& game, EditorRows more, EditorLook look);
    /// Opens the settings of the game the player plays, as a panel over it.
    void openPlayingSettings();
    /// Makes the pad `id` one player number earlier, and keeps it.
    void setPadPlayer(const std::string& id, std::size_t player);
    /// Keeps how strongly the pads of `key` (`PadInfo::calibration`) vibrate, in percent.
    void setPadVibration(const std::string& key, int percent);
    /// Keeps the colour given to the pads of `key` (`ui::PadColour::key`); empty for none.
    void setPadColour(const std::string& key, const std::string& colour);
    /// What Identify plays on a controller.
    static constexpr gamepad::Rumble identifyRumble{
        .strong = 0xFFFF, .weak = 0xFFFF, .length = 600};
    /// Turns the screen off until the next touch, or says why it can't.
    void turnScreenOff();
    /// The screen openSU's own session can move to; nothing with one screen, or on a desktop.
    [[nodiscard]] std::optional<host::Screen> otherScreen() const;
    /// Moves openSU and its game to screen `id`, or says why it can't.
    void showOn(const std::string& id);
    /// The game whose window is in front: the running game, unless Gamescope's focus is on
    /// another window; null when none.
    [[nodiscard]] const library::Game* gameInFront() const;
    /// Where the achievement files are: each Steam install's, then fumarole's.
    [[nodiscard]] std::vector<std::filesystem::path> achievementFolders() const;
    /// Where `game`'s achievements are read; nothing for a game no one lists any for. A service
    /// asked for them is asked again once its answer is older than `age`.
    [[nodiscard]] std::optional<AchievementSource> achievementsOf(const library::Game& game,
                                                                  std::chrono::minutes age);
    /// Whether `game` is being played by the built-in runner signed in to RetroAchievements, whose
    /// list is then newer than the server's.
    [[nodiscard]] bool runnerKeepsAchievements(const library::Game& game) const;
    /// The pads play with the mapping of the game in front, once it changes while games run.
    void padsFollowFront();
    /// The game the player plays while one runs: the remote one while streaming, else the one
    /// launched here. Its settings are what Quick settings' Game tab and the Guide open.
    [[nodiscard]] const library::Game& gamePlaying() const;
    /// Runs ROM `game` on emulator `name` from now on, and keeps the pick.
    /// The store copies with a launch button each on `game`'s page here.
    [[nodiscard]] std::vector<library::Game> copiesOffered(const library::Game& game) const;
    /// Every copy of `game`'s title, those of an openSU that does not answer now included.
    [[nodiscard]] std::vector<library::Game> everyCopy(const library::Game& game) const;
    /// Lists the games to the paired openSUs with the covers they show here.
    void shareLibrary();
    /// Answers what the paired openSUs ask about the covers and matches of games here.
    void serveGuests();
    /// Keeps `key`, titled `title`, as what `game` is for its artwork (Match a different game), on
    /// its host for a remote game.
    void keepMatch(const library::Game& game, const std::string& key, const std::string& title);
    /// Keeps `name` as the name the library shows for `game`; its source's name clears it.
    void keepName(const library::Game& game, const std::string& name);
    /// The game with `id` as the grid shows it now.
    [[nodiscard]] std::optional<library::Game> shownGame(const std::string& id) const;
    /// Closes the running game for a paired openSU, saving it first on a built-in core; why
    /// it did not, or empty.
    [[nodiscard]] std::string closeForPeer();
    /// The game with `id` as its source lists it, its own cover in `artwork`; null when gone.
    [[nodiscard]] const library::Game* ownGame(const std::string& id) const;
    /// Plays the game `--play` or `/game/play` asked for once the library lists it, or says it is
    /// not there once every source has answered.
    void servicePlay();
    /// The game `store` lists as `sourceId`; null when the library has none.
    [[nodiscard]] const library::Game* storeGame(library::Source store,
                                                 const std::string& sourceId) const;
    /// What each button does now, for the corner prompts: the same tests the actions make.
    [[nodiscard]] ui::HintContext hints() const;
    /// Puts a change of the integrations into effect and shows it.
    void applyIntegrations();
    /// Takes a Library tile's store or openSU out of the library: the store's integration
    /// off, or the openSU forgotten.
    void removeLibrary(const library::Launcher& launcher);
    const config::Config& environment_;
    Settings settings_;
    /// Where the player's files are kept: in place, or a hidden run's copies.
    PlayerFiles files_{PlayerFiles::forRun(environment_, settings_.hidden)};
    /// Where this machine's shipped chords start: the ROG Ally's Guide reports no hold, its quick
    /// settings button does.
    const gamepad::Button machineChordButton_{device::rogAlly() ? gamepad::Button::QuickMenu
                                                                : gamepad::Button::Guide};
    /// What the player chose, read at start and saved when it changes.
    Preferences preferences_{settings::Store{files_.settingsFile(), machineChordButton_},
                             [this](const std::string& why) {
                                 shell_.setToast(why, true);
                             }};
    /// What holds every program this process starts, decided once here.
    const launch::Containment containment_{launch::chooseContainment()};
    /// The session the shell runs in (Gamescope's windows and focus); null outside one.
    std::unique_ptr<ShellSession> session_{
        openShellSession(environment_, containment_, !settings_.opensSession)};
    /// Where Steam and the games sharing a session run.
    const display::GameDisplaySource sharedDisplay_{
        (session_ ? session_->sharedStage() : std::nullopt)
            .value_or(display::GameDisplaySource::fixed(ownGameDisplay(environment_)))};
    /// Where the game in front shows and is driven: its stage, else the Gamescope the shell is in.
    const display::GameDisplaySource gameDisplay_{
        (session_ ? session_->stageDisplay() : std::nullopt)
            .value_or(display::GameDisplaySource::fixed(ownGameDisplay(environment_)))};
    /// Games run on the session's stage and show inside the shell's window.
    const bool hostsGames_{session_ && session_->stageDisplay().has_value()};
    /// The stage's picture, for the shell's own picture of it and remote play's host; null outside
    /// Gamescope. Before both, which subscribe to it.
    const std::unique_ptr<stream::StageCapture> stageCapture_{
        hostsGames_ || environment_.insideGamescope
            ? std::make_unique<stream::StageCapture>(environment_.runtimeDir.parent_path(),
                                                     gameDisplay_)
            : nullptr};
    /// The per-console, per-core and per-game setting layers, read at start and saved on change.
    GameSettings gameSettings_{settings::GameSettingsStore{files_.gameSettingsFile()},
                               files_.settingsFile(), [this](const std::string& why) {
                                   shell_.setToast(why, true);
                               }};
    /// Which integrations and which Steam mode are in force; before everything that asks.
    IntegrationsInForce integrations_{
        preferences_, settings_.loginSession,
        [this] {
            const auto fumarole = library::fumarole::Installs::find(environment_);
            return !fumarole.games().empty() || fumarole.account().has_value();
        },
        [this] {
            const config::Config roots = settings::resolved(environment_, preferences_.values());
            return !library::steam::Library::discover(roots.home, roots.steamRoots).roots().empty();
        },
        !environment_.fumarole.empty()};
    /// The environment's configuration with what the player set in place of it: the roots the
    /// catalog and Steam read, fixed for the run but for the library folders
    /// (`libraryFoldersChanged`); the runner's saves where `files_` keeps them.
    config::Config resolved_{
        files_.savingIn(settings::resolved(environment_, preferences_.values()))};
    /// The player profiles, opened before anything reads saves, the saves from before profiles
    /// moved into the first one's.
    PlayerProfiles profiles_{files_, resolved_.savesDir};
    /// The arcade cores' romset lists, fetched off the library scan; before the catalog that
    /// matches with them.
    library::roms::RomsetLists romsetLists_{resolved_.cacheDir};
    /// Which ROMs are damaged, read while nothing plays; before the catalog that leaves them out.
    library::roms::RomChecks romChecks_{resolved_.cacheDir.empty()
                                            ? std::filesystem::path{}
                                            : resolved_.cacheDir / "rom-checks.json"};
    /// `RomChecks::found` as the catalog last read it.
    std::uint64_t damagedRomsSeen_{0};
    /// The Steam games played from fumarole's copy; before the catalog that reads them.
    library::steam::CopyPicks steamCopies_{preferences_.values().throughFumarole};
    /// Frame generation for the game in front and the running game's resolution and upscaling:
    /// Gamescope's atoms, set from their layers.
    GamePresentation presentation_{gameSettings_, openPresentationOutput(hostsGames_, gameDisplay_),
                                   [this] {
                                       return losslessDll();
                                   }};
    /// The paired openSUs' games, which `lan_` fills and the catalog lists; before the
    /// catalog.
    std::shared_ptr<lan::RemoteLibrary> remoteGames_{
        std::make_shared<lan::RemoteLibrary>(environment_.cacheDir / "lan-library.json")};
    /// The plugins to get; before the plugins are read, as it clears what a killed run left.
    catalogue::Downloads pluginDownloads_{catalogue::Downloads::Places{
        .folder = environment_.dataDir / "plugins",
        .index = environment_.dataDir / "plugin-catalogue" / "index.json",
        .repository = environment_.pluginsRepository.empty()
                          ? std::string{plugin::pluginsRepository}
                          : environment_.pluginsRepository,
        .kind = plugin::pluginKind(),
        .check = plugin::readied,
        .key = environment_.pluginsRepository.empty()
                   ? net::feedKey
                   : net::feedKeyOf(environment_.pluginsKey).value_or(net::feedKey)}};
    /// The plugins and their play time; before the catalog, which lists the program plugins' games.
    PluginService plugins_{
        environment_, preferences_, integrations_.current().plugins,
        PluginService::Hooks{.say =
                                 [this](const std::string& text, bool isError) {
                                     shell_.setToast(text, isError);
                                 },
                             .playTimeChanged =
                                 [this] {
                                     library_.amend([this](std::vector<library::Game>& games) {
                                         plugins_.apply(games);
                                     });
                                 },
                             .programsChanged =
                                 [this] {
                                     saveSharing_.usePlugins(plugins_.programs());
                                     catalogLoader_.replace(
                                         catalogOf(integrations_.catalogStores()));
                                 }}};
    /// Lists every store off the loop; the loop takes what has arrived.
    library::CatalogLoader catalogLoader_;
    /// A Flatpak installed or removed while openSU runs has the player's own games listed
    /// again.
    library::FlatpakWatch flatpakWatch_{library::folder::flatpakExports(resolved_.xdgDataHome)};
    /// Downloaded artwork, and the worker that fills it in.
    artwork::ArtworkStore artworkStore_{environment_.cacheDir / "artwork"};
    /// The console art themes, shipped and the player's own.
    artwork::ConsoleThemes consoleThemes_{environment_.assetsDir / "consoles",
                                          environment_.dataDir / "themes"};
    /// The theme the home shows, kept while its id and the iiSU file placed stay the same.
    std::shared_ptr<const artwork::ConsoleTheme> consoleTheme_;
    std::string consoleThemeId_;
    std::shared_ptr<const artwork::IisuPack> consoleThemeIisu_;
    /// SteamGridDB's API, asked only with the player's key.
    artwork::SteamGridDb steamGridDb_{environment_.steamGridDbApi.empty()
                                          ? std::string{artwork::steamGridDbApi}
                                          : environment_.steamGridDbApi};
    artwork::ArtworkFetcher artworkFetcher_{artworkStore_, artwork::RemoteSources::of(environment_),
                                            library::roms::NameDb::under(environment_.cacheDir),
                                            &steamGridDb_};
    /// What Steam says of its games: the store tags, whose genre Auto's touch layout follows and
    /// which fill the automatic folders, and who made a game and when.
    library::SteamFacts steamFacts_{environment_.dataDir / "steam-tags.json",
                                    artwork::RemoteSources::of(environment_).steamItems,
                                    artwork::RemoteSources::of(environment_).steamTagList};
    /// `steamFacts_.arrivals()` when the games last took what it knows.
    std::uint64_t factsApplied_{0};
    /// The games every screen lists.
    ListedLibrary library_;
    LibraryFilters filters_{library_, preferences_, [this] {
                                return steamFacts_.names();
                            }};
    /// Home or the open folder. Main loop only.
    library::ShelfBrowser browser_;
    /// The UI sounds, played from the loop's input handling.
    audio::SdlSoundPlayer sounds_;
    /// Whose sounds `sounds_` holds, as the preferences choose.
    InterfaceSounds interfaceSounds_{sounds_, environment_.assetsDir, consoleThemes_.iisu()};
    /// The interface theme's loop behind the menus.
    MenuMusic menuMusic_{sounds_};
    /// Opened by `run` or `renderToFile`; before the shell, whose textures live on its device.
    std::unique_ptr<ShellWindow> window_;
    /// What the control channel's threads and the loop hand each other.
    /// Whether the loop rests while the player is away.
    LoopRest rest_;
    ControlBridge bridge_{settings_.hidden, [this] {
                              rest_.wake();
                          }};
    /// The control channel's record of every frame, while one runs.
    std::unique_ptr<fileio::FrameRecord> record_;
    ui::Shell shell_;
    /// The remote game's picture the shell draws, on the window's device once it is open.
    std::unique_ptr<RemotePicture> remotePicture_;
    /// The boot splash the login session opens from, until it has faded.
    std::unique_ptr<OpeningSplash> openingSplash_;
    /// The stage's picture while a game runs there.
    std::unique_ptr<HostedPicture> hostedPicture_;
    /// The loop's cost over the stretch it is in.
    std::optional<LoopCost> loopCost_;
    /// The keyboard and mouse into the stage while its picture shows.
    std::unique_ptr<HostedInput> hostedInput_;
    /// The stretch `loopCost_` counts.
    std::string_view loopStretch_;
    std::unique_ptr<GameBackdrop> gameBackdrop_;
    /// The player's controls while a remote game has them.
    RemoteInput remoteInput_;
    std::unique_ptr<RemoteTouch> remoteTouch_;
    /// The clock, the battery and the kernel's Wi-Fi, which the top bar and Quick settings show.
    MachineStatus machine_{environment_.clock24Hour,
                           device::BatteryReader{environment_.batteryStandIn},
                           device::WifiReader{environment_.wifiStandIn}};
    /// The top bar's hold on what it shows of `machine_`.
    std::vector<observe::Subscription> topBarFollows_;
    FrameTiming frameTiming_;
    /// What the keyboard types into the game with; opened the first time it is asked for.
    std::unique_ptr<GameTyping> gameTyping_;
    /// The pads as the mouse of the game in front, and the game it is bound for (empty to bind
    /// again, as after the mappings change).
    PadMouse padMouse_{shell_.chords(), [this]() -> std::unique_ptr<GameMouse> {
                           if (padMouseRemote_) {
                               return std::make_unique<RemoteMouse>(remoteInput_, [this] {
                                   return remotePlay_.pointerHidden();
                               });
                           }
                           return openGameMouse(gameDisplay_);
                       }};
    std::string padMouseGame_;
    /// The buttons its mapping gives an action of openSU's.
    std::map<gamepad::Button, input::Action> gameActions_;
    /// Whether that game is a host's, streamed here.
    bool padMouseRemote_{false};
    /// Which games play with the mouse preset over their mapping.
    MouseMode mouseMode_;
    /// Whether the game in front shows its setup window, which is played in mouse mode.
    SetupWindowFollow setupWindow_{
        library::SetupWindows::shipped(environment_.assetsDir),
        SetupWindowFollow::Hooks{.title =
                                     [this](std::uint64_t window) {
                                         return stageFront_->title(window);
                                     },
                                 .program =
                                     [](launch::ProcessId pid) {
                                         return launch::table::programOf(pid);
                                     }}};
    /// The window the stage puts in front: the browser's, else the chosen game's or its picked one.
    std::unique_ptr<StageFront> stageFront_{openStageFront(gameDisplay_, [this] {
        return launches_.processes();
    })};
    /// openSU's browser on the stage; opened the first time a page is.
    std::unique_ptr<WebBrowser> webBrowser_;
    /// The pad as the browser's keys while it is open; null when the stage's keyboard is not had.
    std::unique_ptr<BrowserPad> browserPad_;
    /// Who is told of its page's end.
    WebPageEnds webEnds_;
    /// The on-screen keyboard the pad types into text fields with.
    KeyboardPad keyboardPad_{shell_.keyboard(), shell_.touchKeyboard(),
                             shell_.screens().navigator(), shell_.inputDevice(), sounds_};
    RemoteActions remoteActions_{shell_.screens().navigator()};
    /// Match a different game.
    GameMatchController gameMatch_{
        GameMatchController::Parts{shell_.screens().navigator(), shell_.screens().chrome(),
                                   shell_.screens().images(), keyboardPad_, sounds_},
        GameMatchController::Places{environment_.cacheDir / "artwork" / "match",
                                    artwork::RemoteSources::of(environment_)},
        artworkStore_,
        GameMatchController::Hooks{
            [this](const std::string& text, bool isError) {
                shell_.setToast(text, isError);
            },
            [this](const library::Game& game, const std::string& key, const std::string& title) {
                keepMatch(game, key, title);
            }}};
    /// Hands the fetched artwork and the stored sounds on.
    /// Covers the player chose or SteamGridDB fitted, and "Choose artwork".
    SteamGridDbCovers covers_{
        shell_,
        sounds_,
        steamGridDb_,
        artworkStore_,
        artwork::RemoteSources::of(environment_),
        SteamGridDbCovers::Places{files_.chosenCoversDir(),
                                  environment_.cacheDir / "artwork" / "fitted",
                                  environment_.cacheDir / "artwork" / "steamgriddb-thumbs"},
        SteamGridDbCovers::Hooks{[this](const std::string& id) {
                                     return ownGame(id);
                                 },
                                 [this](const std::string& text, bool isError) {
                                     shell_.setToast(text, isError);
                                 },
                                 [this] {
                                     settingsScreen_.openCategory(
                                         std::string{ArtworkSettings::categoryId});
                                     artworkSettings_.connect();
                                 },
                                 [this](const std::string& id) {
                                     if (const library::Game* game = ownGame(id)) {
                                         gameMatch_.open(*game);
                                     }
                                 },
                                 webPicturePicker(),
                                 [this] {
                                     shareLibrary();
                                 },
                                 [this](RemoteCoverOffers::Work work) {
                                     return lan_.askCovers(std::move(work));
                                 }}};
    /// Whether the games' pages show wide art, as last applied.
    bool heroPages_{false};
    ArtworkDelivery delivery_{
        shell_, artworkFetcher_,
        ArtworkDelivery::Hooks{[this] {
                                   bridge_.requestCatalogReload({});
                               },
                               [this](const std::string& id, const std::filesystem::path& file) {
                                   covers_.coverArrived(id, file);
                               },
                               [this](const std::string& id, const std::filesystem::path& wide,
                                      const std::filesystem::path& logo) {
                                   library_.keepWideArt(id, wide, logo);
                               },
                               [this](const std::string& id) {
                                   covers_.coverMissing(id);
                               },
                               [this] {
                                   const ui::GameDetails* page = details_.details();
                                   return page != nullptr && preferences_.values().heroPages
                                              ? page->gameId
                                              : std::string{};
                               }}};
    /// After the preferences they keep and the shelf they re-show.
    ShelfOptions shelfOptions_{
        preferences_,
        ShelfOptions::Hooks{[this] {
                                applyLayout();
                            },
                            [this] {
                                return filters_.choices();
                            },
                            [this](const library::GameFilter& filter) {
                                folders_.newFolderOf(filter);
                            },
                            [this] {
                                return interfaceThemeSettings_.style();
                            },
                            [this] {
                                return interfaceThemeSettings_.styles();
                            },
                            [this](config::InterfaceStyle style) {
                                interfaceThemeSettings_.pickStyle(style);
                            },
                            [this] {
                                return interfaceThemeSettings_.homeMode(settings_.homeMode);
                            },
                            [this] {
                                return ui::previewArtOf(
                                    library_.games(), [this](const library::Game& game) {
                                        return !preferences_.values().hidden.contains(game);
                                    });
                            }}};
    SearchController search_{
        SearchController::Parts{.navigator = shell_.screens().navigator(),
                                .chrome = shell_.screens().chrome(),
                                .keyboard = keyboardPad_,
                                .sounds = sounds_,
                                .preferences = preferences_},
        SearchController::Hooks{[this](std::size_t focus) {
                                    homeShelf_.show(focus);
                                },
                                [this] {
                                    return searchResults();
                                },
                                [this](std::size_t index) {
                                    openTile(index);
                                },
                                [this](const std::string& text) {
                                    return settingsScreen_.results(text);
                                },
                                [this](const std::string& category, const std::string& row,
                                       const std::vector<std::string>& pages) {
                                    settingsScreen_.openAt(category, row, pages);
                                }}};
    /// What Home shows there, after the search that narrows it.
    HomeShelf homeShelf_{
        HomeShelf::Parts{.shell = shell_,
                         .library = library_,
                         .preferences = preferences_,
                         .options = shelfOptions_,
                         .browser = browser_},
        HomeShelf::Hooks{.searching =
                             [this] {
                                 return search_.searching();
                             },
                         .adds =
                             [this] {
                                 return libraryAdditions_.tiles();
                             },
                         .dress =
                             [this](std::vector<library::ShelfItem>& items) {
                                 artworkStore_.apply(items);
                                 covers_.apply(items);
                             },
                         .downloading =
                             [this] {
                                 std::vector<std::string> ids = artworkFetcher_.pendingGames();
                                 std::ranges::copy(covers_.pendingGames(), std::back_inserter(ids));
                                 return ids;
                             }}};
    /// Uninstall on the details page and the tile menu.
    UninstallPrompt uninstallPrompt_{
        UninstallPrompt::Hooks{[this](const library::Game& game) {
                                   return panels_.installs().removal(game);
                               },
                               [this](const library::Game& game) {
                                   return panels_.installs().uninstall(game);
                               },
                               [this](const std::string& text, bool isError) {
                                   shell_.setToast(text, isError);
                               }}};
    /// Update on the details page and the tile menu.
    UpdateRequest updateRequest_{
        UpdateRequest::Hooks{[this](const library::Game& game) {
                                 return panels_.installs().update(game);
                             },
                             [this](const std::string& text, bool isError) {
                                 shell_.setToast(text, isError);
                             },
                             [this](const library::Game& game) {
                                 return panels_.installs().verify(game);
                             },
                             [this](const library::Game& game) {
                                 return panels_.installs().underWay(game);
                             },
                             [this](const library::Game& game) {
                                 openDownloads(library::buildKey(game));
                             }}};
    /// The pages that change the player's folders.
    FolderController folders_{
        FolderController::Parts{.navigator = shell_.screens().navigator(),
                                .chrome = shell_.screens().chrome(),
                                .images = shell_.screens().images(),
                                .keyboard = keyboardPad_,
                                .sounds = sounds_,
                                .preferences = preferences_},
        FolderController::Hooks{.slotOf =
                                    [this](const library::Game& game) {
                                        return library::gameSlot(library_.games(), game);
                                    },
                                .show =
                                    [this](const std::string& id, const std::string& gameId) {
                                        showPlayerFolder(id, gameId);
                                    },
                                .say =
                                    [this](const std::string& text, bool isError) {
                                        shell_.setToast(text, isError);
                                    },
                                .choices =
                                    [this] {
                                        return filters_.choices();
                                    },
                                .count =
                                    [this](const library::GameFilter& filter) {
                                        return filters_.count(filter);
                                    }}};
    ContextMenuController contextMenu_{
        shell_.screens().navigator(), shell_.screens().images(), sounds_,
        ContextMenuController::Services{preferences_, uninstallPrompt_, updateRequest_, folders_},
        ContextMenuController::Hooks{
            [this] {
                return shell_.home().focusedItem();
            },
            [this] {
                if (const library::Game* game = shell_.home().focusedGame()) {
                    playOrInstall(*game);
                }
            },
            [this] {
                details_.open();
            },
            [this](const library::Game& game, bool hidden) {
                setHidden(game, hidden);
            },
            [this](const library::ShelfItem& item) {
                return onHome(item);
            },
            [this](const library::ShelfItem& item, bool on) {
                setOnHome(item, on);
            },
            [this](const library::Folder& folder) {
                openFolder(folder);
            },
            [this] {
                refreshLibrary();
            },
            [this](const library::Folder& folder) {
                settingsScreen_.configure(folder);
            },
            [this](const library::Launcher& launcher) {
                return launcher.source == library::Source::Remote ||
                       switchOf(integrations_.choices(), integrationOf(launcher.source));
            },
            [this](const library::Launcher& launcher) {
                removeLibrary(launcher);
            },
            [this](const library::Game& game) {
                return folderPlace(game);
            },
            [this](const library::Game& game) {
                return copiesOffered(game);
            },
            [this](const library::Game& game) {
                playOrInstall(game);
            }}};
    /// Emulator downloads, updates and removals, off the loop.
    EmulatorDownloads emulatorDownloads_{
        library::roms::EmulatorSetup::standard(resolved_, settings_.hidden,
                                               integrations_.current().emulators),
        EmulatorDownloads::Hooks{[this](const std::string& text, bool isError) {
                                     shell_.setToast(text, isError);
                                 },
                                 [this] {
                                     emulatorSettings_.rescan();
                                     layered_.artChanged();
                                     reloadCatalog();
                                 },
                                 [this] {
                                     return launches_.running();
                                 }}};
    /// The Settings screen's Emulators category.
    EmulatorSettings emulatorSettings_{
        emulatorDownloads_, preferences_,
        EmulatorSettings::Hooks{[this](const std::string& text, bool isError) {
                                    shell_.setToast(text, isError);
                                },
                                [this] {
                                    updatesScreen_.open(
                                        std::string{UpdatesController::emulatorsTabId});
                                }}};
    /// What the layered editor edits, from Settings, a game's details or the Guide menu.
    LayeredSettings layered_{
        LayeredSettings::Sources{gameSettings_,
                                 [this]() -> const library::roms::Emulators& {
                                     return emulatorSettings_.found();
                                 },
                                 emulatorDownloads_.shaderPack(), emulatorDownloads_.presets(),
                                 presentation_, retro_,
                                 CoreOptionStore{environment_.cacheDir / "core-options"},
                                 [this] {
                                     const auto& read = screenSound_.reading();
                                     return read ? read->sinks : std::vector<audio::NamedSink>{};
                                 }},
        LayeredSettings::Hooks{[this](const std::string& id) -> std::optional<library::Game> {
                                   if (const library::Game* game = ownGame(id)) {
                                       return *game;
                                   }
                                   return std::nullopt;
                               },
                               [this]() -> const library::Game* {
                                   return shell_.inGame() ? &launches_.front() : nullptr;
                               },
                               [this] {
                                   reloadCatalog();
                               },
                               [this] {
                                   remoteScaled_ = false;
                                   applyRumble(shell_.inGame() ? &launches_.front() : nullptr);
                                   remotePlay_.settingsChanged();
                               },
                               [this](const std::string& text, bool isError) {
                                   shell_.setToast(text, isError);
                               },
                               [this](const library::roms::PresetGaps& gaps) {
                                   lookParts_.chosen(gaps);
                               }}};
    /// Asks whether to download what a visual preset needs.
    LookParts lookParts_{emulatorDownloads_, preferences_, shell_.screens().navigator(), sounds_,
                         [this](const std::string& text, bool isError) {
                             shell_.setToast(text, isError);
                         }};
    /// Settings › Runners › Emulators' rows for Global, each console and each core.
    LayerSettings layerSettings_{gameSettings_,
                                 [this]() -> const library::roms::Emulators& {
                                     return emulatorSettings_.found();
                                 },
                                 layered_};
    /// This machine's pads' back buttons by their maker's names.
    std::span<const gamepad::BackButton> backButtons_ =
        device::rogAlly() ? std::span<const gamepad::BackButton>{gamepad::allyBackButtons}
                          : std::span<const gamepad::BackButton>{gamepad::namedBackButtons};
    /// Changes the shell's keys and Guide chords; the pads keep the chords from the game.
    ShortcutEditor shortcutEditor_{shell_.shortcuts(), preferences_,
                                   [this](const std::string& text, bool isError) {
                                       shell_.setToast(text, isError);
                                   },
                                   [this] {
                                       padOwner_.syncChords();
                                   },
                                   backButtons_};
    /// The button mappings and the Guide chords, and their page over the details page and Settings
    /// › Controls.
    MappingEditor mappings_{
        shell_.mappingPage(),
        settings::MappingStore{files_.mappingsFile()},
        sounds_,
        shell_.shortcuts(),
        shortcutEditor_,
        MappingEditor::Hooks{[this](const std::string& text, bool isError) {
                                 shell_.setToast(text, isError);
                             },
                             [this] {
                                 replayMapping();
                             },
                             [this] {
                                 std::vector<MappingEditor::Emulator> emulators;
                                 for (const auto& entry : emulatorSettings_.catalog().entries()) {
                                     emulators.push_back({entry.id, entry.name});
                                 }
                                 return emulators;
                             },
                             [this](const settings::Layer& level) {
                                 return level.kind == settings::Layer::Kind::Global
                                            ? std::string{"All games"}
                                            : layerName(level, emulatorSettings_.catalog());
                             },
                             [this] {
                                 return !pads_->motions().empty();
                             },
                             [this]() -> const library::Game* {
                                 return launches_.running() ? &launches_.front() : nullptr;
                             },
                             [this] {
                                 return movesGameMouse(hostsGames_);
                             },
                             [this]() -> std::optional<bool> {
                                 if (!launches_.running()) {
                                     return std::nullopt;
                                 }
                                 const library::Game& front = launches_.front();
                                 return mouseMode_.on(front.id, mappings_.forGame(front));
                             },
                             [this](bool on) {
                                 chooseMouseMode(on);
                             }},
        backButtons_};
    /// Copy saves over the details page; its backups under the state dir.
    SaveCopyController saveCopy_{
        shell_.screens().navigator(),
        shell_.screens().chrome(),
        sounds_,
        emulatorDownloads_,
        SaveCopyController::Places{profiles_, files_.stateDir()},
        SaveCopyController::Hooks{[this](const std::string& text, bool isError) {
            shell_.setToast(text, isError);
        }}};
    /// What Split's page says of the game with the focus.
    GamePage gamePage_{GamePage::Hooks{.game =
                                           [this](const std::string& id) {
                                               return ownGame(id);
                                           },
                                       .favourite =
                                           [this](const library::Game& game) {
                                               return folderPlace(game).favourite;
                                           },
                                       .settings =
                                           [this](const library::Game& game) {
                                               return game.source != library::Source::Remote ||
                                                      layered_.offers(game);
                                           },
                                       .versions =
                                           [this](const library::Game& game) {
                                               return copiesOffered(game);
                                           },
                                       .keepsSaves =
                                           [this](const library::Game& game) {
                                               return saveCopy_.finds(game);
                                           },
                                       .saves =
                                           [this](const library::Game& game) {
                                               return saveCopy_.reader(game);
                                           },
                                       .inside =
                                           [this](const library::Folder& folder) {
                                               return homeShelf_.inside(folder);
                                           }}};
    library::KnownPorts knownPorts_{library::KnownPorts::shipped(environment_.assetsDir)};
    /// What a game's page said of its versions; the library is marked again at once.
    GameVersions versions_{preferences_, library_.games(), [this] {
                               applyVersions();
                           }};
    /// Add to Applications. A hidden run's entries stay in its own folder.
    AppEntryController appEntries_{
        shell_.screens().navigator(), sounds_,
        library::MacAppEntries{environment_.applicationsDir.empty() || !settings_.hidden
                                   ? environment_.applicationsDir
                                   : files_.stateDir() / "Applications",
                               environment_.executable, environment_.stateDir / "games"},
        AppEntryController::Hooks{[this](const std::string& text, bool isError) {
                                      shell_.setToast(text, isError);
                                  },
                                  [this](const std::string& id) {
                                      const library::Game* game = ownGame(id);
                                      return game == nullptr ? std::nullopt : std::optional{*game};
                                  }}};
    /// The options and quick saves of fan ports with the SDK.
    PortSession ports_{environment_.runtimeDir, environment_.dataDir / "ports",
                       [this](const std::string& text, bool error) {
                           shell_.setToast(text, error);
                       }};
    /// What this device's player is told of games whose remote player's device went quiet.
    LostGames lostGames_{
        LostGames::Hooks{.show =
                             [this](ui::Notice notice) {
                                 shell_.showNotice(std::move(notice));
                             },
                         .tellDesktop =
                             [this](const std::string& title, const std::string& text) {
                                 if (host_.notices && !window_->hasFocus()) {
                                     host_.notices->tell(title, text);
                                 }
                             }}};
    DetailsController details_{
        DetailsController::Place{shell_.screens().navigator(), shell_.screens().chrome(),
                                 shell_.screens().images()},
        sounds_,
        DetailsController::Services{preferences_, gameSettings_, ports_, emulatorDownloads_,
                                    uninstallPrompt_, updateRequest_},
        DetailsController::Hooks{
            [this] {
                return shell_.home().focusedGame();
            },
            [this](const std::string& id) {
                return shownGame(id);
            },
            [this](const std::string& id) {
                const library::Game* game = ownGame(id);
                return game == nullptr ? std::nullopt : std::optional{*game};
            },
            [this](const library::Game& game) {
                playOrInstall(game);
            },
            [this](const library::Game& game, RemoteSeat seat) {
                static_cast<void>(launch(
                    game, LaunchRequest{.profile = profiles_.book().active().id, .seat = seat}));
            },
            [this](const library::Game& game, bool hidden) {
                setHidden(game, hidden);
            },
            [this](const library::Game& game) {
                return onHome(game).value_or(false);
            },
            [this](const library::Game& game) {
                return std::ranges::find(game.playingAs, profiles_.book().active().id) !=
                       game.playingAs.end();
            },
            [this](const library::Game& game, bool on) {
                setOnHome(game, on);
            },
            [this](const std::string& text, bool isError) {
                shell_.setToast(text, isError);
            },
            [this](const library::Game& game) {
                mappings_.openGame(game);
            },
            [this](const library::Game& game,
                   std::function<std::vector<ui::SettingsCategory>()> rows) {
                openGameSettings(game, EditorRows{std::move(rows), &details_}, EditorLook::Page);
            },
            [this](const library::Game& game) -> std::optional<std::vector<std::string>> {
                if (game.source == library::Source::Remote && !layered_.offers(game)) {
                    return std::nullopt;
                }
                std::vector<std::string> changed;
                if (game.source != library::Source::Remote &&
                    mappings_.scopes().at(settings::Layer{settings::Layer::Kind::Game,
                                                          library::dataId(game)}) != nullptr) {
                    changed.emplace_back("Button mapping");
                }
                if (layered_.offers(game)) {
                    std::ranges::move(layered_.changed(game), std::back_inserter(changed));
                }
                return changed;
            },
            [this](const library::Game& game) {
                covers_.choose(game.id);
            },
            [this](const library::Game& game) {
                ownGames_.rename(game);
            },
            [this](const library::Game& game) {
                ownGames_.changeFile(game);
            },
            [this](const library::Game& game) {
                ownGames_.remove(game);
            },
            [this](const library::Game& game) {
                launchOptions_.ask(game);
            },
            [this](const std::string& id) {
                return shell_.shelf().artworkDownloading(id);
            },
            [this](const library::Game& game) {
                gameMatch_.open(game);
            },
            [this](const library::Game& game) {
                saveCopy_.read(game);
                saveSharing_.look(game);
            },
            [this](const library::Game& game) {
                return saveCopy_.offer(game);
            },
            [this](const library::Game& game) {
                saveCopy_.open(game);
            },
            [this](const library::Game& game) {
                return sharedSaves_.view(game);
            },
            [this](const library::Game& game) {
                sharedSaves_.act(game);
            },
            [this](const library::Game& game) {
                return resumeOf(game);
            },
            [this](const library::Game& game) {
                return startFresh(game);
            },
            [this] {
                return lanNetplay_.partners();
            },
            [this](const library::Game& game, const std::string& peerId) {
                lanNetplay_.play(game, peerId);
            },
            [this](const library::Game& game) {
                if (library::netplayable(game)) {
                    onlinePlay_.host(game);
                } else {
                    portOnline_.offer(game);
                }
            },
            [this](const library::Game& game) {
                return copiesOffered(game);
            },
            [this](const library::Game& game) -> std::optional<std::string> {
                const DownloadsBoard& board = downloadsScreen_.board();
                const std::string key = library::buildKey(game);
                return board.installing(key) ? std::optional{board.figure(key)} : std::nullopt;
            },
            [this](const library::Game& game) {
                return downloadsScreen_.board().amounts(library::buildKey(game));
            },
            [this](const library::Game& game) -> std::optional<std::string> {
                const DownloadsBoard& board = downloadsScreen_.board();
                const std::string key = library::buildKey(game);
                return board.updating(key) ? std::optional{board.figure(key)} : std::nullopt;
            },
            [this](const library::Game& game) -> std::optional<std::string> {
                const DownloadsBoard& board = downloadsScreen_.board();
                const std::string key = library::buildKey(game);
                return board.verifying(key) ? std::optional{board.figure(key)} : std::nullopt;
            },
            [this](const library::Game& game) {
                // A copy or an install under way is shown where it runs.
                if (!lanRoms_.copyHere(game)) {
                    openDownloads();
                }
            },
            [this](const library::Game& game) {
                return lanRoms_.copyState(game);
            },
            [this](const library::Game& game) {
                lanDrive_.play(game);
            },
            [this](const library::Game& game) {
                return lanDrive_.state(game);
            },
            [this](const library::Game& game) {
                return installElsewhere_.rowsFor(game);
            },
            [this](const library::Game& game, const std::string& deviceId) {
                installElsewhere_.pick(game, deviceId);
            },
            [this](const library::Game& version) {
                versions_.makeDefault(version);
            },
            [this](const library::Game& game) {
                return library::portCandidates(library_.games(), game);
            },
            [this](const library::Game& game, const std::string& title) {
                versions_.joinGame(game, title);
            },
            [this] {
                appEntries_.read();
            },
            [this](const library::Game& game) {
                return appEntries_.state(game);
            },
            [this](const library::Game& game) {
                appEntries_.open(game);
            },
            [this](const library::Game& game) {
                return workshop_.offers(game);
            },
            [this](const library::Game& game) {
                workshop_.open(game);
            },
            [](const library::Game& game) {
                return ModsController::offers(game);
            },
            [this](const library::Game& game) {
                mods_.open(game);
            },
            [this](const library::Game& game) {
                return achievements_.summary(game);
            },
            [this](const library::Game& game) {
                achievements_.open(game);
            },
            [this] {
                steamCopies_.set(preferences_.values().throughFumarole);
                catalogLoader_.refresh(library::Source::Steam);
            },
            [this](const library::Game& game) {
                return needsSteamHere(game);
            },
            [this] {
                if (integrations_.choices().steam) {
                    signInTo(library::Source::Steam);
                } else {
                    integrationWizard_.start("steam");
                }
            }}};
    /// The volume shortcuts and the display that follows every change of the volume.
    VolumeControl volume_{
        VolumeControl::detect(environment_, settings_.hidden),
        VolumeControl::Hooks{[this](const audio::VolumeState& state) {
                                 if (!desktopShowsVolume_) {
                                     shell_.showVolume(ui::VolumeLevel{state.percent, state.muted});
                                 }
                             },
                             [this](const std::string& text, bool isError) {
                                 shell_.setToast(text, isError);
                             },
                             [this](input::Action action) {
                                 return tv_.volume(action);
                             }}};
    /// Power, Bluetooth and the backlight; a hidden run reads them and changes nothing.
    HostServices host_{
        HostServices::detect(resolved_, settings_.hidden, settings_.loginSession, containment_)};
    /// Null where the machine has no Bluetooth service.
    std::unique_ptr<BluetoothSession> bluetooth_{
        host_.bluetooth ? std::make_unique<BluetoothSession>(*host_.bluetooth) : nullptr};
    /// Null where the machine has no NetworkManager to ask; its Wi-Fi may still be missing.
    std::unique_ptr<WifiSession> wifi_{host_.wifi ? std::make_unique<WifiSession>(*host_.wifi)
                                                  : nullptr};
    AudioDevices outputs_{volume_.system()};
    /// The screen the interface is sized for.
    SizedScreen sizedScreen_;
    /// The TV on the network, whose rows Display has.
    TvControls tv_{host_.television.get(), preferences_, shell_.screens().navigator(),
                   TvControls::Hooks{.say =
                                         [this](const std::string& text, bool isError) {
                                             shell_.setToast(text, isError);
                                         },
                                     .changed =
                                         [this] {
                                             settingsScreen_.mark(devicesDisplayPage);
                                         },
                                     .openKeyboard =
                                         [this] {
                                             keyboardPad_.open();
                                         }}};
    /// The shown screen's resolution, in openSU's own session.
    ScreenResolution resolution_{host_.screens.get(), preferences_, shell_.screens().navigator(),
                                 [this](const std::string& why) {
                                     shell_.setToast(ui::sentence(why), true);
                                 }};
    /// Where the shown screen's sound plays, which openSU's sound and the games it starts follow.
    ScreenSound screenSound_{VolumeControl::mixerRunner(), preferences_};
    HiddenGameSound hiddenSound_{settings_.silencesGames};
    /// The games behind the one in front, and each game's volume.
    BackgroundGames background_{
        gameSettings_.layers(),
        BackgroundGames::Hooks{.owns =
                                   [this](const std::string& id, launch::ProcessId pid) {
                                       return launches_.owns(id, pid);
                                   },
                               .freeze =
                                   [this](const std::string& id, bool frozen) {
                                       return launches_.freeze(id, frozen);
                                   }}};
    BrightnessControl brightness_{host_.backlight.get()};
    Screenshots screenshots_{host_.spawn, environment_.insideGamescope, screenshotFolder(),
                             [this](const std::string& text, bool isError) {
                                 shell_.setToast(text, isError);
                             }};
    /// The night light the player chose, shown by openSU's Gamescope when openSU is the
    /// login session; on a desktop the desktop's own warms the shell's window.
    NightLight nightLight_{openDesktopNight(environment_.xdgConfigHome),
                           openNightLightOutput(settings_.loginSession,
                                                environment_.insideGamescope,
                                                environment_.gamescopeWaylandDisplay)};
    /// The running game's opensu-retro control channel, when it runs on one.
    RetroSession retro_{environment_.runtimeDir};
    /// The player's input while a game draws in this window.
    RunnerRelay relay_{[this](const std::string& route, const std::string& body) {
        retro_.relay(route, body);
    }};
    /// Where keys, pad chords and the game-time watcher come out as the shell's buttons.
    ShortcutRouter router_{
        shell_.shortcuts(), shell_.chords(), volume_, retro_,
        ShortcutRouter::Hooks{.quickMenu =
                                  [this] {
                                      toggleQuickSettings();
                                  },
                              .gameRunning =
                                  [this] {
                                      return shell_.inGame();
                                  },
                              .closeGame =
                                  [this] {
                                      closeRunningGame();
                                  },
                              .openDevices =
                                  [this] {
                                      openSettingsAt(devices_.rows(devicesWifiPage)
                                                         ? devicesWifiPage
                                                     : bluetooth_ ? devicesBluetoothPage
                                                                  : devicesControllersPage);
                                  },
                              .goHome =
                                  [this] {
                                      closePages();
                                      clickSection(library::Tab{});
                                  },
                              .openDownloads =
                                  [this] {
                                      openDownloads();
                                  },
                              .openKeyboard =
                                  [this] {
                                      openGameKeyboard();
                                  },
                              .stepBrightness =
                                  [this](int steps) {
                                      return brightness_.step(steps * brightnessStep);
                                  },
                              .screenOff =
                                  [this] {
                                      turnScreenOff();
                                  },
                              .lightScreen =
                                  [this] {
                                      screenOff_.turnOn(std::chrono::steady_clock::now());
                                  },
                              .openNowPlaying =
                                  [this] {
                                      openNowPlaying();
                                  },
                              .openGameSettings =
                                  [this] {
                                      closePages();
                                      guideMenu_.close();
                                      openPlayingSettings();
                                  },
                              .takeScreenshot =
                                  [this] {
                                      screenshots_.take(std::chrono::steady_clock::now());
                                  },
                              .portAct =
                                  [this](port::PortLink::Act act) {
                                      return shell_.inGame() && !remotePlay_.streaming() &&
                                             ports_.act(gamePlaying(), act);
                                  },
                              .swapScreens =
                                  [this] {
                                      screenSound_.screenSwapped(std::chrono::steady_clock::now());
                                      return host::useNextScreen(host_.screens.get());
                                  },
                              .showOnTv =
                                  [this] {
                                      return tv_.show();
                                  },
                              .disconnectPad =
                                  [this](const std::string& source) {
                                      return devices_.disconnectPad(source);
                                  },
                              .closeTapped =
                                  [this](input::Gesture doubleTap) {
                                      if (doubleTap == input::Gesture::DoubleTapGuide) {
                                          guideMenu_.close();
                                      } else {
                                          quickPanel_.close();
                                      }
                                  },
                              .guideToGame =
                                  [this](const std::string& source) {
                                      // A menu just closed: the game has its pads back first.
                                      syncOverlay();
                                      pads_->tapGuide(source);
                                  },
                              .say =
                                  [this](const std::string& text, bool isError) {
                                      shell_.setToast(text, isError);
                                  }}};
    /// The Settings screen's Shortcuts page.
    ShortcutSettings shortcutSettings_{shortcutEditor_, shell_.shortcuts()};
    /// Chooses the folders the Settings screen asks for.
    PathEditor paths_{shell_.screens().navigator(), shell_.screens().chrome(), sounds_};
    /// What programs ask the player for, on that chooser. Null where openSU does not answer them.
    /// The same, for the player of the game here at another openSU.
    GuestFiles guestFiles_{[this](const std::string& peerId, const lan::wire::FileAsk& ask,
                                  std::function<void(std::string)> refused) {
        return lan_.askPeers([peerId = peerId, ask = ask, refused = std::move(refused)](
                                 const lan::LanNode& node, const std::stop_token& stop) {
            std::string error;
            if (!node.passFileAsk(stop, peerId, ask, error) && !stop.stop_requested()) {
                refused(std::move(error));
            }
        });
    }};
    std::unique_ptr<FileRequestController> fileRequests_{
        host_.fileRequests ? std::make_unique<FileRequestController>(
                                 *host_.fileRequests, paths_, guestFiles_,
                                 FileRequestController::Places{
                                     .home = resolved_.home,
                                     .mountDirs = library::roms::standardMountDirs(resolved_.home)},
                                 [this](launch::ProcessId process) {
                                     return askerOf(process);
                                 },
                                 [this] {
                                     return remotePlay_.playedFrom();
                                 })
                           : nullptr};
    /// What the game played here from a host asks for, on the same card.
    HostFiles hostFiles_{
        shell_.screens().navigator(), shell_.screens().chrome(), sounds_,
        HostFiles::Hooks{.step =
                             [this](const std::string& hostId, const lan::wire::FileStep& step,
                                    HostFiles::Answered answered) {
                                 return lan_.askPeers(
                                     [hostId = hostId, step = step, answered = std::move(answered)](
                                         const lan::LanNode& node, const std::stop_token& stop) {
                                         std::string error;
                                         auto reply =
                                             node.stepFileRequest(stop, hostId, step, error);
                                         answered(std::move(reply), std::move(error));
                                     });
                             },
                         .say =
                             [this](const std::string& text, bool error) {
                                 shell_.setToast(text, error);
                             }}};
    /// The player's own games: Add a game, and their rows on the details page.
    OwnGamesController ownGames_{
        OwnGamesController::Parts{shell_.screens().navigator(), paths_, keyboardPad_, sounds_},
        OwnGamesController::Places::of(resolved_, files_.ownGamesFile()),
        OwnGamesController::Hooks{[this](const std::string& text, bool isError) {
                                      shell_.setToast(text, isError);
                                  },
                                  [this] {
                                      reloadCatalog();
                                  },
                                  [this](const library::Game& game, const std::string& name) {
                                      keepName(game, name);
                                  },
                                  [this](const std::filesystem::path& path) {
                                      return settingsScreen_.addRoms(path);
                                  }}};
    LaunchOptionsPrompt launchOptions_{gameSettings_, shell_.screens().navigator(), keyboardPad_,
                                       sounds_, [this](const std::string& text, bool isError) {
                                           shell_.setToast(text, isError);
                                       }};
    /// Remote play with the paired openSUs, both ways; before `lan_`, whose listener offers
    /// to it.
    RemotePlay remotePlay_{
        RemotePlay::Screen{.stage = stageCapture_.get(),
                           .display = gameDisplay_,
                           .guestPads = settings_.hidden ? stream::GuestPads::None
                                                         : stream::GuestPads::Made},
        RemotePlay::Hooks{
            .say =
                [this](const std::string& text, bool isError) {
                    shell_.setToast(text, isError);
                },
            .find =
                [this](const std::string& id) {
                    return localGame(id);
                },
            .launch =
                [this](const library::Game& game, std::vector<std::string> environment,
                       const std::string& profile, std::optional<settings::ScreenSize> screen) {
                    return launch(game, LaunchRequest{.environment = std::move(environment),
                                                      .profile = profile,
                                                      .audience = LaunchAudience::RemoteGuest,
                                                      .screen = screen});
                },
            .close =
                [this](const std::string& id) {
                    closeGameHere(id);
                },
            .lost =
                [this](const std::string& id, const std::string& device) {
                    lostByPlayer(id, device);
                },
            .suspends =
                [this](const std::string& id) {
                    return suspendsHere(id);
                },
            .suspend =
                [this](const std::string& id) {
                    return suspendGameHere(id);
                },
            .ask =
                [this](const std::string& hostId, const lan::wire::PlayChoice& choice,
                       std::function<void()> waiting, LanService::PlayAnswer answer) {
                    return lan_.askToPlay(hostId, choice, profiles_.book().active().id,
                                          std::move(waiting), std::move(answer));
                },
            .speaker =
                [this] {
                    return sounds_.live(stream::audioRate, stream::audioChannels);
                },
            .invite =
                [this](const std::string& peerId, const lan::wire::Invitation& game,
                       std::function<void(std::string)> refused) {
                    return lan_.askPeers(
                        [peerId = peerId, game = game, refused = std::move(refused)](
                            const lan::LanNode& node, const std::stop_token& stop) {
                            std::string error;
                            if (!node.invite(stop, peerId, game, error) && !stop.stop_requested()) {
                                refused(std::move(error));
                            }
                        });
                },
            .passAsk =
                [this](const std::string& peerId, const lan::wire::JoinAsk& ask,
                       std::function<void(std::string)> refused) {
                    return lan_.askPeers([peerId = peerId, ask = ask, refused = std::move(refused)](
                                             const lan::LanNode& node,
                                             const std::stop_token& stop) {
                        std::string error;
                        if (!node.passJoinAsk(stop, peerId, ask, error) && !stop.stop_requested()) {
                            refused(std::move(error));
                        }
                    });
                },
            .join =
                [this](const std::string& hostId, const std::string& gameId) {
                    const auto found =
                        std::ranges::find_if(library_.games(), [&](const library::Game& game) {
                            return game.source == library::Source::Remote &&
                                   game.hostId == hostId && game.sourceId == gameId;
                        });
                    return found != library_.games().end() &&
                           launch(*found, LaunchRequest{.seat = RemoteSeat::Beside});
                },
            .facts =
                [this] {
                    const std::optional<RetroSession::Status> status = retro_.status();
                    if (!status) {
                        return RemotePlay::GameFacts{};
                    }
                    return RemotePlay::GameFacts{
                        .panel = status->panel,
                        .picture = {.width = static_cast<int>(status->pictureWidth),
                                    .height = static_cast<int>(status->pictureHeight)},
                        .aspect = status->pictureAspect,
                        .runner = true,
                        .nearest = status->pictureNearest};
                },
            .nativeWindow =
                [this] {
                    if (const std::string refused = retro_.native(); !refused.empty()) {
                        lucent::warn("remote", "the game keeps its window: {}", refused);
                    }
                },
            .name =
                [this] {
                    return lan_.name();
                },
            .lendPad =
                [this] {
                    return pads_->lendPad();
                },
            .returnPad =
                [this] {
                    pads_->returnPad();
                },
            .seatPad =
                [this] {
                    return pads_->seatPad();
                },
            .motionPad =
                [this](const std::string& id) {
                    const library::Game* game = ownGame(id);
                    return pads_->motionPad(game != nullptr ? padShownFor(*game)
                                                            : gamepad::PadShown::Xbox);
                },
            .padMoves =
                [this] {
                    return RemoteInput::moves(pads_->axes(), pads_->motions());
                },
            .takeSeat =
                [this](std::shared_ptr<gamepad::VirtualPad> seat) {
                    return pads_->takeSeat(std::move(seat));
                },
            .seats =
                [this](std::string id, lan::wire::Seats seats) {
                    closeAsks_.playing(id, launches_.running() ? launches_.front().title : "");
                    lan_.playing(std::move(id), std::move(seats));
                },
            .pictureCame =
                [this] {
                    rest_.pictureCame();
                },
            .frameGen =
                [this](const library::Game& game) {
                    return settings::resolveFrameGen(gameSettings_.layers(),
                                                     library::layerKeysOf(game));
                },
            .streamRate =
                [this](const library::Game& game) {
                    return settings::resolveRemoteStreamRate(gameSettings_.layers(),
                                                             library::layerKeysOf(game));
                },
            .fillsSlowed =
                [this](const library::Game& game) {
                    return settings::resolveRemoteFillsSlowed(gameSettings_.layers(),
                                                              library::layerKeysOf(game));
                },
            .priority =
                [this](const library::Game& game) {
                    const std::string_view kept = settings::resolveRemotePriority(
                        gameSettings_.layers(), library::layerKeysOf(game));
                    return kept == "quality"    ? stream::StreamPriority::Quality
                           : kept == "fluidity" ? stream::StreamPriority::Fluidity
                                                : stream::StreamPriority::Balanced;
                },
            .frameGenModules =
                [this](const std::string& hostId,
                       std::function<void(std::optional<std::string>, std::string)> answer) {
                    return lan_.askPeers(
                        [hostId = hostId, answer = std::move(answer)](const lan::LanNode& node,
                                                                      const std::stop_token& stop) {
                            std::string error;
                            std::optional<std::string> modules =
                                node.frameGenModulesOf(stop, hostId, error);
                            if (!stop.stop_requested()) {
                                answer(std::move(modules), std::move(error));
                            }
                        });
                }}};
    /// The ROM folders as LAN import writes into them; the import's thread shares it.
    std::shared_ptr<const library::roms::RomTree> romTree_{library::roms::openRomTree()};
    /// Rebuilds an older romset for its core when its game starts.
    library::roms::RomsetConverter romsetConverter_{
        resolved_.cacheDir, romTree_,
        library::roms::RomsetConversions::shipped(environment_.assetsDir), romsetLists_.dats()};
    /// Saves shared with the share Settings › System › Profiles and saves names and the paired
    /// openSUs.
    SaveSharing saveSharing_{
        save_sync::SaveSync::Setup{.versionsFile = files_.saveVersionsFile(),
                                   .backups = files_.stateDir(),
                                   .staging = files_.stateDir() / "saves-incoming",
                                   .runnerSaves = resolved_.savesDir,
                                   .inUse = {},
                                   .changed = {},
                                   .seatOf = {}},
        SaveSharing::Clouds{.stateDir = files_.stateDir(),
                            .dataDir = resolved_.dataDir,
                            .winePrefix =
                                [this](const library::Game& game) {
                                    return wineSettings_.prefixOf(game);
                                }},
        files_.secrets(environment_.keyring), profiles_.book()};
    /// A paired openSU's closes of the game here; before `lan_`, whose listener hands them
    /// in.
    CloseAsks closeAsks_{[this] {
        return closeForPeer();
    }};
    /// Asks to join passed here by the host the player plays from; before `lan_`, whose listener
    /// hands them in.
    PassedAsks passedAsks_{PassedAsks::Hooks{
        .answer =
            [this](const std::string& hostId, const lan::wire::JoinAnswer& answer,
                   std::function<void(std::string)> refused) {
                return lan_.askPeers([hostId = hostId, answer = answer,
                                      refused = std::move(refused)](const lan::LanNode& node,
                                                                    const std::stop_token& stop) {
                    std::string error;
                    if (!node.answerJoinAsk(stop, hostId, answer, error) &&
                        !stop.stop_requested()) {
                        refused(std::move(error));
                    }
                });
            },
        .say =
            [this](const std::string& text, bool error) {
                shell_.setToast(text, error);
            }}};
    /// What a launch asks, here or on the openSU the game is started for; before `lan_` as well.
    LaunchQuestions launchQuestions_{
        mailbox_,
        LaunchQuestions::Hooks{
            .pass =
                [this](const std::string& peerId, const lan::wire::LaunchQuestion& question,
                       std::function<void(std::string)> refused) {
                    return lan_.askPeers(
                        [peerId = peerId, question = question, refused = std::move(refused)](
                            const lan::LanNode& node, const std::stop_token& stop) {
                            std::string error;
                            if (!node.passLaunchQuestion(stop, peerId, question, error) &&
                                !stop.stop_requested()) {
                                refused(std::move(error));
                            }
                        });
                },
            .answer =
                [this](const std::string& hostId, const lan::wire::LaunchAnswer& answer,
                       std::function<void(std::string)> refused) {
                    return lan_.askPeers(
                        [hostId = hostId, answer = answer, refused = std::move(refused)](
                            const lan::LanNode& node, const std::stop_token& stop) {
                            std::string error;
                            if (!node.answerLaunchQuestion(stop, hostId, answer, error) &&
                                !stop.stop_requested()) {
                                refused(std::move(error));
                            }
                        });
                },
            .say =
                [this](const std::string& text, bool error) {
                    shell_.setToast(text, error);
                }}};
    /// What a host's port gives for its online game.
    GivenFiles givenFiles_{GivenFiles::Hooks{
        .say =
            [this](const std::string& text, bool isError) {
                shell_.setToast(text, isError);
            },
        .list =
            [this](const std::string& peerId, const std::string& id,
                   LanService::FilesAnswer answer) {
                return lan_.askInstallFiles(peerId, id, std::move(answer));
            },
        .fetch =
            [this](lan::RomImport::Item item) {
                lan::LanNode* node = lan_.node();
                if (node != nullptr) {
                    node->imports().add({std::move(item)});
                }
                return node != nullptr;
            },
        .progress = [this](const std::string& id) -> std::optional<lan::RomImport::Progress> {
            const lan::LanNode* node = lan_.node();
            if (node == nullptr) {
                return std::nullopt;
            }
            const std::vector<lan::RomImport::Progress> all = node->imports().progress();
            const auto found = std::ranges::find(all, id, &lan::RomImport::Progress::id);
            return found == all.end() ? std::nullopt : std::optional{*found};
        }}};
    /// Tells of the battery before it is empty, here and on the paired devices.
    BatteryWarning batteryWarning_{BatteryWarning::Hooks{
        .show =
            [this](ui::Notice notice) {
                shell_.showNotice(std::move(notice));
            },
        .drop =
            [this](const std::string& subject) {
                shell_.dropNotice(subject);
            },
        .tellPeers =
            [this](const lan::wire::BatteryNews& news) {
                static_cast<void>(
                    lan_.askPeers([news](const lan::LanNode& node, const std::stop_token& stop) {
                        node.tellBattery(stop, news);
                    }));
            }}};
    /// Invitations to the online games of fan ports with the SDK, both ways.
    PortInvites portInvites_{PortInvites::Hooks{
        .say =
            [this](const std::string& text, bool isError) {
                shell_.setToast(text, isError);
            },
        .send =
            [this](const std::string& peerId, const lan::wire::PortInvitation& invitation,
                   std::function<void(std::string)> refused) {
                return lan_.askPeers([peerId = peerId, invitation = invitation,
                                      refused = std::move(refused)](const lan::LanNode& node,
                                                                    const std::stop_token& stop) {
                    std::string error;
                    if (!node.invite(stop, peerId, invitation, error) && !stop.stop_requested()) {
                        refused(std::move(error));
                    }
                });
            },
        .games = [this]() -> const std::vector<library::Game>& {
            return library_.games();
        },
        .give =
            [this](const library::Game& game, lan::wire::PortInvitation& invitation) {
                if (lan::LanNode* node = lan_.node()) {
                    giveShared(node->shelf(), game, ports_.share(game), invitation);
                }
            },
        .take =
            [this](const lan::Peer& peer, const lan::wire::Given& given, const std::string& title,
                   const std::string& name, bool programs,
                   std::function<void(const std::filesystem::path&)> here) {
                auto [folder, kept] = ports_.givenPlace(name);
                givenFiles_.take({.host = peer,
                                  .given = given,
                                  .title = title,
                                  .folder = std::move(folder),
                                  .name = std::move(kept),
                                  .programs = programs,
                                  .here = std::move(here)});
            },
        .refusal =
            [this](const lan::wire::PortProgram& program) {
                std::string why;
                static_cast<void>(copyPlaces_.folderFor(copyOf(program), why));
                return why;
            },
        .install =
            [this](const std::filesystem::path& arrived, const lan::wire::PortProgram& program) {
                std::string why;
                const std::optional<std::filesystem::path> folder =
                    copyPlaces_.folderFor(copyOf(program), why);
                if (folder) {
                    why = settlePort(arrived, *folder, program);
                }
                if (why.empty()) {
                    reloadCatalog();
                }
                return why;
            },
        .join =
            [this](const library::Game& game, const std::string& code,
                   const std::filesystem::path& given) {
                portOnline_.join(game, code, given);
            }}};
    /// This openSU on the LAN while LAN is on: pairing, and the paired openSUs' games.
    LanService lan_{
        LanService::Places{.bookFile = files_.lanBookFile(),
                           .bookIsCopy = files_.copied(),
                           .lockFile = files_.lanLockFile(),
                           .secrets = files_.secrets(environment_.keyring),
                           .coverCache = resolved_.cacheDir / "lan",
                           .port = settings_.lanPort,
                           .saves = saveSharing_.engine(),
                           .profiles = profiles_.book(),
                           .roms = LanRoms::importSetup(files_.stateDir() / "lan-roms", romTree_)},
        preferences_,
        shell_.screens().navigator(),
        sounds_,
        remoteGames_,
        integrations_.current().lan,
        LanService::Hooks{
            .say =
                [this](const std::string& text, bool isError) {
                    shell_.setToast(text, isError);
                },
            .remoteChanged =
                [this] {
                    reloadCatalog();
                },
            .romsChanged =
                [this] {
                    lanRoms_.progressed();
                },
            .play =
                [this](const lan::Peer& peer, const lan::wire::PlayChoice& choice,
                       const std::string& profile, bool linked, const lan::StreamKeys& keys) {
                    return remotePlay_.offer(peer, choice, profile, linked, keys);
                },
            .playStatus =
                [this](const lan::Peer& peer, const std::string& game) {
                    return remotePlay_.playStatus(peer, game);
                },
            .close =
                [this](const lan::Peer& peer, const std::string& game) {
                    return closeAsks_.ask(peer, game);
                },
            .invited =
                [this](const lan::Peer& peer, const lan::wire::Invitation& game) {
                    return remotePlay_.invited(peer, game);
                },
            .portInvited =
                [this](const lan::Peer& peer, const lan::wire::PortInvitation& invitation) {
                    portInvites_.received(peer, invitation);
                    rest_.wake();
                },
            .batteryLow =
                [this](const lan::Peer& peer, const lan::wire::BatteryNews& news) {
                    batteryWarning_.received(peer.name, news);
                    rest_.wake();
                },
            .joinAsked =
                [this](const lan::Peer& peer, const lan::wire::JoinAsk& ask) {
                    return passedAsks_.passed(peer, ask);
                },
            .joinAnswered =
                [this](const lan::Peer& peer, const lan::wire::JoinAnswer& answer) {
                    return remotePlay_.answeredThere(peer, answer);
                },
            .launchAsked =
                [this](const lan::Peer& peer, const lan::wire::LaunchQuestion& question) {
                    return launchQuestions_.passed(peer, question);
                },
            .launchAnswered =
                [this](const lan::Peer& peer, const lan::wire::LaunchAnswer& answer) {
                    return launchQuestions_.answeredThere(peer, answer);
                },
            .fileAsked =
                [this](const lan::Peer& peer, const lan::wire::FileAsk& ask) {
                    return hostFiles_.asked(peer, ask);
                },
            .fileStepped =
                [this](const lan::Peer& peer, const lan::wire::FileStep& step, std::string& why) {
                    return guestFiles_.step(peer, step, why);
                },
            .frameGenModules = [this](std::string& why) -> std::optional<std::string> {
                const std::optional<std::filesystem::path> dll = losslessDll();
                if (!dll) {
                    why = "Lossless Scaling is not installed here";
                    return std::nullopt;
                }
                return RemoteFrameGen::pack(*dll, why);
            },
            .logins = {.missing =
                           [this](lan::wire::LoginStore store) {
                               return missingLogin(store);
                           },
                       .exported =
                           [this](lan::wire::LoginStore store, std::string& why) {
                               return exportedLogin(store, why);
                           }},
            .heard =
                [this] {
                    rest_.wake();
                }}};
    /// What play together asks the player here.
    TogetherQuestions togetherQuestions_{shell_.screens().navigator(), sounds_, remotePlay_,
                                         passedAsks_, portInvites_};
    /// A remote game asked for while its host plays it or another.
    BusyHost busyHost_{
        shell_.screens().navigator(), lan_,
        BusyHost::Hooks{.say =
                            [this](const std::string& text, bool error) {
                                shell_.setToast(text, error);
                            },
                        .launch =
                            [this](const library::Game& game, const LaunchRequest& request) {
                                static_cast<void>(launch(game, request));
                            }}};
    /// Games installed on paired openSUs from this one.
    InstallElsewhere installElsewhere_{
        shell_.screens().navigator(), sounds_,
        InstallElsewhere::Hooks{.remote =
                                    [this] {
                                        return remoteInstalls();
                                    },
                                .versions =
                                    [this](const library::Game& game) {
                                        return library::copiesOf(library_.games(), game);
                                    },
                                .say =
                                    [this](const std::string& text, bool error) {
                                        shell_.setToast(text, error);
                                    },
                                .openDownloads =
                                    [this](const std::string& key) {
                                        openDownloads(key);
                                    },
                                .gameRunning =
                                    [this] {
                                        return shell_.inGame();
                                    }}};
    /// A paired openSU's Install games page, opened from Devices.
    InstallGamesController installGames_{InstallGamesController::Place{shell_.screens().navigator(),
                                                                       shell_.screens().chrome(),
                                                                       shell_.screens().images()},
                                         sounds_, installElsewhere_, [this] {
                                             return remoteInstalls();
                                         }};
    /// The details page's Saves fact and row for saves shared with paired openSUs.
    SharedSaves sharedSaves_{saveSharing_, shell_.screens().navigator(), sounds_};
    /// Settings › System › Profiles and saves.
    SaveSettings saveSettings_{SaveSettings::Services{.sharing = saveSharing_,
                                                      .preferences = preferences_,
                                                      .paths = paths_,
                                                      .navigator = shell_.screens().navigator(),
                                                      .keyboard = keyboardPad_,
                                                      .sounds = sounds_},
                               files_.secrets(environment_.keyring)};
    /// Settings › System › Profiles and saves.
    ProfileSettings profileSettings_{
        profiles_.book(), shell_.screens().navigator(), keyboardPad_, sounds_,
        ProfileSettings::Hooks{.say =
                                   [this](const std::string& text, bool error) {
                                       shell_.setToast(text, error);
                                   },
                               .play =
                                   [this](const std::string& id) {
                                       switchProfile(id);
                                   },
                               .peerName =
                                   [this](const std::string& peerId) {
                                       return lan_.peerName(peerId);
                                   },
                               .unlink =
                                   [this](const std::string& profileId, const std::string& peerId) {
                                       lanProfiles_.unlink(profileId, peerId);
                                   }}};
    /// Settings › Network › LAN.
    LanSettings lanSettings_{lan_,         preferences_, shell_.screens().navigator(),
                             keyboardPad_, sounds_,      host_.rootHelper != nullptr};
    /// Where a paired openSU's install copied here goes, and whether it can be taken over.
    CopyPlaces copyPlaces_{CopyPlaces::Places{
        .dataDir = environment_.dataDir,
        .epicDefault =
            library::epic::legendaryInstallDir(environment_.legendaryConfigDir, environment_.home),
        .storeFolder =
            [this](library::Source store) {
                return preferences_.values().installFolders.effective(store);
            },
        .gameFolders =
            [this] {
                return resolved_.gameFolders;
            }}};
    /// ROMs offered to paired openSUs, and those of theirs imported here.
    LanDrive lanDrive_{
        lan_.door(),
        LanDrive::Places{.cache = resolved_.cacheDir / "lan-drive",
                         .data = environment_.dataDir / "lan-drive",
                         .helper =
                             launch::resolveExecutable("fusermount3", environment_.executablePath)},
        LanDrive::Hooks{.say =
                            [this](const std::string& text, bool isError) {
                                shell_.setToast(text, isError);
                            },
                        .launch =
                            [this](const library::Game& game) {
                                return launch(
                                    game, LaunchRequest{.profile = profiles_.book().active().id});
                            },
                        .end =
                            [this](const std::string& id, const std::string& why) {
                                (void)closeGameHere(id, why);
                            }}};
    LanRoms lanRoms_{
        lan_, paths_, romTree_, resolved_.home,
        LanRoms::Hooks{
            .say =
                [this](const std::string& text, bool isError) {
                    shell_.setToast(text, isError);
                },
            .romFolders =
                [this] {
                    return library::romRootsOf(resolved_);
                },
            .addRomFolder =
                [this](const std::filesystem::path& folder) {
                    addRomFolder(folder);
                },
            .bios =
                [this](std::string_view system) {
                    return emulatorSettings_.biosOf(system);
                },
            .biosToShare =
                [this](std::string_view system) {
                    return emulatorSettings_.biosToShare(system);
                },
            .biosFolder =
                [this] {
                    return emulatorSettings_.biosFolder();
                },
            .reloadCatalog =
                [this] {
                    reloadCatalog();
                },
            .takesCopy =
                [this](std::string_view store) {
                    return copyPlaces_.takes(store);
                },
            .installing =
                [this](const library::Game& game) {
                    return std::ranges::any_of(everyCopy(game), [this](const library::Game& copy) {
                        return std::ranges::any_of(library::buildsOf(copy),
                                                   [this](const library::Game& build) {
                                                       return panels_.installs().underWay(build);
                                                   });
                    });
                },
            .copyFolder =
                [this](const lan::wire::InstallCopy& install, std::string& why) {
                    return copyPlaces_.folderFor(install, why);
                },
            .adopt =
                [this](const library::Game& game, const std::filesystem::path& folder,
                       std::string_view platform) {
                    return panels_.installs().adopt(game, folder, platform);
                }}};
    /// Profiles copied to and from paired openSUs, and their links.
    LanProfiles lanProfiles_{
        lan_,
        profiles_.book(),
        saveSharing_.engine(),
        shell_.screens().navigator(),
        sounds_,
        LanProfiles::Hooks{.say =
                               [this](const std::string& text, bool isError) {
                                   shell_.setToast(text, isError);
                               },
                           .become =
                               [this](const std::string& id, const std::string& theirs,
                                      const std::string& peer, std::string& error) {
                                   if (launches_.count() > 0) {
                                       error = "close the game that is running first";
                                       return false;
                                   }
                                   return profiles_.become(id, theirs, peer, error);
                               }}};
    /// Paired openSUs' asks for this one's store sign-ins, put to the player.
    LanLoginAsks lanLoginAsks_{lan_, shell_.screens().navigator(), sounds_,
                               [this](const std::string& text, bool isError) {
                                   shell_.setToast(text, isError);
                               }};
    /// A netplay session on this machine, however it was agreed.
    NetplayRun netplayRun_{
        NetplayRun::Places{.sessionSaves = files_.stateDir() / "netplay" / "saves",
                           .sessionFile = files_.stateDir() / "netplay" / "session.json"},
        NetplayRun::Hooks{
            .say =
                [this](const std::string& text, bool isError) {
                    shell_.setToast(text, isError);
                },
            .profileSaves =
                [this] {
                    return profileRunnerSaves(profiles_.book().active().id);
                },
            .launch =
                [this](const library::Game& game, const std::filesystem::path& saves) {
                    return launchSession(game, saves);
                },
            .coreOptions =
                [this](const library::Game& game) {
                    return netplayOptionsOf(game);
                },
            .biosFolder =
                [this] {
                    return emulatorSettings_.biosFolder();
                },
            .coreBios =
                [this](const library::Game& game) {
                    return netplayBiosOf(game);
                },
            .catalogEntry =
                [this](std::string_view id) {
                    return emulatorSettings_.catalog().find(id);
                }}};
    /// Playing a ROM linked with a paired openSU.
    LanNetplay lanNetplay_{
        lan_, shell_.screens().navigator(), sounds_, netplayRun_,
        LanNetplay::Hooks{.say =
                              [this](const std::string& text, bool isError) {
                                  shell_.setToast(text, isError);
                              },
                          .games = [this]() -> const std::vector<library::Game>& {
                              return library_.games();
                          },
                          .sessionPort =
                              [this] {
                                  return retro_.netplayPort();
                              }}};
    /// Playing a ROM with a friend over the internet, by code.
    OnlinePlay onlinePlay_{
        shell_.screens().navigator(),
        shell_.codeText(),
        sounds_,
        netplayRun_,
        keyboardPad_,
        preferences_,
        environment_.dataDir / "zerotier",
        OnlinePlay::Hooks{.say =
                              [this](const std::string& text, bool isError) {
                                  shell_.setToast(text, isError);
                              },
                          .games = [this]() -> const std::vector<library::Game>& {
                              return library_.games();
                          },
                          .copy =
                              [this](const std::string& text) {
                                  window_->setClipboard(text);
                              },
                          .streams =
                              [this] {
                                  return remotePlay_.hosting().empty() && !launches_.running();
                              },
                          .hostStream =
                              [this](const library::Game& game, OnlineWay way) {
                                  return streamOnline(game, std::move(way));
                              },
                          .playStream =
                              [this](const std::string& title, OnlineWay way) {
                                  playOnline(title, std::move(way));
                              }}};
    /// The online games of fan ports with the SDK.
    PortOnline portOnline_{
        shell_.screens().navigator(),
        shell_.codeText(),
        sounds_,
        ports_,
        keyboardPad_,
        PortOnline::Hooks{
            .say =
                [this](const std::string& text, bool isError) {
                    shell_.setToast(text, isError);
                },
            .copy =
                [this](const std::string& text) {
                    window_->setClipboard(text);
                },
            .start =
                [this](const library::Game& game, const port::Go& go) {
                    static_cast<void>(
                        launch(game, LaunchRequest{.profile = profiles_.book().active().id,
                                                   .online = go}));
                },
            .peers =
                [this] {
                    return lan_.announced();
                },
            .invite =
                [this](const lan::Peer& peer, const library::Game& game, const std::string& code) {
                    portInvites_.send(peer, game, code);
                }}};
    /// The Settings screen's Plugins category.
    PluginSettings pluginSettings_{
        plugins_,
        pluginDownloads_,
        shell_.screens().navigator(),
        sounds_,
        environment_.home,
        PluginSettings::Hooks{.account =
                                  [this](library::Source source, PluginAccountJob::Task task) {
                                      changePluginAccount(source, task);
                                  },
                              .say =
                                  [this](const std::string& text, bool isError) {
                                      shell_.setToast(text, isError);
                                  }}};
    /// GE-Proton and umu-launcher kept current under the data dir, off the loop; read only in a
    /// hidden run.
    WineRunners wineRunners_{
        resolved_.dataDir, resolved_.cacheDir, resolved_.geProtonRelease, settings_.hidden,
        WineRunners::Hooks{.say =
                               [this](const std::string& text, bool isError) {
                                   shell_.setToast(text, isError);
                               },
                           .changed =
                               [this] {
                                   wineSettings_.rescan();
                                   prefixUpdates_.look();
                               },
                           .wanted =
                               [this] {
                                   const settings::Integrations& in = integrations_.current();
                                   return std::ranges::any_of(
                                       settings::wineSources, [&](library::Source source) {
                                           return in.runsOnWine(source) &&
                                                  library::isReady(library_.sources(), source);
                                       });
                               },
                           .keepCurrent =
                               [this] {
                                   return preferences_.values().keepGeProtonCurrent;
                               },
                           .inUse =
                               [this] {
                                   return wineSettings_.inUse();
                               },
                           .gameRunning =
                               [this] {
                                   return launches_.running() || prefixUpdates_.running();
                               },
                           .chosen =
                               [this] {
                                   return wineSettings_.chosen();
                               },
                           .moved =
                               [this](const WineRunners::Moved& moved) {
                                   wineSettings_.follow(moved);
                               }}};
    /// Settings › Runners › Wine, and the runner and prefix a Windows launch gets.
    WineSettings wineSettings_{
        preferences_, resolved_, integrations_.current(), wineRunners_,
        WineSettings::Hooks{.say =
                                [this](const std::string& text, bool isError) {
                                    shell_.setToast(text, isError);
                                },
                            .games =
                                [this] {
                                    return library_.games();
                                },
                            .gameRunning =
                                [this] {
                                    return launches_.running();
                                }}};
    /// Each added integration's rows in Settings: Steam's mode, the Remove rows.
    IntegrationSettings integrationSettings_{integrations_, shell_.screens().navigator(),
                                             [this] {
                                                 applyIntegrations();
                                             },
                                             [this] {
                                                 integrationWizard_.switchSteam();
                                             }};
    /// Settings › Library › Artwork and its key keyboard.
    ArtworkSettings artworkSettings_{
        steamGridDbAccount_, ArtworkSettings::Entry{shell_.screens().navigator(), keyboardPad_},
        ArtworkSettings::Services{preferences_, consoleThemes_, sounds_},
        ArtworkSettings::Hooks{[this](const std::string& text, bool isError) {
                                   shell_.setToast(text, isError);
                               },
                               [this] {
                                   reloadCatalog();
                               },
                               [this] {
                                   requestArtwork();
                               }}};
    /// The player's RetroAchievements account and Settings › Game settings › Achievements.
    RetroAchievementsAccount retroAchievements_{
        secrets::SecretStore{environment_.configDir / secrets::secretsFolder, environment_.keyring},
        environment_.achievementsServer};
    AchievementSettings achievementSettings_{
        AchievementSettings::Parts{.account = retroAchievements_,
                                   .navigator = shell_.screens().navigator(),
                                   .keyboard = keyboardPad_,
                                   .sounds = sounds_,
                                   .say = [this](const std::string& text, bool isError) {
                                       shell_.setToast(text, isError);
                                   }}};
    /// The themes to get; before the theme in force is opened, as it clears what a killed run left.
    catalogue::Downloads themeDownloads_{catalogue::Downloads::Places{
        .folder = environment_.dataDir / "interface-themes",
        .index = environment_.dataDir / "theme-catalogue" / "index.json",
        .repository = environment_.themesRepository.empty() ? std::string{theme::themesRepository}
                                                            : environment_.themesRepository,
        .kind = theme::themeKind(),
        .check = theme::refusalOf,
        .key = environment_.themesRepository.empty()
                   ? net::feedKey
                   : net::feedKeyOf(environment_.themesKey).value_or(net::feedKey)}};
    /// Settings › Appearance › Interface theme, and the theme in force.
    InterfaceThemeSettings interfaceThemeSettings_{
        preferences_, environment_.assetsDir / "interface-themes",
        environment_.dataDir / "interface-themes", [this] {
            applyLayout();
        }};
    /// Settings › Audio › Interface sounds and Menu music.
    InterfaceSoundSettings interfaceSoundSettings_{preferences_, consoleThemes_.iisu(),
                                                   interfaceThemeSettings_, [this] {
                                                       applyLayout();
                                                   }};
    /// The browser's shortcuts: their Settings page, and Quick settings' rows that open them.
    BrowserShortcuts browserShortcuts_{
        preferences_, shell_.screens().navigator(), keyboardPad_, sounds_,
        BrowserShortcuts::Hooks{.game = [this]() -> const library::Game* {
                                    return shell_.inGame() ? &gamePlaying() : nullptr;
                                },
                                .offered =
                                    [this] {
                                        return hasWebBrowser() && hostsGames_ &&
                                               !remotePlay_.streaming();
                                    },
                                .open =
                                    [this](const std::string& address, std::string& failure) {
                                        quickPanel_.close();
                                        return openWebPage(address, {}, {}, failure);
                                    },
                                .changed =
                                    [this] {
                                        settingsScreen_.refresh();
                                    },
                                .say =
                                    [this](const std::string& text, bool error) {
                                        shell_.setToast(text, error);
                                    }}};
    /// The Settings screen, reached from the options panel.
    SettingsController settingsScreen_{
        shell_.screens().navigator(),
        shell_.screens().chrome(),
        SettingsController::Services{paths_,
                                     shortcutEditor_,
                                     emulatorSettings_,
                                     layerSettings_,
                                     layered_,
                                     steamLibrarySettings_,
                                     pluginSettings_,
                                     shortcutSettings_,
                                     browserShortcuts_,
                                     mappings_,
                                     wineSettings_,
                                     integrationSettings_,
                                     artworkSettings_,
                                     achievementSettings_,
                                     interfaceSoundSettings_,
                                     interfaceThemeSettings_,
                                     lanSettings_,
                                     lanRoms_,
                                     lanProfiles_,
                                     onlinePlay_,
                                     saveSettings_,
                                     profileSettings_,
                                     shelfOptions_,
                                     wiiRemoteSettings_,
                                     systemControls_,
                                     settings_.controlChannel ? &agentAccess_ : nullptr,
                                     notificationSettings_,
                                     quickLayout_,
                                     integrations_,
                                     shell_.screens().images()},
        sounds_,
        preferences_,
        environment_,
        SettingsController::Hooks{[this] {
                                      applyLayout();
                                  },
                                  [this] {
                                      reloadCatalog();
                                  },
                                  [this] {
                                      return Installs::ownFolders(
                                          resolved_,
                                          integrations_.current().steam ==
                                                  settings::SteamUse::Fumarole
                                              ? steamLibrarySettings_.ownLibrary()
                                              : steamLibrarySettings_.defaultLibrary(),
                                          integrations_.current());
                                  },
                                  [this](const std::string& text, bool isError) {
                                      shell_.setToast(text, isError);
                                  },
                                  [this] {
                                      libraryFoldersChanged();
                                  },
                                  [this] {
                                      return guideMenu_.isOpen();
                                  },
                                  [this] {
                                      updatesScreen_.open();
                                  },
                                  [this] {
                                      return updatesScreen_.summary();
                                  },
                                  [this] {
                                      return updatesScreen_.covers();
                                  },
                                  openSearch(),
                                  [this] {
                                      return &devices_;
                                  },
                                  [this] {
                                      themes_.open();
                                  },
                                  [this] {
                                      return themes_.updates();
                                  },
                                  [this] {
                                      return romChecks_.damagedFiles();
                                  }}};
    /// fumarole's Steam sign-in, for the integration wizard.
    FumaroleSignIn fumaroleSignIn_{library::fumarole::Installs::find(environment_).program,
                                   environment_.cacheDir / "fumarole" / "sign-in-qr.png"};
    /// Adding an integration from Library's Add page, Steam through its steps.
    IntegrationWizard integrationWizard_{
        integrations_,
        shell_.screens().navigator(),
        shell_.screens().chrome(),
        shell_.screens().images(),
        fumaroleSignIn_,
        IntegrationWizard::Hooks{
            .add =
                [this](const settings::IntegrationChoices& choices) {
                    // The friends listed may be another account's.
                    friendsService_.drop();
                    // Unchanged choices mean a store in force just signed in, which is asked anew.
                    if (!integrations_.choose(choices)) {
                        catalogLoader_.refreshAnew();
                    }
                    applyIntegrations();
                },
            .signIn =
                [this](Store store) {
                    startSignIn(store);
                },
            .toast =
                [this](const std::string& text, bool error) {
                    shell_.setToast(text, error);
                },
            .fumaroleAccount =
                [this] {
                    return library::fumarole::Installs::find(environment_).account();
                },
            .peers =
                [this] {
                    return lan_.announced();
                },
            .askLogin =
                [this](std::string peerId, lan::wire::LoginStore store, std::stop_token cancel,
                       IntegrationWizard::LoginAnswer answer) {
                    return lan_.askLogin(std::move(peerId), store, std::move(cancel),
                                         std::move(answer));
                },
            .kept =
                [this](Store store) {
                    return signIn_.kept(store);
                },
            .heroicHas =
                [this](Store store) {
                    return signIn_.heroicHas(store);
                },
            .takeFromHeroic =
                [this](Store store) {
                    runSignIn(store, [this, store] {
                        return signIn_.takeFromHeroic(store);
                    });
                },
            .take =
                [this](Store store, std::string given) {
                    runSignIn(store, [this, store, given = std::move(given)]() mutable {
                        SignInResult result = signIn_.take(store, given);
                        secrets::wipe(given);
                        return result;
                    });
                }}};
    /// Library's Add tile and the page it opens: the integrations not added, and what adds games.
    LibraryAdditions libraryAdditions_{
        integrations_, shell_.screens().navigator(), shell_.screens().chrome(),
        LibraryAdditions::Hooks{.addGame =
                                    [this] {
                                        ownGames_.openAdd();
                                    },
                                .addGameFolder =
                                    [this] {
                                        settingsScreen_.addGameFolder();
                                    },
                                .addRomFolder =
                                    [this] {
                                        settingsScreen_.addRomFolder();
                                    },
                                .importFromLan =
                                    [this] {
                                        settingsScreen_.openLanImport();
                                    },
                                .newFolder =
                                    [this] {
                                        folders_.newFolder({});
                                    },
                                .newAutoFolder =
                                    [this] {
                                        folders_.newAutoFolder();
                                    },
                                .addIntegration =
                                    [this](std::string_view entry) {
                                        integrationWizard_.start(entry);
                                    },
                                .unsignedStores =
                                    [this] {
                                        return unsignedStores();
                                    },
                                .signIn =
                                    [this](library::Source source) {
                                        signInTo(source);
                                    }}};
    std::unique_ptr<gamepad::PadSource> pads_{gamepad::openPadSource(
        PadOwner::padsFor(environment_.dataDir, settings_.hidden, settings_.television))};
    /// Who has the pads: the shell, the running launch with its mapping, or another window.
    /// Main loop only.
    PadOwner padOwner_{*pads_, shell_.chords()};
    /// The game whose mapping the held pads play with (`padsFollowFront`).
    std::string padsGame_;
    /// Touches at the left edge stay the shell's over a game.
    EdgeTouch edgeTouch_;
    /// Where the real Wii Remotes are looked for, for Settings › Devices › Controllers and a Wii
    /// game's launch.
    device::HidPlaces hidPlaces_{device::HidPlaces::of(environment_.dataDir, settings_.hidden)};
    device::UsbPlaces usbPlaces_{device::UsbPlaces::of(environment_.dataDir, settings_.hidden)};
    /// Settings › Devices › Controllers › Wii Remotes, which sets the remotes' pointer range on the
    /// pads.
    WiiRemoteSettings wiiRemoteSettings_{preferences_, *pads_};
    /// A Wii Remote pointing at the screen as the shell's pointer.
    PointingPads pointingPads_{
        PointingPads::Hooks{[this](float x, float y) {
                                const gpu2d::PixelSize size = window_->size();
                                window_->movePointer({x * static_cast<float>(size.width),
                                                      y * static_cast<float>(size.height)});
                            },
                            [this](float x, float y, bool down) {
                                const gpu2d::PixelSize size = window_->size();
                                window_->pressPointer({x * static_cast<float>(size.width),
                                                       y * static_cast<float>(size.height)},
                                                      SDL_BUTTON_LEFT, down);
                            },
                            [this] {
                                window_->leavePointer();
                            }}};
    /// The pads as Settings › Devices › Controllers lists them.
    ControllerRoster roster_{environment_.controllerStandIns.empty()
                                 ? ControllerRoster::Sources{[this] {
                                                                 return pads_->connected();
                                                             },
                                                             [this](const gamepad::PadInfo& pad) {
                                                                 return pads_->battery(pad);
                                                             }}
                                 : ControllerRoster::standIns(environment_.controllerStandIns)};
    /// The handheld's stick lights, set to the saved choice at start.
    RingLightSettings ringLights_{
        preferences_,
        resolved_.ledsStandIn.empty() ? device::RingLights::find()
                                      : device::RingLights::find(resolved_.ledsStandIn),
        host_.rootHelper.get(),
        RingLightSettings::Hooks{
            .refused =
                [this](const std::string& why) {
                    shell_.setToast("Couldn't change the stick lights. " + ui::sentence(why), true);
                },
            .allowColours =
                [this] {
                    if (rootHelperInstall_) {
                        rootHelperInstall_->begin();
                    }
                }}};
    NotificationSettings notificationSettings_{preferences_, [this] {
                                                   return throughFumarole();
                                               }};
    /// Whether agents may use this device.
    AgentAccess agentAccess_{
        preferences_, host_.rootHelper.get(),
        AgentAccess::Hooks{.refused =
                               [this](const std::string& why) {
                                   shell_.setToast("Couldn't change logins from elsewhere. " +
                                                       ui::sentence(why),
                                                   true);
                               },
                           .installHelper =
                               [this] {
                                   if (rootHelperInstall_) {
                                       rootHelperInstall_->begin();
                                   }
                               }}};
    /// The link held steady while a game streams from or to this device.
    LinkKeeper linkKeeper_{host_.rootHelper.get(),
                           LinkKeeper::Hooks{.streams =
                                                 [this] {
                                                     return remotePlay_.streaming() ||
                                                            !remotePlay_.guests().empty();
                                                 },
                                             .steady =
                                                 [this] {
                                                     return preferences_.values().steadyWifi;
                                                 }}};
    /// The screen and the stick lights off, picked or untouched for long.
    ScreenOff screenOff_{openScreenPower(settings_.loginSession && !settings_.hidden,
                                         environment_.insideGamescope,
                                         environment_.gamescopeWaylandDisplay),
                         [this](bool off) {
                             ringLights_.setDark(off);
                         }};
    /// The pads' events of this pass (`followScreenOff`).
    std::vector<gamepad::Event> padEvents_;
    /// Each pad's calibration, handed to the pads at start.
    PadCalibrationFlow padCalibration_{shell_.screens().navigator(),
                                       preferences_,
                                       *pads_,
                                       sounds_,
                                       environment_.stateDir / "calibration",
                                       [this](const std::string& text, bool isError) {
                                           shell_.setToast(text, isError);
                                       }};
    TriggerFollow triggerFollow_{
        environment_.stateDir / "trigger-follow.json",
        {.takePulls =
             [this] {
                 std::map<std::string, gamepad::TriggerPulls> byKey;
                 std::map<std::string, gamepad::TriggerPulls> byPad = pads_->takePulls();
                 for (const gamepad::PadInfo& pad : pads_->connected()) {
                     if (const auto pulls = byPad.find(pad.id); pulls != byPad.end()) {
                         byKey.insert_or_assign(pad.calibration, std::move(pulls->second));
                     }
                 }
                 return byKey;
             },
         .saved = [this]() -> const gamepad::PadCalibrations& {
             return preferences_.values().padCalibrations;
         },
         .keep =
             [this](gamepad::PadCalibrations calibrations) {
                 preferences_.values().padCalibrations = calibrations;
                 preferences_.save();
                 pads_->setCalibrations(std::move(calibrations));
             }}};
    GyroCalibration gyroCalibration_{preferences_, *pads_,
                                     [this](const std::string& text, bool isError) {
                                         shell_.setToast(text, isError);
                                     }};
    /// The installer for openSU's own package; null where openSU cannot update itself.
    std::unique_ptr<update::PackageInstaller> packageInstaller_{
        update::systemPackageInstaller(environment_.executable, environment_.program)};
    /// openSU's own update; null where openSU cannot update itself.
    std::unique_ptr<update::SelfUpdate> selfUpdate_{makeSelfUpdate()};
    /// When openSU next looks for a newer release of itself.
    std::chrono::steady_clock::time_point nextUpdateCheck_{};
    /// How the openSU OS image's updater is reached; null off the image.
    std::unique_ptr<update::OsImageTransport> osImageTransport_{update::systemOsImageTransport()};
    /// The OS image's update; null off the image.
    std::unique_ptr<update::OsImage> osImage_{
        osImageTransport_ ? std::make_unique<update::OsImage>(*osImageTransport_) : nullptr};
    /// The player's Flatpaks' updates; null where there is no Flatpak.
    std::unique_ptr<update::FlatpakUpdates> flatpaks_{makeFlatpakUpdates()};
    /// The Updates pane: the Downloads screen's Updates tab, also reached from Settings › System ›
    /// About.
    UpdatesController updatesScreen_{
        shell_.screens().navigator(),
        UpdatesController::Jobs{
            .self = selfUpdate_.get(), .os = osImage_.get(), .flatpaks = flatpaks_.get()},
        UpdatesController::Hooks{
            .say =
                [this](const std::string& text, bool isError) {
                    shell_.setToast(text, isError);
                },
            .games =
                [this] {
                    std::vector<UpdatesController::GameUpdate> found;
                    const DownloadsBoard& board = downloadsScreen_.board();
                    for (const library::Game& game : library::updatable(library_.games())) {
                        const std::string key = library::buildKey(game);
                        const bool updating = board.updating(key);
                        found.push_back({key, library::buildTitle(game),
                                         std::string{library::label(game.source)},
                                         updating ? board.progress(key) : std::nullopt,
                                         updating ? board.amounts(key) : std::string{}});
                    }
                    return found;
                },
            .updateGame =
                [this](const std::string& id) {
                    if (const library::Game* game = ownGame(library::gameOfKey(id))) {
                        updateRequest_.request(library::buildNamed(*game, id));
                    }
                },
            .updateGames =
                [this] {
                    updateRequest_.requestAll(library::updatable(library_.games()));
                },
            .emulators =
                [this] {
                    std::vector<UpdatesController::EmulatorUpdate> found;
                    const DownloadsBoard& board = downloadsScreen_.board();
                    for (const EmulatorDownloads::Update& update : emulatorDownloads_.updates()) {
                        const std::string key = emulatorDownloadKey(update.id);
                        found.push_back({update.id, emulatorDownloads_.nameOf(update.id),
                                         update.have.version, update.newest.version,
                                         board.progress(key), board.amounts(key)});
                    }
                    return found;
                },
            .updateEmulator =
                [this](const std::string& id) {
                    return emulatorDownloads_.start(id);
                },
            .emulatorCheck =
                [this] {
                    return emulatorSettings_.checkText();
                },
            .checkEmulators =
                [this] {
                    emulatorDownloads_.checkUpdates();
                },
            .openDownload =
                [this](const std::string& id, bool emulator) {
                    // A game's id is its row's key.
                    openDownloads(emulator ? emulatorDownloadKey(id) : id);
                },
            .show =
                [this] {
                    downloadsScreen_.show(DownloadsPane::Updates);
                },
            .shown =
                [this] {
                    return downloadsScreen_.isOpen() &&
                           downloadsScreen_.pane() == DownloadsPane::Updates;
                }}};
    /// What is connected, whose rows are on pages of Settings.
    DevicesController devices_{
        shell_.screens().navigator(),
        DevicesController::Services{bluetooth_.get(), roster_, outputs_, screenSound_,
                                    padCalibration_, gyroCalibration_, host_.screens.get(),
                                    backButtons_, wifi_.get(), &keyboardPad_, &resolution_, &tv_},
        sounds_,
        DevicesController::Hooks{
            [this](const std::string& text, bool isError) {
                shell_.setToast(text, isError);
            },
            [this] {
                return outputLine();
            },
            [this] {
                return device::findWiiRemotes(hidPlaces_);
            },
            [this] {
                return device::findXboxDongles(usbPlaces_);
            },
            [this] {
                openSettingsAt(devicesWifiPage);
            },
            [this] {
                return pairedDevices();
            },
            [this](const std::string& id) {
                static_cast<void>(installGames_.open(id));
            },
            [this](const std::string& id, bool joined) {
                pads_->joinJoyCons(id, joined);
            },
            [this] {
                return settingsScreen_.shownCategory();
            },
            [this](const std::string& page) {
                settingsScreen_.mark(page);
            },
            pads_->grabs() ? std::optional{DevicesController::PadChoices{
                                 .setPlayer =
                                     [this](const std::string& id, std::size_t player) {
                                         setPadPlayer(id, player);
                                     },
                                 .vibration =
                                     [this](const std::string& key) {
                                         const auto& kept = preferences_.values().padVibration;
                                         const auto own = kept.find(key);
                                         return own == kept.end() ? 100 : own->second;
                                     },
                                 .setVibration =
                                     [this](const std::string& key, int percent) {
                                         setPadVibration(key, percent);
                                     },
                                 .colour =
                                     [this](const std::string& key) {
                                         const auto& kept = preferences_.values().padColours;
                                         const auto own = kept.find(key);
                                         return own == kept.end() ? std::string{} : own->second;
                                     },
                                 .setColour =
                                     [this](const std::string& key, const std::string& colour) {
                                         setPadColour(key, colour);
                                     },
                                 .shake =
                                     [this](const std::string& id) {
                                         pads_->rumble(id, identifyRumble);
                                     }}}
                           : std::nullopt}};
    /// Installing session mode: its question and the root step through polkit. Null where there
    /// is no session mode.
    std::unique_ptr<RootInstallController> sessionInstall_{
        host_.session ? std::make_unique<RootInstallController>(
                            shell_.screens().navigator(), *host_.session, sessionModeWords(),
                            host_.polkit.get(), sounds_,
                            [this](const std::string& text, bool isError) {
                                shell_.setToast(text, isError);
                            })
                      : nullptr};
    /// Installing the root helper: its question and the root step through polkit. Null
    /// where there is no helper.
    std::unique_ptr<RootInstallController> rootHelperInstall_{
        host_.rootHelper ? std::make_unique<RootInstallController>(
                               shell_.screens().navigator(), *host_.rootHelper, rootHelperWords(),
                               host_.polkit.get(), sounds_,
                               [this](const std::string& text, bool isError) {
                                   shell_.setToast(text, isError);
                               })
                         : nullptr};
    /// The password polkit asks openSU's own agent for. Null without the agent.
    std::unique_ptr<PolkitPromptController> polkitPrompt_{
        host_.polkit ? std::make_unique<PolkitPromptController>(
                           shell_.screens().navigator(), keyboardPad_, sounds_, *host_.polkit)
                     : nullptr};
    /// What Quick settings holds: its tabs, categories and the Settings rows in them.
    QuickLayoutEditor quickLayout_{preferences_};
    /// The machine's own controls as Settings rows.
    SystemControls systemControls_{
        SystemControls::Services{.volume = volume_,
                                 .brightness = brightness_,
                                 .powerProfiles = host_.powerProfiles.get(),
                                 .sensors = host_.sensors.get(),
                                 .preferences = preferences_,
                                 .lights = ringLights_,
                                 .nightLight = nightLightSupported(),
                                 .blocksSleep = host_.sleep != nullptr,
                                 .turnsScreenOff = screenOff_.offered(),
                                 .loginSession = settings_.loginSession,
                                 .onCharger =
                                     [this] {
                                         const std::optional<device::BatteryStatus>& battery =
                                             machine_.battery().get();
                                         return battery ? std::optional{battery->charging}
                                                        : std::nullopt;
                                     },
                                 .shownScreen =
                                     [this] {
                                         return sizedScreen_;
                                     }},
        SystemControls::Hooks{.applyLayout =
                                  [this] {
                                      applyLayout();
                                  },
                              .refused =
                                  [this](const std::string& text) {
                                      shell_.setToast(text, true);
                                  },
                              .allowRootHelper =
                                  [this] {
                                      if (rootHelperInstall_) {
                                          rootHelperInstall_->begin();
                                      }
                                  }}};
    /// The Quick settings panel at the right edge, over the home screen or a running game.
    QuickSettingsPanel quickPanel_{
        shell_.screens().navigator(),
        QuickSettingsPanel::Services{.layout = quickLayout_,
                                     .settings = settingsScreen_,
                                     .browser = browserShortcuts_,
                                     .system = systemControls_,
                                     .images = shell_.screens().images(),
                                     .keyboard = keyboardPad_,
                                     .layered = layered_,
                                     .devices = devices_,
                                     .chrome = shell_.screens().chrome(),
                                     .machine = machine_,
                                     .preferences = preferences_},
        sounds_,
        QuickSettingsPanel::Hooks{.say =
                                      [this](const std::string& text, bool error) {
                                          shell_.setToast(text, error);
                                      },
                                  .gameRows =
                                      [this](const library::Game& game) {
                                          return EditorRows{[this, game] {
                                                                return details_.settingsRowsOf(
                                                                    game);
                                                            },
                                                            &details_};
                                      },
                                  .game = [this]() -> const library::Game* {
                                      return shell_.inGame() ? &gamePlaying() : nullptr;
                                  },
                                  .search = openSearch()}};
    /// The menu Guide opens, over the home screen or a running game.
    GuideMenuController guideMenu_{
        shell_.screens().navigator(),
        GuideMenuController::Services{host_.power.get(), host_.session.get(), retro_,
                                      shell_.screens().images()},
        sounds_,
        GuideMenuController::Hooks{
            .context =
                [this] {
                    const bool inGame = shell_.inGame();
                    const bool remote = remotePlay_.streaming();
                    const bool here = inGame && !remote;
                    const ui::HomeStyle::Places folders = homeShelf_.places();
                    std::vector<ui::HomePlace> places =
                        ui::homePlaces(homeShelf_.tabs(), folders, shell_.home().listsFolders());
                    std::string place = ui::homePlaceShown(places, browser_.tab(), folders);
                    std::optional<MessageNotices::Newest> message = messageNotices_.newest();
                    std::filesystem::path messagePicture;
                    if (message) {
                        messagePicture = friends_.pictureOf(message->friendId);
                    }
                    return GuideContext{
                        .inGame = inGame,
                        .backLeaves = window_->television() &&
                                      shell_.inputDevice().current() == input::Device::Remote,
                        .remote = remote,
                        .joined = remote && remotePlay_.joined(),
                        .title = remote ? remotePlay_.game().title : launches_.front().title,
                        .places = std::move(places),
                        .place = std::move(place),
                        .gameSettings = inGame,
                        .typesIntoGame = here && typesIntoGames(hostsGames_, embed_),
                        .turnsScreenOff = screenOff_.offered(),
                        .loginSession = settings_.loginSession,
                        .sessionInstalled =
                            !settings_.loginSession && host_.session && host_.session->installed(),
                        .suspends = remote ? remotePlay_.canSuspend()
                                           : here && suspendsItself(launches_.front()),
                        .takesGuests = here && lan_.node() != nullptr && remotePlay_.takesGuests(),
                        .invitable = here ? remotePlay_.notGuests(lan_.announced())
                                          : std::vector<lan::Peer>{},
                        .guests = here ? remotePlay_.guests() : std::vector<lan::Peer>{},
                        .message = std::move(message),
                        .messagePicture = std::move(messagePicture),
                        .closesWithGuest = here && remotePlay_.closesWithGuest(),
                        .seatThere = here ? remotePlay_.seatThere() : std::nullopt,
                        .windows = here ? stageFront_->windows() : std::vector<StageWindow>{},
                        .otherScreen = otherScreen()};
                },
            .goTo =
                [this](const ui::HomeStyle::Press& to) {
                    if (to.folder) {
                        goToFolder(*to.folder);
                    } else {
                        goToSection(to.tab);
                    }
                    shell_.setLibraryOverGame(true);
                },
            .resume =
                [this] {
                    resumeGame();
                },
            .nowPlaying = {.isOpen =
                               [this] {
                                   return nowPlaying_.isOpen();
                               },
                           .open =
                               [this] {
                                   nowPlaying_.open();
                               },
                           .close =
                               [this] {
                                   nowPlaying_.close();
                               }},
            .downloads = {.isOpen =
                              [this] {
                                  return downloadsScreen_.isOpen();
                              },
                          .open =
                              [this] {
                                  downloadsScreen_.open();
                              },
                          .close =
                              [this] {
                                  downloadsScreen_.close();
                              }},
            .settings = {.isOpen =
                             [this] {
                                 return settingsScreen_.isOpen();
                             },
                         .open =
                             [this] {
                                 settingsScreen_.open();
                             },
                         .close =
                             [this] {
                                 settingsScreen_.close();
                             }},
            .online = {.isOpen =
                           [this] {
                               return portOnline_.isOpen();
                           },
                       .open =
                           [this] {
                               portOnline_.open(gamePlaying());
                           },
                       .close =
                           [this] {
                               portOnline_.close();
                           }},
            .mods = {.isOpen =
                         [this] {
                             return mods_.isOpen();
                         },
                     .open =
                         [this] {
                             mods_.open(gamePlaying());
                         },
                     .close =
                         [this] {
                             mods_.close();
                         }},
            .takesMods =
                [this] {
                    return shell_.inGame() && !remotePlay_.streaming() &&
                           ModsController::offers(gamePlaying());
                },
            .conversation = {.isOpen =
                                 [this] {
                                     return friends_.isOpen();
                                 },
                             .open =
                                 [this] {
                                     if (const auto waits = messageNotices_.newest()) {
                                         friends_.answer(waits->friendId);
                                     }
                                 },
                             .close =
                                 [this] {
                                     friends_.close();
                                 }},
            .markRead =
                [this](const std::string& friendId) {
                    friends_.markRead(friendId);
                },
            .openSearch =
                [this] {
                    // The results are Home's or Library's tiles, so the page over them goes.
                    closePages();
                    search_.open();
                    shell_.setLibraryOverGame(true);
                },
            .closeGame =
                [this] {
                    if (remotePlay_.streaming()) {
                        remotePlay_.end();
                    } else {
                        closeRunningGame();
                    }
                },
            .suspendGame =
                [this] {
                    if (remotePlay_.streaming()) {
                        remotePlay_.suspendGame();
                    } else {
                        static_cast<void>(suspendGameHere(launches_.front().id));
                    }
                },
            .openGameSettings =
                [this] {
                    openPlayingSettings();
                },
            .openKeyboard =
                [this] {
                    openGameKeyboard();
                },
            .keepScreenTurn =
                [this] {
                    if (launches_.running()) {
                        layered_.keepScreenTurn(launches_.front());
                    }
                },
            .screenOff =
                [this] {
                    turnScreenOff();
                },
            .installSession =
                [this] {
                    if (sessionInstall_) {
                        sessionInstall_->begin();
                    }
                },
            .minimise =
                [this] {
                    window_->lower();
                },
            .quit =
                [this] {
                    quitAsked_ = true;
                },
            .say =
                [this](const std::string& text, bool isError) {
                    shell_.setToast(text, isError);
                },
            .invite =
                [this](const lan::Peer& peer) {
                    remotePlay_.invite(peer);
                },
            .kick =
                [this](const std::string& peerId) {
                    remotePlay_.kick(peerId);
                },
            .continueHere =
                [this] {
                    remotePlay_.continueHere();
                },
            .pickWindow =
                [this](std::uint64_t window) {
                    return stageFront_->pick(window);
                },
            .portSaves = [this]() -> std::optional<port::Saves> {
                return shell_.inGame() && !remotePlay_.streaming() ? ports_.saves(gamePlaying())
                                                                   : std::nullopt;
            },
            .portAct =
                [this](port::PortLink::Act act) {
                    if (!ports_.act(gamePlaying(), act)) {
                        shell_.setToast("The game has closed.", true);
                    }
                },
            .portOnline = [this]() -> std::optional<std::string> {
                return shell_.inGame() && !remotePlay_.streaming()
                           ? portOnline_.standing(gamePlaying())
                           : std::nullopt;
            },
            .showOn =
                [this](const std::string& id) {
                    showOn(id);
                }}};
    /// Whether the remote picture took the remote game's scaling, taken again after a change.
    bool remoteScaled_{false};
    /// When the game's next picture can be taken; nothing until its maker wakes the loop.
    std::optional<std::chrono::steady_clock::time_point> pictureDue_;
    /// The stage's picture could not be set up in this game.
    bool stagePictureRefused_{false};
    /// The keyboard and mouse could not reach the stage in this game.
    bool stageInputRefused_{false};
    /// Whether the pointer drove the shell last frame, so leaving is said once.
    bool pointerIn_{false};
    /// Whether the primary button or a finger is down.
    bool pointerHeld_{false};
    /// Whether the buttons a finger needs show.
    bool touchShown_{false};
    /// openSU was asked to close and waits for the running game to end.
    bool quitting_{false};
    /// The Guide's Quit openSU, taken by the next `stillOpen` as the OS's close.
    bool quitAsked_{false};
    /// The desktop draws its own volume display, so openSU shows none (`desktopShowsVolume`).
    const bool desktopShowsVolume_{
        VolumeControl::desktopShowsVolume(settings_.loginSession, environment_.currentDesktop)};
    /// The orientation last asked of the screen, so a layout pass asks only on a change.
    std::optional<bool> standing_;
    /// When the touch controls show over the remote game, as its settings say; read while the
    /// game has the controls, unset while it does not.
    std::optional<settings::TouchShow> remoteTouchShow_;
    /// Held directions, from a pad or the keyboard, repeat on one schedule.
    gamepad::DirectionRepeat repeat_;

    /// Created after construction, because it drives this shell.
    std::unique_ptr<ControlChannel> control_;

    /// Started in run(), before the loop, and shut down with the app.
    steam::Client steam_;
    /// The player's SteamGridDB key, handed to `steamGridDb_`; after the Steam client its sign-in
    /// starts and waits on, so its worker ends first.
    SteamGridDbAccount steamGridDbAccount_{SteamGridDbAccount::Parts{
        .secrets = secrets::SecretStore{environment_.configDir / secrets::secretsFolder,
                                        environment_.keyring},
        .source = steamGridDb_,
        .steam =
            [this] {
                return integrationSwitch_.steamInUse();
            },
        .fumarole = library::fumarole::Installs::find(environment_)}};
    /// The stores' free-to-keep offers, read in the background and kept in the cache.
    giveaways::GiveawayBoard giveawayBoard_{resolved_.cacheDir, library::adultGames()};
    /// Claim on a giveaway; after the Steam client whose Big Picture it may show the page in.
    OfferClaim offerClaim_{OfferClaim::Parts{.steam = [this] {
        return integrationSwitch_.steamInUse();
    }}};
    /// The Giveaways screens, opened from Library's tile.
    GiveawaysController giveaways_{GiveawaysController::Parts{
        .navigator = shell_.screens().navigator(),
        .chrome = shell_.screens().chrome(),
        .images = shell_.screens().images(),
        .board = giveawayBoard_,
        .claim = offerClaim_,
        .games = [this]() -> const std::vector<library::Game>& {
            return library_.games();
        },
        .libraryRevision =
            [this] {
                return library_.listings();
            },
        .turnedOn =
            [this] {
                std::vector<library::Source> on;
                for (const library::Source store :
                     {library::Source::Steam, library::Source::Gog, library::Source::Epic}) {
                    if (integrations_.current().lists(store)) {
                        on.push_back(store);
                    }
                }
                return on;
            },
        .ordersHere =
            [this](const giveaways::Offer& offer) {
                return plugins_.programs().claimsIn(offer.store).has_value();
            },
        .order =
            [this](const giveaways::Offer& offer) {
                orderOffer(offer);
            },
        .say =
            [this](std::string text, bool error) {
                shell_.setToast(std::move(text), error);
            }}};
    /// The Settings screen's Steam libraries category; after the client it asks.
    SteamLibrarySettings steamLibrarySettings_{
        SteamLibrarySettings::Sources{steam_.libraries(),
                                      [this] {
                                          return steam_.state() == launch::SteamState::Ready;
                                      },
                                      [this] {
                                          return library::steam::Library::discover(
                                                     resolved_.home, resolved_.steamRoots)
                                              .libraryFolders();
                                      }},
        paths_, resolved_.home,
        SteamLibrarySettings::Hooks{[this](const std::string& text, bool isError) {
            shell_.setToast(text, isError);
        }}};
    /// The window put away while this device hosts games; made once the window shows.
    std::unique_ptr<WindowAway> windowAway_;
    launch::Handoff handoff_;
    /// A Play waiting for its emulator or romset, on the launch card. Main loop only.
    PlayWait playWait_{PlayWait::Hooks{
        .find =
            [this](const std::string& id) {
                return localGame(id);
            },
        .play =
            [this](const library::Game& game, LaunchRequest request) {
                static_cast<void>(launch(game, std::move(request)));
            },
        .show =
            [this](const library::Game& game) {
                panels_.showLaunch(game.title, game.artwork);
            },
        .update =
            [this](std::string line, std::optional<double> fraction) {
                panels_.update(std::move(line), fraction);
            },
        .refuse =
            [this](const std::string& text) {
                shell_.setToast(text, true);
            },
        .progress =
            [this] {
                return emulatorDownloads_.progress();
            },
        .finished =
            [this] {
                return emulatorDownloads_.lastFinished();
            },
        .download =
            [this](const std::string& id) {
                return emulatorDownloads_.start(id);
            },
        .cancelDownload =
            [this](const std::string& id) {
                emulatorDownloads_.cancel(id);
            },
    }};
    /// GOG's and Epic's, asked of the stores, a plugin's games', and ROMs', of RetroAchievements.
    /// Main loop only.
    OnlineAchievements onlineAchievements_{
        OnlineAchievements::Setup{.folder = environment_.dataDir / "achievements",
                                  .dataDir = environment_.dataDir,
                                  .epic = {.legendaryConfig = environment_.legendaryConfigDir},
                                  .pluginOf =
                                      [this](library::Source source) {
                                          return plugins_.programs().clientOf(source);
                                      },
                                  .retroLogin =
                                      [this] {
                                          return retroAchievements_.login();
                                      },
                                  .retroServer = environment_.achievementsServer}};
    /// The games' achievements, from the files Steam, fumarole, the runner and those keep: a
    /// game's page of them, and those the game in front unlocks shown over it. Main loop only.
    AchievementBook achievementBook_{achievementFolders()};
    artwork::WebPictures achievementPictures_{environment_.cacheDir / "artwork" / "achievements"};
    AchievementsController achievements_{
        AchievementsController::Parts{.navigator = shell_.screens().navigator(),
                                      .chrome = shell_.screens().chrome(),
                                      .images = shell_.screens().images(),
                                      .sounds = sounds_,
                                      .book = achievementBook_,
                                      .pictures = achievementPictures_,
                                      .sourceOf = [this](const library::Game& game) {
                                          return achievementsOf(game, OnlineAchievements::forPage);
                                      }}};
    AchievementWatch achievementWatch_{
        achievementBook_,
        AchievementWatch::Hooks{.show =
                                    [this](ui::Notice unlock) {
                                        lucent::info("achievements", "unlocked: {}", unlock.title);
                                        shell_.showNotice(std::move(unlock));
                                    },
                                .picture =
                                    [this](const std::string& url) {
                                        return achievementPictures_.want(url);
                                    },
                                .loading =
                                    [this](const std::string& url) {
                                        return achievementPictures_.loading(url);
                                    }}};
    /// The Steam Workshop of the games fumarole starts: its one session, a game's Workshop pages,
    /// and the wait of a launch for the game's items. Main loop only.
    WorkshopService workshopService_{
        library::fumarole::Installs::find(environment_).program.string(),
        [this](std::uint32_t app) {
            const library::Game* game = storeGame(library::Source::Steam, std::to_string(app));
            return game != nullptr ? game->title : "Steam app " + std::to_string(app);
        }};
    artwork::WebPictures webPictures_{environment_.cacheDir / "artwork" / "web"};
    /// Settings › Appearance › Get more themes.
    ThemesController themes_{ThemesController::Parts{.navigator = shell_.screens().navigator(),
                                                     .chrome = shell_.screens().chrome(),
                                                     .images = shell_.screens().images(),
                                                     .pictures = webPictures_,
                                                     .downloads = themeDownloads_,
                                                     .settings = interfaceThemeSettings_,
                                                     .say =
                                                         [this](std::string text, bool error) {
                                                             shell_.setToast(std::move(text),
                                                                             error);
                                                         },
                                                     .changed =
                                                         [this] {
                                                             settingsScreen_.refresh();
                                                         }}};
    WorkshopController workshop_{
        WorkshopController::Parts{.navigator = shell_.screens().navigator(),
                                  .chrome = shell_.screens().chrome(),
                                  .images = shell_.screens().images(),
                                  .keyboard = keyboardPad_,
                                  .sounds = sounds_,
                                  .service = workshopService_,
                                  .pictures = webPictures_,
                                  .dataDir = environment_.fumaroleDataDir,
                                  .say = [this](const std::string& text, bool isError) {
                                      shell_.setToast(text, isError);
                                  }}};
    ModsController mods_{ModsController::Parts{.navigator = shell_.screens().navigator(),
                                               .chrome = shell_.screens().chrome(),
                                               .images = shell_.screens().images(),
                                               .paths = paths_,
                                               .keyboard = keyboardPad_,
                                               .pictures = webPictures_,
                                               .sounds = sounds_,
                                               .ports = ports_,
                                               .dataHome = environment_.xdgDataHome,
                                               .configHome = environment_.xdgConfigHome,
                                               .records = environment_.dataDir / "ports",
                                               .downloads = environment_.cacheDir / "mods",
                                               .home = environment_.home,
                                               .say =
                                                   [this](const std::string& text, bool isError) {
                                                       shell_.setToast(text, isError);
                                                   },
                                               .runs =
                                                   [this](const library::Game& game) {
                                                       return launches_.runs(game);
                                                   }}};
    /// The player's Steam friends through fumarole, and the screens of them.
    FriendsService friendsService_{
        library::fumarole::Installs::find(environment_).program.string(),
        [this](const FriendsService::Friend& from, const std::string& text) {
            messageNotices_.came(from, text);
        }};
    MessageNotices messageNotices_{
        preferences_, friendsService_,
        MessageNotices::Hooks{.show =
                                  [this](ui::Notice notice) {
                                      shell_.showNotice(std::move(notice));
                                  },
                              .drop =
                                  [this](const std::string& subject) {
                                      shell_.dropNotice(subject);
                                  },
                              .reads =
                                  [this](const std::string& id) {
                                      return seesInterface() && friends_.shows(id);
                                  },
                              .watched =
                                  [this] {
                                      return !remotePlay_.guests().empty();
                                  },
                              .picture =
                                  [this](const std::string& url) {
                                      return webPictures_.want(url);
                                  },
                              .loading =
                                  [this](const std::string& url) {
                                      return webPictures_.loading(url);
                                  }}};
    FriendsController friends_{FriendsController::Parts{
        .navigator = shell_.screens().navigator(),
        .chrome = shell_.screens().chrome(),
        .images = shell_.screens().images(),
        .sounds = sounds_,
        .service = friendsService_,
        .pictures = webPictures_,
        .showing =
            [this] {
                return preferences_.values().friendsShownAs;
            },
        .keepShowing =
            [this](const std::string& key) {
                preferences_.values().friendsShownAs = key;
                preferences_.save();
            },
        .game =
            [this](std::uint32_t app) {
                return storeGame(library::Source::Steam, std::to_string(app));
            },
        .openGame =
            [this](std::uint32_t app) {
                openGameOf(library::Source::Steam, std::to_string(app));
            },
        .join =
            [this](const library::Game& game, const std::vector<std::string>& join) {
                if (launches_.runs(game)) {
                    shell_.setToast(game.title + " is running already. Close it, then join.",
                                    false);
                    return;
                }
                static_cast<void>(launch(
                    game, LaunchRequest{.profile = profiles_.book().active().id, .join = join}));
            },
        .seen =
            [this] {
                return seesInterface();
            },
        .notices = messageNotices_,
        .openNotifications =
            [this] {
                settingsScreen_.openNotifications();
            }}};
    WorkshopRefresh workshopRefresh_{workshopService_, environment_.fumaroleDataDir, [this] {
                                         return fumaroleApps();
                                     }};
    /// Which way a game with several starts, before the rest of its start.
    RouteAsk routeAsk_{gameSettings_, mailbox_,
                       [this](const library::Game& game, LaunchRequest request) {
                           static_cast<void>(launchRouted(game, std::move(request)));
                       }};
    WorkshopLaunch workshopLaunch_{
        workshopService_,
        WorkshopLaunch::Hooks{.play =
                                  [this](const library::Game& game, LaunchRequest request) {
                                      static_cast<void>(launchWithSaves(game, std::move(request)));
                                  },
                              .show =
                                  [this](const library::Game& game) {
                                      panels_.showLaunch(game.title, game.artwork);
                                  },
                              .update =
                                  [this](std::string line, std::optional<double> fraction) {
                                      panels_.update(std::move(line), fraction);
                                  },
                              .say =
                                  [this](const std::string& text) {
                                      shell_.setToast(text, true);
                                  }}};
    /// What the launch panel is up for, and the one install that runs. After steam_, so the
    /// install is stopped before the client it drives. Main loop only.
    PanelFlow panels_{
        shell_.screens().navigator(),
        shell_.screens().images(),
        sounds_,
        steam_,
        environment_.dataDir,
        library::fumarole::Installs::find(environment_).program,
        PanelFlow::Hooks{
            .cancelLaunch =
                [this] {
                    cancelLaunch();
                },
            .reloadCatalog =
                [this] {
                    reloadCatalog();
                },
            .uninstalled =
                [this](const library::Game& game) {
                    // The entry stays with the build that is still here, unless it starts this one.
                    const library::Game* listed = ownGame(game.id);
                    const bool stays = listed != nullptr && listed->otherBuild.has_value();
                    if (!stays || library::startsStandalone(game)) {
                        appEntries_.uninstalled(game.id);
                    }
                },
            .installFolder =
                [this](library::Source store) {
                    return preferences_.values().installFolders.effective(store);
                },
            .playing =
                [this](const library::Game& game) {
                    return launches_.runs(game);
                },
            .copying =
                [this](const library::Game& game) {
                    return std::ranges::any_of(everyCopy(game), [this](const library::Game& copy) {
                        return lanRoms_.copying(copy.id);
                    });
                },
            .nearby = NearbyCopy::through(lan_.door()),
            .wine = Installs::Wine{.missing =
                                       [this](const library::Game& game) {
                                           return wineSettings_.lacksRunner(game);
                                       },
                                   .fetch =
                                       [this] {
                                           return wineRunners_.fetch();
                                       },
                                   .fetching =
                                       [this] {
                                           return wineRunners_.busy();
                                       },
                                   .arrived =
                                       [this] {
                                           const std::optional<WineRunners::Progress> now =
                                               wineRunners_.runnerDownload();
                                           return now &&
                                                  now->stage != library::ArchiveStage::Downloading;
                                       }},
            .plugins = Installs::Plugins{.clientOf =
                                             [this](library::Source source) {
                                                 return plugins_.programs().clientOf(source);
                                             },
                                         .files =
                                             [this] {
                                                 return romFiles();
                                             }},
            .awaitWine =
                [this](const library::Game& game) {
                    downloadWait_.open(game);
                },
            .say =
                [this](const std::string& text, bool isError) {
                    shell_.setToast(text, isError);
                },
            .gameRunning =
                [this] {
                    return shell_.inGame();
                },
            .askedElsewhere =
                [this](const std::string& id) {
                    return lan_.node() != nullptr && lan_.node()->installDesk().asked(id);
                },
            .launchQuestion =
                [this] {
                    return launchQuestions_.next();
                },
            .answerLaunch =
                [this](const std::string& gameId, launch::SteamLaunchReply reply) {
                    launchQuestions_.answer(gameId, std::move(reply));
                }}};
    /// What a plugin's install asks the player.
    JobQuestions installQuestions_{
        shell_.screens().navigator(), paths_, sounds_, resolved_.home,
        questionHooks(
            [this]() -> std::optional<InstallJob::Status> {
                const std::optional<Installs::Status> status = panels_.installs().status();
                return status ? std::optional{status->job} : std::nullopt;
            },
            [this](std::string text) {
                panels_.installs().answer(std::move(text));
            },
            [this] {
                panels_.installs().cancel();
            })};
    /// A plugin's sign-in or sign-out, and what it asks the player.
    PluginAccountJob pluginAccount_;
    JobQuestions accountQuestions_{shell_.screens().navigator(), paths_, sounds_, resolved_.home,
                                   questionHooks(
                                       [this] {
                                           return pluginAccount_.status();
                                       },
                                       [this](std::string text) {
                                           pluginAccount_.answer(std::move(text));
                                       },
                                       [this] {
                                           pluginAccount_.cancel();
                                       })};
    /// The Downloads page: Steam's queue, the store install, the emulator download, the copies
    /// from paired openSUs and the romset lists. After the sources it reads.
    DownloadsController downloadsScreen_{
        shell_.screens().navigator(),
        shell_.screens().chrome(),
        DownloadsController::Sources{.installs = panels_.installs(),
                                     .emulators = emulatorDownloads_,
                                     .runners = wineRunners_,
                                     .romsetLists = romsetLists_,
                                     .steam = steam_.downloadControl(),
                                     .steamReady =
                                         [this] {
                                             return steam_.state() == launch::SteamState::Ready;
                                         },
                                     .steamQueue =
                                         [this] {
                                             return steam_.downloads();
                                         },
                                     .titles =
                                         [this](library::Source store, const std::string& id) {
                                             const library::Game* game = storeGame(store, id);
                                             return game != nullptr ? game->title : std::string{};
                                         },
                                     .copies =
                                         [this] {
                                             return lanRoms_.downloads();
                                         },
                                     .cancelCopy =
                                         [this](const std::string& id) {
                                             lanRoms_.cancelCopy(id);
                                         },
                                     .elsewhere =
                                         [this] {
                                             return installElsewhere_.downloads();
                                         },
                                     .cancelElsewhere =
                                         [this](const std::string& id) {
                                             installElsewhere_.cancel(id);
                                         },
                                     .workshop =
                                         [this] {
                                             return workshopService_.downloads();
                                         },
                                     .cancelWorkshop =
                                         [this] {
                                             workshopService_.stop();
                                         }},
        updatesScreen_,
        sounds_,
        DownloadsController::Hooks{.say =
                                       [this](const std::string& text, bool isError) {
                                           shell_.setToast(text, isError);
                                       },
                                   .romsetListsEnded =
                                       [this] {
                                           reloadCatalog();
                                       },
                                   .openGame =
                                       [this](library::Source store, const std::string& id) {
                                           openGameOf(store, id);
                                       }}};
    /// The card Play opens on a game that still downloads.
    DownloadWait downloadWait_{
        shell_.screens().navigator(), downloadsScreen_.board(), sounds_,
        DownloadWait::Hooks{.find = [this](const std::string& id) -> std::optional<library::Game> {
                                const library::Game* game = ownGame(id);
                                return game != nullptr ? std::optional{*game} : std::nullopt;
                            },
                            .lacksWine =
                                [this](const library::Game& game) {
                                    return wineSettings_.lacksRunner(game);
                                },
                            .play =
                                [this](const library::Game& game) {
                                    static_cast<void>(launch(game, {}));
                                },
                            .again =
                                [this](const library::Game& game) {
                                    downloadAgain(game);
                                },
                            .cancel =
                                [this](const library::Game& game) {
                                    if (!game.installed) {
                                        downloadsScreen_.cancelInstall(
                                            game.source, library::buildSourceId(game));
                                    }
                                    if (wineSettings_.lacksRunner(game)) {
                                        wineRunners_.cancel();
                                    }
                                }}};
    /// Keeps the downloads going while Android has openSU in the background.
    DownloadHold downloadHold_;
    /// The installs paired openSUs ask of this one.
    PeerInstalls peerInstalls_{panels_.installs(), downloadsScreen_,
                               PeerInstalls::Hooks{.desk =
                                                       [this] {
                                                           return lan_.node() != nullptr
                                                                      ? &lan_.node()->installDesk()
                                                                      : nullptr;
                                                       },
                                                   .game =
                                                       [this](const std::string& id) {
                                                           return ownGame(id);
                                                       },
                                                   .say =
                                                       [this](const std::string& text, bool error) {
                                                           shell_.setToast(text, error);
                                                       }}};
    /// What openSU's session runs and costs, looked at while Now playing is open.
    TaskSampler tasks_{environment_.session};
    /// The Now playing page: the games running here and on paired openSUs, and openSU's apps and
    /// services.
    NowPlayingController nowPlaying_{
        shell_.screens().navigator(),
        shell_.screens().chrome(),
        shell_.screens().images(),
        sounds_,
        tasks_,
        NowPlayingController::Sources{
            .here =
                [this] {
                    std::vector<NowPlayingHere> here;
                    for (GameLaunch::Running& running : launches_.games()) {
                        const std::string id = running.game.id;
                        const bool front = id == launches_.front().id;
                        NowPlayingHere game{.game = std::move(running.game),
                                            .started = running.started,
                                            .scope = std::move(running.group),
                                            .paused = background_.paused(id),
                                            // Guests play only a game that runs alone.
                                            .players = front ? remotePlay_.seats()
                                                             : std::vector<std::string>{}};
                        here.insert(front ? here.begin() : here.end(), std::move(game));
                    }
                    return here;
                },
            .suspended =
                [this] {
                    return ports_.suspended();
                },
            .games = [this]() -> const std::vector<library::Game>& {
                return library_.games();
            },
            .profile =
                [this] {
                    return profiles_.book().active().id;
                },
            .nameOf =
                [this](const std::string& id) {
                    const std::optional<profiles::Profile> profile = profiles_.book().find(id);
                    return profile ? profile->name : std::string{};
                }},
        NowPlayingController::Hooks{
            .resume =
                [this](const std::string& id) {
                    if (resumeGameHere(id)) {
                        return;
                    }
                    const std::vector<library::Game>& games = library_.games();
                    const auto game = std::ranges::find(games, id, &library::Game::id);
                    if (game != games.end() &&
                        launch(*game, LaunchRequest{.profile = profiles_.book().active().id})) {
                        closePages();
                    }
                },
            .closeHere =
                [this](const std::string& id) {
                    closeGameHere(id);
                },
            .playHere =
                [this](const library::Game& game) {
                    if (launch(game, LaunchRequest{.profile = profiles_.book().active().id})) {
                        closePages();
                    }
                },
            .closeThere =
                [this](const library::Game& game, const std::string& profile) {
                    busyHost_.closeThere(game, profile);
                },
            .stopBrowser =
                [this] {
                    if (webBrowser_) {
                        webBrowser_->close();
                    }
                }}};
    /// The socket a Wine game on macOS shows its windows through, opened for each launch the
    /// overlay can embed; before the overlay, which keeps it.
    EmbedSocket embed_{environment_.runtimeDir, [this] {
                           std::string tree;
                           for (const launch::ProcessId pid : launches_.processes()) {
                               std::string line = launch::table::commandLine(pid);
                               std::ranges::replace(line, '\0', ' ');
                               tree +=
                                   (tree.empty() ? "" : "; ") + std::to_string(pid) + " " + line;
                           }
                           return tree.empty() ? std::string{"no process found"} : tree;
                       }};
    /// How the window relates to a running game: the overlay inside Gamescope, hidden elsewhere.
    GameScreen gameScreen_{settings_.hidden, [this](bool blocked) {
                               padOwner_.setBlocked(blocked);
                           }};
    /// Gamescope's focus, inside it; after steam_, so a Big Picture close in flight ends first.
    FocusFollow focusFollow_{FocusFollow::Hooks{.gamePids =
                                                    [this] {
                                                        return launches_.allProcesses();
                                                    },
                                                .closeBigPicture =
                                                    [this] {
                                                        steam_.bigPicture().close();
                                                    }}};
    /// Puts the integrations in force into effect; after everything it drives.
    IntegrationSwitch integrationSwitch_{
        integrations_,
        IntegrationSwitch::Targets{
            steam_, catalogLoader_, plugins_, lan_, emulatorDownloads_, padOwner_, *pads_,
            environment_.runtimeDir / (resolved_.session + "-pads"), focusFollow_},
        IntegrationSwitch::Hooks{
            .catalog =
                [this](const library::CatalogStores& stores) {
                    return catalogOf(stores);
                },
            .steamInstalled =
                [this] {
                    return !library::steam::Library::discover(resolved_.home, resolved_.steamRoots)
                                .roots()
                                .empty();
                },
            .emulatorsChanged =
                [this] {
                    emulatorSettings_.rescan();
                },
            .hideSteamWindows =
                [this](bool hides) {
                    if (session_) {
                        session_->hideSteamWindows(hides);
                    }
                },
            .steamWindowsWanted =
                [this] {
                    return steamGridDbAccount_.signingIn() || offerClaim_.inSteam();
                }}};
    /// The store sign-ins the control channel drives.
    StoreSignIn signIn_;

    /// What the launch and sign-in threads hand the loop.
    LaunchMailbox mailbox_;
    /// The game asked for that has not been played yet (`servicePlay`).
    std::optional<std::string> play_{settings_.play};
    /// The path asked to be added and not looked at yet.
    std::optional<std::string> add_{settings_.add};
    /// The game the shell runs; after the handoff, the mailbox and the runner session its thread
    /// uses, so destroying it closes the game and joins that thread before they go.
    GameLaunch launches_{handoff_, mailbox_, retro_, embed_};
    /// The Wine prefixes brought up to date for a new Wine or Proton build before a game needs
    /// them. After `launches_`, so quitting ends an update before a game waiting for its session is
    /// joined.
    PrefixUpdates prefixUpdates_{
        handoff_.sharedSessions(),
        !settings_.hidden && (hostsGames_ || !environment_.x11Display.empty() ||
                              (session_ && session_->showsWineItself())),
        PrefixUpdates::Hooks{.outdated =
                                 [this] {
                                     return wineSettings_.prefixUpdates();
                                 },
                             .fromLutris =
                                 [this] {
                                     return wineSettings_.fromLutris();
                                 },
                             .busy =
                                 [this] {
                                     return launches_.running() || wineRunners_.busy();
                                 },
                             .padEnvironment =
                                 [this] {
                                     return pads_->gameEnvironment();
                                 }}};
    /// The profile the game `launches_` started last plays as: the active one, or a remote guest's.
    std::string playingAs_;
    /// Opens a store's sign-in page; after the mailbox it posts to, so it is joined first.
    std::jthread signInOpener_;
};

} // namespace opensu::app