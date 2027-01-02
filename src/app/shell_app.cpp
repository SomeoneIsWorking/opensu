#include "shell_app.hpp"

#include "control_token.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>
#include <stdexcept>
#include <thread>
#include <utility>
#include <variant>

#include <SDL3/SDL_mouse.h>

#include "build_version.hpp"
#include "config/config.hpp"
#include "game_end.hpp"
#include "game_overlay.hpp"
#include "gpu2d/gpu_error.hpp"
#include "gpu2d/image/png_encoder.hpp"
#include "input/chord_set.hpp"
#include "input/key_names.hpp"
#include "input/keyboard_bindings.hpp"
#include "keyboard_pad.hpp"
#include "launch/command.hpp"
#include "launcher_status.hpp"
#include "library/emulator_choice.hpp"
#include "library/launch_options.hpp"
#include "library/match_pick.hpp"
#include "library/name_pick.hpp"
#include "library/own_games.hpp"
#include "library/titles.hpp"
#include "lucent/log.h"
#include "no_graphics.hpp"
#include "retro/save_paths.hpp"
#include "retro_launch.hpp"
#include "screen_orientation.hpp"
#include "settings/pad_shown_setting.hpp"
#include "settings/rumble_settings.hpp"
#include "settings/scaling_settings.hpp"
#include "settings/sound_settings.hpp"
#include "shelf_panel_screen.hpp"
#include "shell_frame.hpp"
#include "stream/remote_reach.hpp"
#include "ui/interface_input.hpp"
#include "ui/keyboard_language.hpp"
#include "ui/message_text.hpp"
#include "ui/section_view.hpp"

namespace opensu::app {
namespace {

/// How often openSU looks for a newer release of itself while it idles.
constexpr std::chrono::hours updateCheckEvery{24};

/// A launch held for its saves, shared by the held call so copying it cannot throw.
struct HeldLaunch {
    library::Game game;
    LaunchRequest request;
};

} // namespace

ShellApp::ShellApp(const Settings& settings, const config::Config& environment)
    : environment_{environment}, settings_{settings},
      catalogLoader_{catalogOf(integrations_.catalogStores())},
      shell_{settings_.width, settings_.height,
             settings_.homeMode.value_or(config::HomeMode::Standard), environment_.assetsDir},
      steam_{steam::Client::Options{
          .home = resolved_.home,
          .executablePath = resolved_.executablePath,
          .session = resolved_.session,
          .steamRoots = resolved_.steamRoots,
          .mayStart = settings_.startSteam,
          .sandbox = steam::SandboxPlaces{.runtimeDir = environment_.runtimeDir.parent_path(),
                                          .gpu = steam::gpuNodes("/dev")},
          .desktopBus = environment_.sessionBus,
          .secretBusSocket = environment_.runtimeDir / (resolved_.session + "-secret-bus"),
          .secretBusProxy = environment_.dbusProxy,
          .containment = containment_,
          .display = sharedDisplay_}},
      handoff_{environment_.executablePath,
               environment_.session,
               steam_,
               session_ ? session_->gameWindows() : nullptr,
               environment_.gameOutputDir,
               containment_,
               sharedDisplay_,
               session_ ? session_->gamePlaces() : nullptr},
      signIn_{signInPlaces()} {
    shell_.split().follow(gamePage_.facts());
    gamePage_.follow(shell_.split().asks());
    // Every owner whose values Settings' rows read; it is never told by hand.
    settingsScreen_.follow(preferences_.observed());
    settingsScreen_.follow(integrations_.observed());
    settingsScreen_.follow(gameSettings_.observed());
    settingsScreen_.follow(mappings_.observed());
    settingsScreen_.follow(mouseMode_.observed());
    settingsScreen_.follow(profiles_.observed());
    settingsScreen_.follow(lan_.observed());
    settingsScreen_.follow(lanRoms_.listings());
    settingsScreen_.follow(lanRoms_.picks());
    settingsScreen_.follow(lanRoms_.imports());
    settingsScreen_.follow(lanRoms_.romsHere());
    settingsScreen_.follow(lanProfiles_.listings());
    settingsScreen_.follow(lanProfiles_.waiting());
    settingsScreen_.follow(shortcutEditor_.target());
    settingsScreen_.follow(wiiRemoteSettings_.corner());
    settingsScreen_.follow(saveSettings_.entered());
    settingsScreen_.follow(emulatorDownloads_.observed());
    settingsScreen_.follow(plugins_.observed());
    settingsScreen_.follow(pluginSettings_.offers());
    settingsScreen_.follow(wineRunners_.observed());
    settingsScreen_.follow(wineSettings_.found());
    settingsScreen_.follow(artworkSettings_.status());
    settingsScreen_.follow(achievementSettings_.status());
    settingsScreen_.follow(steamLibrarySettings_.listed());
    settingsScreen_.follow(agentAccess_.changes());
    settingsScreen_.follow(updatesScreen_.summed());
    // What changes by itself while Settings is open has only its own page built again.
    if (wifi_) {
        settingsScreen_.follow(wifi_->observed(), devicesWifiPage);
    }
    if (bluetooth_) {
        settingsScreen_.follow(bluetooth_->observed(), devicesBluetoothPage);
    }
    settingsScreen_.follow(roster_.held(), devicesControllersPage);
    for (const gamepad::Event& press :
         ControllerRoster::standInPresses(environment_.controllerStandIns)) {
        roster_.note(press);
    }
    settingsScreen_.follow(ringLights_.helper(), devicesControllersPage);
    settingsScreen_.follow(brightness_.observed(), devicesDisplayPage);
    settingsScreen_.follow(volume_.system().observed(), devicesAudioPage);
    settingsScreen_.follow(outputs_.observed(), devicesAudioPage);
    settingsScreen_.follow(outputs_.observedSources(), devicesAudioPage);
    settingsScreen_.follow(screenSound_.observed(), devicesAudioPage);
    settingsScreen_.follow(systemControls_.powerProfile(), devicesPerformancePage);
    settingsScreen_.follow(systemControls_.reading(), devicesPerformancePage);
    settingsScreen_.follow(installElsewhere_.observed(), devicesPairedPage, [this] {
        return pairedDevices();
    });
    // The same for the values a game's details page reads; of those that change often or are
    // mostly other games', only what its own game shows.
    details_.follow(shell_.shelf().replaced());
    details_.follow(preferences_.observed());
    details_.follow(gameSettings_.observed());
    details_.follow(mappings_.observed());
    details_.follow(profiles_.observed());
    details_.follow(lan_.observed());
    details_.follow(appEntries_.starts());
    details_.follow(shell_.shelf().pictured(), [this](const DetailsController::Shown& page) {
        return page.each([this](const library::Game& game) {
            return shell_.shelf().pictureOf(game.id);
        });
    });
    details_.follow(emulatorDownloads_.observed(), [this](const DetailsController::Shown& page) {
        return details_.downloadOf(page.game);
    });
    details_.follow(downloadsScreen_.gameJobs(), [this](const DetailsController::Shown& page) {
        return page.each([this](const library::Game& game) {
            const DownloadsBoard::GameJobs& jobs = downloadsScreen_.gameJobs().get();
            const auto job = jobs.find(library::buildKey(game));
            return job == jobs.end() ? std::nullopt : std::optional{job->second};
        });
    });
    details_.follow(saveCopy_.offered(), [this](const DetailsController::Shown& page) {
        return page.each([this](const library::Game& game) {
            return saveCopy_.offer(game);
        });
    });
    details_.follow(saveSharing_.changes(), [this](const DetailsController::Shown& page) {
        return page.each([this](const library::Game& game) {
            return sharedSaves_.view(game);
        });
    });
    details_.follow(lanRoms_.copyStates(), [this](const DetailsController::Shown& page) {
        return page.each([this](const library::Game& game) {
            return lanRoms_.copyState(game);
        });
    });
    details_.follow(lanDrive_.states(), [this](const DetailsController::Shown& page) {
        return page.each([this](const library::Game& game) {
            return lanDrive_.state(game);
        });
    });
    details_.follow(installElsewhere_.observed(), [this](const DetailsController::Shown& page) {
        return installElsewhere_.rowsFor(page.game);
    });
    details_.follow(onlineAchievements_.kept(), [this](const DetailsController::Shown& page) {
        achievementBook_.lookAgain();
        return achievements_.summary(page.game);
    });
    installGames_.follow(installElsewhere_.observed());
    // Home's shelf follows the library, the preferences and the style itself.
    homeShelf_.follow(launches_.playing());
    topBarFollows_.push_back(machine_.clock().subscribe([this](const std::string& time) {
        shell_.setClock(time);
    }));
    topBarFollows_.push_back(machine_.date().subscribe([this](const std::string& date) {
        shell_.setDate(date);
    }));
    topBarFollows_.push_back(
        machine_.battery().subscribe([this](const std::optional<device::BatteryStatus>& battery) {
            shell_.setBattery(battery);
        }));
    shell_.shortcuts() = input::Shortcuts{preferences_.values().shortcuts, machineChordButton_};
    saveSharing_.usePlugins(plugins_.programs());
    saveSharing_.share(preferences_.values());
    // input-sound.md 3.4: Navigation for a focus move or a press, Close for a page dismissed.
    shell_.screens().navigator().setSounds(
        gpu2d::ui::Navigator::Sounds{[this] {
                                         sounds_.play(audio::Effect::Navigation);
                                     },
                                     [this] {
                                         sounds_.play(audio::Effect::Navigation);
                                     },
                                     [this] {
                                         sounds_.play(audio::Effect::Close);
                                     }});
    shell_.screens().navigator().setKeyboard([this] {
        keyboardPad_.open();
    });
    shell_.screens().navigator().setClipboard([this] {
        return window_->clipboard();
    });
    retro_.closeLeftovers();
    buildHome();
    padOwner_.syncChords();
    applyRumble(nullptr);
    pads_->setOrder(preferences_.values().padOrder);
    pads_->setPadStrengths(preferences_.values().padVibration);
    machine_.service(std::chrono::steady_clock::now());
    if (const std::optional<display::DrmScreen> shown = display::shownScreen()) {
        sizedScreen_ = sizedScreenOf(shown->identity, shown->connector, shown->monitorName);
        resolution_.shownOn(sizedScreen_);
        tv_.shownOn(&*shown);
    }
    applyLayout();
    if (!profiles_.moveProblem().empty()) {
        shell_.setToast(
            "Some saves from before profiles are still where they were. The log says which.", true);
    }
    // A tool's hidden run plays as the active profile without asking.
    if (!settings_.hidden) {
        askProfile();
    }
}

void ShellApp::switchProfile(const std::string& id) {
    const std::optional<profiles::Profile> next = profiles_.book().find(id);
    if (!next || next->id == profiles_.book().active().id) {
        return;
    }
    if (launches_.running() || remotePlay_.playing()) {
        shell_.setToast("Close the game first to play as " + next->name, true);
        return;
    }
    std::string error;
    if (!profiles_.book().activate(id, error)) {
        shell_.setToast("Couldn't switch to " + next->name + ". " + ui::sentence(error), true);
        return;
    }
    lucent::info("profiles", "playing as {}", next->id);
    shell_.setToast("Playing as " + next->name, false);
}

void ShellApp::askProfile() {
    const std::vector<profiles::Profile> all = profiles_.book().all();
    if (all.size() < 2) {
        return;
    }
    const std::string active = profiles_.book().active().id;
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    std::size_t focus = 0;
    for (const profiles::Profile& profile : all) {
        if (profile.id == active) {
            focus = choices.size();
        }
        choices.push_back(gpu2d::ui::Dialog::Choice{.label = profile.name,
                                                    .chosen =
                                                        [this, id = profile.id] {
                                                            switchProfile(id);
                                                        },
                                                    .kind = gpu2d::ui::ButtonKind::Normal,
                                                    .exits = profile.id == active});
    }
    shell_.screens().navigator().push(std::make_unique<gpu2d::ui::Dialog>(
        "Who is playing?", "Games load and keep the saves of the profile picked.",
        std::move(choices), focus));
}

void ShellApp::buildHome() {
    shell_.screens().navigator().setRoot(std::make_unique<HomeScreen>(
        [this]() -> ui::HomeStyle& {
            return shell_.home();
        },
        HomeScreen::Hooks{.inGame =
                              [this] {
                                  return shell_.gameInView();
                              },
                          .press =
                              [this] {
                                  pressHome();
                              },
                          .flatten =
                              [this] {
                                  toggleFlat();
                              },
                          .layout =
                              [this] {
                                  openShelfPanel();
                              },
                          .options =
                              [this] {
                                  contextMenu_.open();
                              },
                          .search =
                              [this] {
                                  search_.open();
                              },
                          .back =
                              [this] {
                                  backOnHome();
                              },
                          .guide =
                              [this] {
                                  toggleGuide();
                              },
                          .turn =
                              [this](int by) {
                                  stepSection(by);
                              }}));
    shell_.topBar().setHooks(ui::TopBarChrome::Hooks{
        .crumb =
            [this](std::size_t index) {
                activateCrumb(index);
            },
        .launcher =
            [this](const ui::LauncherBadge& badge) {
                if (badge.source) {
                    closePages();
                    selectLauncher(*badge.source);
                } else if (badge.page == ui::BadgePage::NowPlaying) {
                    closePages();
                    nowPlaying_.open();
                } else {
                    openDownloads();
                }
            },
        .button =
            [this](ui::TouchButton button) {
                // Back and the menu as B and Guide.
                button == ui::TouchButton::Back ? actOn(gamepad::Button::B) : touchGuide();
            }});
    shell_.cornerHints().onPress([this](gamepad::Button button) {
        actOn(button);
    });
    shell_.edgeGuide().onPress([this] {
        touchGuide();
    });
    shell_.edgeGuide().onKeyboard([this] {
        openGameKeyboard();
    });
    shell_.dock().onChoose([this](const library::Tab& tab) {
        clickSection(tab);
    });
    shell_.keyboardChrome().onPress([this] {
        keyboardPad_.act(gamepad::Button::A);
    });
    shell_.keyboardChrome().onSettings([this](ui::KeyboardSettingsPart part) {
        keyboardPad_.press(part);
    });
    shell_.mappingChrome().onPress([this](ui::MappingPress pressed) {
        mappings_.follow(pressed);
    });
    keyboardPad_.onOpening([this] {
        if (preferences_.adoptKeyboard()) {
            shell_.setKeyboard(preferences_.values().keyboard, ui::systemKeyboardLanguage());
        }
    });
    keyboardPad_.onChosen([this](const input::KeyboardChoice& choice) {
        preferences_.values().keyboard = choice;
        shell_.setKeyboard(choice, ui::systemKeyboardLanguage());
        preferences_.save();
    });
}

void ShellApp::applyIntegrations() {
    integrationSwitch_.apply();
}

void ShellApp::removeLibrary(const library::Launcher& launcher) {
    // Another openSU's store, inside its launcher, is not this one's to switch off.
    if (library::withinHost(library::ShelfItem{launcher})) {
        return;
    }
    if (launcher.source == library::Source::Remote) {
        lan_.forget(launcher.hostId);
        return;
    }
    settings::IntegrationChoices chosen = integrations_.choices();
    bool* on = switchOf(chosen, integrationOf(launcher.source));
    if (on == nullptr || !*on) {
        return;
    }
    *on = false;
    integrations_.choose(chosen);
    applyIntegrations();
    shell_.setToast(library::name(library::Folder{launcher}) + " removed", false);
}

void ShellApp::sizeFor(SizedScreen shown) {
    if (shown == sizedScreen_) {
        return;
    }
    sizedScreen_ = std::move(shown);
    resolution_.shownOn(sizedScreen_);
    const std::optional<display::DrmScreen> screen = display::shownScreen();
    tv_.shownOn(screen ? &*screen : nullptr);
    applyLayout();
    settingsScreen_.mark(devicesDisplayPage);
}

void ShellApp::applyLayout() {
    const settings::Settings& chosen = preferences_.values();
    ui::HomeGrid& grid = shell_.grid();
    const artwork::CoverShape coversWere = shell_.home().coverShape();
    shell_.dock().setPinLibrary(chosen.pinLibraryDock);
    shell_.setIconSize(chosen.iconSize);
    shell_.setTheme(interfaceThemeSettings_.current());
    shell_.setGameColours(interfaceThemeSettings_.gameColours());
    shell_.setCoverBehind(chosen.coverBehind);
    grid.setHomeMode(interfaceThemeSettings_.homeMode(settings_.homeMode));
    shell_.setUiScale(settings::uiScaleFactor(interfaceSize(chosen, sizedScreen_)));
    shell_.setKeyboard(chosen.keyboard, ui::systemKeyboardLanguage());
    shell_.setFacePositions(chosen.facePositions);
    if (standing_ != chosen.portrait) {
        standing_ = chosen.portrait;
        screen_orientation::stand(chosen.portrait);
    }
    sounds_.setVolume(chosen.interfaceVolume);
    interfaceSounds_.apply(chosen, interfaceThemeSettings_.current());
    const bool pagesChanged = std::exchange(heroPages_, chosen.heroPages) != chosen.heroPages;
    const bool styled = shell_.setStyle(interfaceThemeSettings_.style());
    if ((styled || shell_.home().coverShape() != coversWere) && !library_.sources().empty()) {
        covers_.catalogChanged(library_.games());
        // A new style has not seen the tiles, and its places among them are asked for before the
        // turn is over; covers of another shape are chosen again.
        homeShelf_.catchUp();
        requestArtwork();
    } else if (pagesChanged && !library_.sources().empty()) {
        requestArtwork();
    }
}

std::vector<SearchResult> ShellApp::searchResults() const {
    std::vector<SearchResult> results;
    for (const ui::Tile& tile : shell_.shelf().tiles()) {
        const auto* game = std::get_if<library::Game>(&tile.item);
        results.push_back(SearchResult{game != nullptr ? game->title : tile.title,
                                       library::describeResult(tile.item)});
    }
    return results;
}

OpenSearch ShellApp::openSearch() {
    return [this](SearchScope scope) {
        search_.open(std::move(scope));
    };
}

void ShellApp::openTile(std::size_t index) {
    shell_.home().focusTile(index);
    openFocusedTile();
}

void ShellApp::pressHome() {
    using Kind = ui::HomeStyle::Press::Kind;
    homeShelf_.catchUp();
    ui::HomeStyle& home = shell_.home();
    const ui::HomeStyle::Press press = home.pressed();
    switch (press.kind) {
    case Kind::Tile:
        openFocusedTile();
        break;
    case Kind::Play:
        home.pressFocused();
        if (const library::Game* game = home.focusedGame()) {
            details_.launch(library::buildKey(*game));
        }
        break;
    case Kind::Details:
        details_.open();
        break;
    case Kind::Menu:
        contextMenu_.open();
        break;
    case Kind::GameSettings:
        if (const library::Game* game = home.focusedGame()) {
            // The editor's rows are asked for as long as it is open.
            openGameSettings(*game,
                             EditorRows{[this, shown = *game] {
                                            return details_.everySettingsRowOf(shown);
                                        },
                                        &details_},
                             EditorLook::Page);
        }
        break;
    case Kind::Favourite:
        if (const library::Game* game = home.focusedGame()) {
            folders_.favourite(library::Game{*game}, !folderPlace(*game).favourite);
        }
        break;
    case Kind::Version:
        details_.launch(press.gameId);
        break;
    case Kind::Inside:
        home.pressFocused();
        if (press.folder) {
            openFolder(*press.folder);
            focusGame(press.gameId);
        }
        break;
    case Kind::Tab:
        goToSection(press.tab);
        break;
    case Kind::Folder:
        if (press.folder) {
            goToFolder(*press.folder);
        }
        break;
    case Kind::Sort:
        openShelfPanel();
        break;
    case Kind::Settings:
        openSettingsFromTabs();
        break;
    case Kind::Search:
        search_.open();
        break;
    case Kind::Back:
        backOnHome();
        break;
    case Kind::Guide:
        toggleGuide();
        break;
    case Kind::Group:
        guideMenu_.openGroup(press.group);
        break;
    case Kind::Nothing:
        home.pressFocused();
        break;
    }
}

void ShellApp::openFocusedTile() {
    homeShelf_.catchUp();
    ui::HomeStyle& home = shell_.home();
    home.pressFocused();
    if (const std::optional<library::Folder> folder = home.focusedFolder()) {
        openFolder(*folder);
    } else if (const library::Place* place = home.focusedPlace()) {
        sounds_.play(audio::Effect::EnterConsolesApps);
        if (place->kind == library::PlaceKind::Friends) {
            friends_.open();
        } else {
            giveaways_.open();
        }
    } else if (const library::AddTile* add = home.focusedAdd()) {
        libraryAdditions_.press(add->id);
    } else {
        details_.open();
    }
}

void ShellApp::reloadCatalog() {
    catalogLoader_.refresh();
}

void ShellApp::refreshLibrary() {
    catalogLoader_.refreshAnew();
    shell_.setToast("Refreshing the library");
}

void ShellApp::addRomFolder(const std::filesystem::path& folder) {
    keepRomFolder(preferences_.values(), environment_, folder);
    preferences_.save();
    libraryFoldersChanged();
}

void ShellApp::libraryFoldersChanged() {
    const config::Config resolved = settings::resolved(environment_, preferences_.values());
    resolved_.romRoots = resolved.romRoots;
    resolved_.findRomRoots = resolved.findRomRoots;
    resolved_.gameFolders = resolved.gameFolders;
    catalogLoader_.replace(catalogOf(integrations_.catalogStores()));
}

library::Catalog ShellApp::catalogOf(const library::CatalogStores& stores) {
    library::Catalog catalog =
        library::makeCatalog(resolved_, settings_.hidden, settings_.startSteam,
                             files_.ownGamesFile(), romsetLists_, romChecks_, steamCopies_, stores);
    if (stores.lan && stream::playingMissing().empty()) {
        catalog.add(lan::remoteProvider(remoteGames_));
    }
    for (std::unique_ptr<library::Provider>& provider : plugins_.programs().providers()) {
        catalog.add(std::move(provider));
    }
    return catalog;
}

std::vector<PluginInstallJob::LibraryFile> ShellApp::romFiles() const {
    std::vector<PluginInstallJob::LibraryFile> files;
    for (const library::Game& game : library_.games()) {
        if (game.source == library::Source::Rom && !game.file.empty()) {
            files.push_back(
                {.path = game.file, .title = sourceTitleOf(game), .system = game.sourceId});
        }
    }
    return files;
}

void ShellApp::applyVersions() {
    library_.amend([this](std::vector<library::Game>& games) {
        library::applyPorts(games, knownPorts_, preferences_.values().portPicks);
        preferences_.values().versionDefaults.apply(games);
        library::applyBuildPicks(games, preferences_.values().windowsBuilds,
                                 preferences_.values().throughFumarole);
        library::markCopies(games);
    });
    // The page the pick was made on reads its game's tile next.
    homeShelf_.catchUp();
}

void ShellApp::serviceCatalog() {
    const std::optional<device::BatteryStatus>& battery = machine_.battery().get();
    romChecks_.allow(!shell_.inGame() && !launches_.running() && !remotePlay_.streaming() &&
                     (!battery || battery->plugged || battery->charging));
    if (const std::uint64_t found = romChecks_.found(); found != damagedRomsSeen_) {
        damagedRomsSeen_ = found;
        catalogLoader_.refresh(library::Source::Rom);
    }
    if (flatpakWatch_.changed(std::chrono::steady_clock::now())) {
        catalogLoader_.refresh(library::Source::Own);
    }
    if (std::optional<library::CatalogSnapshot> snapshot = catalogLoader_.take()) {
        applyCatalog(std::move(*snapshot));
    } else if (const std::uint64_t arrived = steamFacts_.arrivals(); arrived != factsApplied_) {
        // The automatic folders take the tags that came, a game its maker and year.
        factsApplied_ = arrived;
        library_.amend([this](std::vector<library::Game>& games) {
            steamFacts_.apply(games);
        });
    }
}

void ShellApp::servicePlay() {
    if (!play_) {
        return;
    }
    const library::Game* listed = ownGame(*play_);
    if (listed == nullptr) {
        const bool reading =
            library_.sources().empty() ||
            std::ranges::any_of(library_.sources(), [](const library::SourceStatus& source) {
                return source.availability == library::Availability::Loading;
            });
        if (!reading) {
            lucent::warn("play", "no game {} in the library", *play_);
            shell_.setToast("That game isn't in your library any more.", true);
            play_.reset();
        }
        return;
    }
    const library::Game game = *listed;
    play_.reset();
    static_cast<void>(launch(game, LaunchRequest{.profile = profiles_.book().active().id}));
}

void ShellApp::loadCatalogNow() {
    catalogLoader_.refresh();
    catalogLoader_.waitIdle();
    serviceCatalog();
}

void ShellApp::applyCatalog(library::CatalogSnapshot snapshot) {
    std::vector<library::Game>& read = snapshot.games;
    factsApplied_ = steamFacts_.arrivals();
    steamFacts_.apply(read);
    library::applyPorts(read, knownPorts_, preferences_.values().portPicks);
    preferences_.values().versionDefaults.apply(read);
    library::applyBuildPicks(read, preferences_.values().windowsBuilds,
                             preferences_.values().throughFumarole);
    library::markCopies(read);
    preferences_.values().lastPlayed.apply(read);
    library::shareTitleData(read,
                            {gameSettings_.keptData(), mappings_.keptData(), covers_.keptData()});
    library::applyEmulatorPicks(gameSettings_.layers(), read);
    library::applyMatchPicks(gameSettings_.layers(), read);
    library::applyNamePicks(gameSettings_.layers(), read);
    plugins_.apply(read);
    artworkStore_.apply(read);
    for (const library::SourceStatus& source : snapshot.sources) {
        // Said once, not at each listing that still finds it so.
        if (source.availability == library::Availability::Ready && !source.detail.empty() &&
            std::ranges::none_of(library_.sources(), [&source](const library::SourceStatus& known) {
                return known.source == source.source && known.detail == source.detail;
            })) {
            shell_.setToast(source.detail, true);
        }
    }
    plugins_.listed(snapshot);
    library_.list(std::move(snapshot));
    prefixUpdates_.look();
    plugins_.request(library_.games());
    covers_.catalogChanged(library_.games());
    // With the covers already on disk; one fetched later is shared from the next listing.
    shareLibrary();
    lanRoms_.share(library_.games());
    saveSharing_.know(library_.games(), emulatorSettings_.catalog());
    requestArtwork();
    for (const library::SourceStatus& source : library_.sources()) {
        if (source.availability != library::Availability::Ready &&
            source.availability != library::Availability::Loading) {
            lucent::warn("catalog", "{}: {}", library::label(source.source), source.detail);
        }
    }
    lucent::info("catalog", "{} games loaded", library_.games().size());
}

void ShellApp::requestArtwork() {
    const settings::Settings& chosen = preferences_.values();
    std::shared_ptr<const artwork::IisuPack> iisu = consoleThemes_.iisu().pack();
    if (consoleTheme_ == nullptr || chosen.consoleTheme != consoleThemeId_ ||
        iisu != consoleThemeIisu_) {
        std::string error;
        consoleTheme_ = consoleThemes_.open(chosen.consoleTheme, error);
        if (consoleTheme_ == nullptr) {
            lucent::warn("artwork", "console art theme {}: {}; showing the default theme",
                         chosen.consoleTheme, error);
            consoleTheme_ = consoleThemes_.open({}, error);
        }
        consoleThemeId_ = chosen.consoleTheme;
        consoleThemeIisu_ = std::move(iisu);
    }
    std::vector<std::string> systems;
    for (const library::Console& console : library::consoles(library_.games())) {
        systems.push_back(console.system);
    }
    shell_.useConsoleArt(consoleTheme_, systems);
    // The iiSU file placed serves the sounds too.
    interfaceSounds_.apply(chosen, interfaceThemeSettings_.current());
    artwork::WideArt wide = shell_.home().wideArt();
    if (wide == artwork::WideArt::None && preferences_.values().heroPages) {
        wide = artwork::WideArt::Standard;
    }
    artworkFetcher_.request(library_.games(), wide);
    steamFacts_.want(library_.games());
    delivery_.restart();
}

void ShellApp::resumeGame() {
    closePages();
    shell_.setLibraryOverGame(false);
}

void ShellApp::focusGame(const std::string& gameId) {
    const auto& tiles = shell_.shelf().tiles();
    const auto there = std::ranges::find_if(tiles, [&gameId](const ui::Tile& tile) {
        const auto* game = std::get_if<library::Game>(&tile.item);
        return game != nullptr && game->id == gameId;
    });
    if (there != tiles.end()) {
        shell_.home().focusTile(static_cast<std::size_t>(there - tiles.begin()));
    }
}

void ShellApp::openFolder(const library::Folder& folder) {
    if (const auto* launcher = std::get_if<library::Launcher>(&folder);
        launcher != nullptr && launcher->games == 0) {
        const std::string store{library::label(launcher->source)};
        if (launcher->loading) {
            shell_.setToast("Still loading " + store + ".");
            return;
        }
        shell_.setToast("There are no games in " + store + ".", false);
        return;
    }
    // input-sound.md 3.4 EnterConsolesApps: A on a console, an app category or a collection.
    sounds_.play(audio::Effect::EnterConsolesApps);
    // A folder opened from search results is entered from the top of its section's shelf.
    const std::size_t from = search_.searching() ? 0 : shell_.home().focusIndex();
    search_.clear();
    browser_.open(folder, from);
    homeShelf_.show(0);
}

void ShellApp::showPlayerFolder(const std::string& id, const std::string& gameId) {
    const library::PlayerFolders& folders = preferences_.values().folders;
    if (folders.find(id) == nullptr) {
        return;
    }
    homeShelf_.catchUp();
    closePages();
    search_.clear();
    // Shown in the tab of the outermost folder above it that is one, else in Library.
    std::vector<std::string> lineage = folders.lineage(id);
    std::ranges::reverse(lineage);
    const auto tabbed = std::ranges::find_if(lineage, [&folders](const std::string& each) {
        return folders.isTab(each);
    });
    const library::Tab tab =
        tabbed == lineage.end()
            ? library::Tab{library::Section::Library}
            : library::Tab{.section = library::Section::Folder, .folder = *tabbed};
    if (tabbed != lineage.end()) {
        lineage.erase(lineage.begin(), std::next(tabbed));
    }
    if (browser_.tab() != tab) {
        moveToSection(tab);
    }
    if (const std::optional<std::size_t> focus = browser_.top()) {
        homeShelf_.show(*focus);
    }
    for (const std::string& each : lineage) {
        const std::vector<ui::Tile>& tiles = shell_.shelf().tiles();
        const auto tile = std::ranges::find_if(tiles, [&each](const ui::Tile& candidate) {
            const auto* folder = std::get_if<library::FolderTile>(&candidate.item);
            return folder != nullptr && folder->id == each;
        });
        const std::size_t from =
            tile == tiles.end() ? 0 : static_cast<std::size_t>(tile - tiles.begin());
        browser_.open(library::FolderTile{.id = each}, from);
        homeShelf_.show(0);
    }
    sounds_.play(audio::Effect::EnterConsolesApps);
    const std::vector<ui::Tile>& tiles = shell_.shelf().tiles();
    const auto game = std::ranges::find_if(tiles, [&gameId](const ui::Tile& candidate) {
        const auto* shown = std::get_if<library::Game>(&candidate.item);
        return shown != nullptr && shown->id == gameId;
    });
    if (game != tiles.end()) {
        shell_.home().focusTile(static_cast<std::size_t>(game - tiles.begin()));
    }
}

FolderPlace ShellApp::folderPlace(const library::Game& game) const {
    FolderPlace place;
    const library::PlayerFolders& folders = preferences_.values().folders;
    const library::GameSlot slot = library::gameSlot(library_.games(), game);
    // The folder open around it: the innermost one opened, else the folder tab showing.
    const std::optional<library::Folder> open = browser_.folder();
    const auto* inner = open ? std::get_if<library::FolderTile>(&*open) : nullptr;
    const std::string openId = inner != nullptr ? inner->id : browser_.tab().folder;
    if (const library::PlayerFolder* folder = folders.find(openId);
        folder != nullptr && !search_.searching() && (inner != nullptr || !open) &&
        folders.holds(folder->id, slot)) {
        place.openId = folder->id;
        place.openName = folder->name;
    }
    place.filed = !folders.foldersOf(slot).empty();
    place.favourite = folders.holds(library::favouritesId, slot);
    return place;
}

std::vector<library::Source> ShellApp::unsignedStores() const {
    std::vector<library::Source> stores;
    for (const library::SourceStatus& status : library_.sources()) {
        // A plugin says itself that a sign-in is what is missing.
        const bool plugin = status.source.info().plugin;
        if (status.signInAgain ||
            (!plugin && status.availability == library::Availability::Attention)) {
            stores.push_back(status.source);
        }
    }
    return stores;
}

bool ShellApp::needsSteamHere(const library::Game& game) const {
    if (game.source != library::Source::Remote || !library::steamAppOf(game) ||
        !integrations_.steamOffered()) {
        return false;
    }
    if (integrations_.choices().steam &&
        std::ranges::count(unsignedStores(), library::Source::Steam) == 0) {
        return false;
    }
    return std::ranges::count(library::copiesOf(library_.games(), game), library::Source::Steam,
                              &library::Game::source) == 0;
}

void ShellApp::signInTo(library::Source source) {
    if (source == library::Source::Gog || source == library::Source::Epic) {
        integrationWizard_.signInTo(source == library::Source::Gog ? Store::Gog : Store::Epic);
    } else if (source == library::Source::Steam) {
        integrationWizard_.signInToSteam();
    } else if (source.info().plugin) {
        changePluginAccount(source, PluginAccountJob::Task::SignIn);
    }
}

void ShellApp::changePluginAccount(library::Source source, PluginAccountJob::Task task) {
    const std::shared_ptr<const plugin::program::Client> client =
        plugins_.programs().clientOf(source);
    if (client == nullptr || !client->can("account")) {
        shell_.setToast(std::string{library::label(source)} + " has no sign-in.", true);
    } else if (!pluginAccount_.begin(source, client, task)) {
        shell_.setToast("Finish signing in to " + pluginAccount_.title() + " first.", true);
    }
}

void ShellApp::orderOffer(const giveaways::Offer& offer) {
    const std::optional<library::Source> source = plugins_.programs().claimsIn(offer.store);
    if (source &&
        !pluginAccount_.claim(*source, plugins_.programs().clientOf(*source),
                              {.id = offer.id, .space = offer.space, .title = offer.title})) {
        shell_.setToast("Finish what you started with " + pluginAccount_.title() + " first.", true);
    }
}

void ShellApp::servicePluginAccount() {
    accountQuestions_.service();
    const std::optional<InstallJob::Report> report = pluginAccount_.take();
    if (!report || !report->finished || report->cancelled) {
        return;
    }
    if (!report->failure.empty()) {
        shell_.setToast(report->failure, true);
        return;
    }
    shell_.setToast(report->line);
    // Nothing listed for another account stays.
    catalogLoader_.replace(catalogOf(integrations_.catalogStores()));
}

JobQuestions::Hooks ShellApp::questionHooks(std::function<std::optional<InstallJob::Status>()> job,
                                            std::function<void(std::string)> answer,
                                            std::function<void()> cancel) {
    return {.job = std::move(job),
            .answer = std::move(answer),
            .cancel = std::move(cancel),
            .waits =
                [this] {
                    return shell_.inGame();
                },
            .openPage =
                [this](const plugin::program::Question& page,
                       const std::function<void(std::optional<std::string>)>& ended) {
                    std::string failure;
                    if (!openWebPage(page.address,
                                     BrowserRun{.watch = page.end,
                                                .watchText = page.content,
                                                .pickImage = false},
                                     WebPageEnds{.reached =
                                                     [ended](const std::string& reached) {
                                                         ended(reached);
                                                     },
                                                 .left =
                                                     [ended] {
                                                         ended(std::nullopt);
                                                     }},
                                     failure)) {
                        shell_.setToast("Couldn't open its page. " + ui::sentence(failure), true);
                    }
                    return failure;
                },
            .closePage =
                [this] {
                    leaveWebPage();
                    if (webBrowser_) {
                        webBrowser_->close();
                    }
                }};
}

std::string ShellApp::startSignIn(Store store) {
    const std::string name{app::name(store)};
    if (hostsGames_) {
        const SignInPage page = signIn_.page(store);
        std::string failure;
        if (!openWebPage(
                page.url,
                BrowserRun{.watch = page.end, .watchText = page.codeInText, .pickImage = false},
                WebPageEnds{.reached =
                                [this, store](const std::string& reached) {
                                    finishSignIn(store, reached);
                                }},
                failure)) {
            shell_.setToast("Couldn't open " + name + "'s sign-in page. " + ui::sentence(failure),
                            true);
            return failure;
        }
        lucent::info("signin", "{}: sign-in page opened in the browser on the stage", name);
        return {};
    }
    shell_.setToast("Opening " + name + "'s sign-in page in your browser");
    // The opener can take seconds to start a browser, so it runs off the loop.
    signInOpener_ = std::jthread{[this, store, name = name] {
        const SignInResult result = signIn_.open(store);
        mailbox_.postToast(result.ok ? "Sign in to " + name +
                                           " in your browser. " OPENSU_DISPLAY_NAME
                                           "'s sign-in add-on for "
                                           "Firefox or Zen brings the sign-in back here"
                                     : result.message,
                           !result.ok);
    }};
    return {};
}

void ShellApp::finishSignIn(Store store, const std::string& reached) {
    const std::string name{app::name(store)};
    std::optional<std::string> code = codeIn(store, reached);
    if (!code) {
        lucent::warn("signin", "{}: the page it ended on has no code", name);
        shell_.setToast(name + " didn't finish the sign-in. Try it again.", true);
        return;
    }
    runSignIn(store, [this, store, code = std::move(*code)] {
        return signIn_.complete(store, code);
    });
}

void ShellApp::runSignIn(Store store, std::function<SignInResult()> work) {
    shell_.setToast("Signing in to " + std::string{name(store)});
    // The store's answer can take seconds.
    signInOpener_ = std::jthread{[this, work = std::move(work)] {
        const SignInResult result = work();
        if (result.ok) {
            bridge_.requestCatalogReload(result.message);
        } else {
            mailbox_.postToast(result.message, true);
        }
    }};
}

StoreSignIn::Options ShellApp::signInPlaces() const {
    return {.dataDir = environment_.dataDir,
            .legendaryConfigDir = environment_.legendaryConfigDir,
            .home = environment_.home,
            .configHome = environment_.configDir.parent_path()};
}

std::string ShellApp::missingLogin(lan::wire::LoginStore store) const {
    if (store == lan::wire::LoginStore::Steam) {
        std::string why;
        std::optional<std::string> login = exportedLogin(store, why);
        if (login) {
            secrets::wipe(*login);
            return {};
        }
        return why.empty() ? "it is not signed in to Steam" : why;
    }
    const Store kept = store == lan::wire::LoginStore::Epic ? Store::Epic : Store::Gog;
    return StoreSignIn{signInPlaces()}.kept(kept)
               ? std::string{}
               : "it is not signed in to " + std::string{name(kept)};
}

std::optional<std::string> ShellApp::exportedLogin(lan::wire::LoginStore store,
                                                   std::string& why) const {
    if (store == lan::wire::LoginStore::Steam) {
        return library::fumarole::Installs::find(environment_).exportedLogin(why);
    }
    // The listener outlives `signIn_`, so this thread uses one of its own.
    return StoreSignIn{signInPlaces()}.give(
        store == lan::wire::LoginStore::Epic ? Store::Epic : Store::Gog, why);
}

void ShellApp::handleEvents(const std::vector<gamepad::Event>& incoming) {
    if (shortcutEditor_.capturing() || mappings_.capturing()) {
        shortcutEditor_.capturePad(incoming);
        mappings_.capturePad(incoming);
        return;
    }
    const auto at = std::chrono::steady_clock::now();
    const std::vector<gamepad::Event> events = router_.fromPad(incoming, at);
    const bool remote = remoteHasControls();
    if (remote) {
        remoteInput_.chords(incoming, shell_.shortcuts().chordsOf(input::Action::GuideToGame));
    }
    const bool playing = !gameActions_.empty() && gameHasControls();
    for (const gamepad::Event& event : events) {
        // A hold or a second tap of Guide or quick settings, in every screen and game.
        if (router_.takesGesture(event, at)) {
            continue;
        }
        // A button the game's mapping gives an action of openSU's.
        if (playing && event.kind == gamepad::Event::Kind::Button && !event.stick) {
            if (const auto action = gameActions_.find(event.button); action != gameActions_.end()) {
                if (event.pressed) {
                    router_.actFrom(event.source, action->second);
                }
                continue;
            }
        }
        // A handheld's quick settings button, in every screen and game.
        if (event.kind == gamepad::Event::Kind::Button &&
            event.button == gamepad::Button::QuickMenu) {
            if (event.pressed) {
                router_.act({input::Action::QuickMenu});
            }
            continue;
        }
        if (remote && event.kind == gamepad::Event::Kind::Button &&
            event.button != gamepad::Button::Guide) {
            remoteInput_.button(event);
            continue;
        }
        // The relay has already given them to the game.
        if (relay_.forwarding() && event.kind == gamepad::Event::Kind::Button &&
            event.button != gamepad::Button::Guide) {
            continue;
        }
        // Start closes the browser; the other buttons are its mouse and keys.
        if (browserInFront() && event.kind == gamepad::Event::Kind::Button &&
            event.button != gamepad::Button::Guide) {
            if (event.button == gamepad::Button::Start) {
                if (event.pressed) {
                    webBrowser_->close();
                }
            } else if (browserPad_) {
                browserPad_->button(event, std::chrono::steady_clock::now());
            }
            continue;
        }
        // A remote pointing over a game in front points at the game, not the shell behind it.
        if (!gameInFront() && (wiiRemoteSettings_.take(event) || pointingPads_.take(event))) {
            continue;
        }
        switch (event.kind) {
        case gamepad::Event::Kind::Pointer:
        case gamepad::Event::Kind::PointerButton:
        case gamepad::Event::Kind::Held:
            break;
        case gamepad::Event::Kind::Connected:
            lucent::info("gamepad", "controller ready: {}", event.device);
            break;
        case gamepad::Event::Kind::Disconnected:
            // One the player chose was told where they chose it; nothing failed either way.
            if (!devices_.chosen(event.device)) {
                shell_.setToast(event.device.empty() ? std::string{"A controller disconnected."}
                                                     : event.device + " disconnected.",
                                false);
            }
            break;
        case gamepad::Event::Kind::Button:
            // The wheel's petals take the left stick, unless the Guide menu took the buttons.
            if (event.stick && keyboardPad_.takesStick() && !guideMenu_.inFront()) {
                keyboardPad_.stick(directionOf(event.button), event.pressed);
                if (!event.pressed) {
                    // Held since before the wheel took the stick, it was repeating.
                    repeat_.release(event.button);
                }
            } else if (gamepad::DirectionRepeat::repeats(event.button)) {
                if (event.pressed) {
                    repeat_.press(event.button, std::chrono::steady_clock::now());
                } else {
                    repeat_.release(event.button);
                }
            } else if (event.pressed) {
                actOn(event.button);
            }
            break;
        }
    }
}

/// Keyboard input, so the shell is usable without a controller. Every key maps
/// to the button it stands in for rather than to a shell command of its own, so
/// there is one set of actions and the keyboard is a second way to reach it.
void ShellApp::showInstallsOnTiles() {
    std::map<std::string, int> percents;
    for (const auto& [id, job] : downloadsScreen_.gameJobs().get()) {
        if (!job.verify) {
            percents.emplace(library::gameOfKey(id), job.percent);
        }
    }
    shell_.shelf().setInstalling(std::move(percents));
    std::set<std::string> suspended;
    for (const auto& [id, when] : ports_.suspended()) {
        suspended.insert(id);
    }
    shell_.shelf().setSuspended(std::move(suspended));
}

void ShellApp::handleKeyboard() {
    // Typed characters are read first: the key that opens the search must not also type itself.
    const bool typing = shell_.screens().navigator().typing();
    const input::KeyFrame& frame = window_->keys();
    // The router hears every frame, so a key let go while a field takes the keys is let go.
    const ShortcutRouter::Keys keys = router_.fromKeys(frame);
    const auto letGo = [this, &keys] {
        std::vector<gamepad::Event> released;
        std::ranges::copy_if(keys.events, std::back_inserter(released),
                             [](const gamepad::Event& e) {
                                 return !e.pressed;
                             });
        handleEvents(released);
    };
    if (input::pastePressed(frame) && shell_.screens().navigator().paste()) {
        shell_.inputDevice().noteKey();
        letGo();
        return;
    }
    // A remote's arrows walk the on-screen keyboard; a keyboard's move in the field.
    const bool onKeyboard = keyboardPad_.isOpen() && window_->sharedKeysOnly() &&
                            shell_.inputDevice().current() != input::Device::KeyboardMouse;
    if (keyboardPad_.overGame() && keyboardPad_.systemTyping()) {
        keyboardPad_.typeOverGame(input::readTextInput(frame));
        letGo();
        return;
    }
    if (typing && !onKeyboard) {
        typeIntoField(input::readTextInput(frame));
        letGo();
        return;
    }
    if (shortcutEditor_.capturing()) {
        if (frame.pressed(input::keys::Escape)) {
            shortcutEditor_.cancel();
        } else if (const std::optional<input::Combo> combo = input::pressedCombo(frame)) {
            shell_.inputDevice().noteKey();
            shortcutEditor_.captureKey(*combo);
        }
        return;
    }
    if (keys.any) {
        noteKeys();
    } else if (keys.volume) {
        shell_.inputDevice().noteVolume();
    }
    std::vector<gamepad::Event> guide;
    std::ranges::copy_if(keys.events, std::back_inserter(guide), [](const gamepad::Event& e) {
        return e.button == gamepad::Button::Guide;
    });
    if (remoteHasControls()) {
        // The keys themselves go to the remote game; only Guide stays here.
        if (!guide.empty()) {
            remoteInput_.keepKeys();
        }
        router_.act(keys.actions);
        handleEvents(guide);
        return;
    }
    // The keys go to the stage; a game's shortcuts among them are `handleGameKeys`'s, and over
    // Steam's page only Guide stays here.
    if (stageHasControls()) {
        if (!shell_.inGame()) {
            router_.act(keys.actions);
            handleEvents(guide);
        }
        return;
    }
    if (!keys.events.empty()) {
        remoteInput_.keepKeys();
    }
    router_.act(keys.actions);
    handleEvents(keys.events);
}

void ShellApp::noteKeys() {
    if (window_->sharedKeysOnly()) {
        shell_.inputDevice().noteSharedKey();
    } else {
        shell_.inputDevice().noteKey();
    }
}

void ShellApp::handleRemote() {
    using Said = input::RemoteOk::Said;
    const Said said = window_->takeRemoteOk();
    const bool more = said == Said::More || window_->remoteMenu();
    if (said == Said::Nothing && !more) {
        return;
    }
    shell_.inputDevice().noteRemote();
    // A game in front has the remote's keys itself.
    if (remoteHasControls() || stageHasControls() || relay_.forwarding()) {
        return;
    }
    if (more) {
        openRemoteActions();
    } else {
        actOn(gamepad::Button::A);
    }
}

void ShellApp::openRemoteActions() {
    if (keyboardPad_.isOpen()) {
        // X on its grid: capitals.
        keyboardPad_.act(gamepad::Button::X);
        return;
    }
    if (mappings_.active()) {
        mappings_.nextTab();
        return;
    }
    if (shortcutEditor_.capturing()) {
        return;
    }
    gpu2d::ui::Navigator& navigator = shell_.screens().navigator();
    if (!navigator.atRoot()) {
        remoteActions_.open(RemoteActions::entriesOf(navigator.unboundHints()));
        return;
    }
    ui::HintContext all = hints();
    all.remote = false;
    all.pad = true;
    std::vector<ui::Prompt> prompts = ui::startPrompts(all);
    std::ranges::move(ui::endPrompts(all), std::back_inserter(prompts));
    std::vector<RemoteActions::Entry> entries = RemoteActions::entriesOf(prompts);
    if (browser_.tabs().size() > 1) {
        entries.push_back({"Next tab", gpu2d::ui::Action::NextTab});
        entries.push_back({"Previous tab", gpu2d::ui::Action::PreviousTab});
    }
    remoteActions_.open(std::move(entries));
}

void ShellApp::typeIntoField(const input::TextInput& typed) {
    if (!typed.any()) {
        return;
    }
    // The system's on-screen keyboard is the finger's: it leaves the touch controls up.
    if (!keyboardPad_.systemTyping()) {
        noteKeys();
    }
    gpu2d::ui::Navigator& navigator = shell_.screens().navigator();
    navigator.text(typed.text);
    for (const ui::TypingKey& key : ui::typingKeys) {
        if (typed.*key.pressed) {
            navigator.act(key.action);
        }
    }
}

void ShellApp::followScreenOff() {
    padEvents_ = pads_->takeEvents();
    const ScreenOff::Pass pass{.pads = padEvents_,
                               .touched = window_->touched(),
                               .held = window_->held(),
                               .busy = shell_.inGame() || remotePlay_.streaming() ||
                                       launches_.running(),
                               .wakes = host_.idleSleep ? host_.idleSleep->wakes() : 0,
                               .after = std::chrono::minutes{preferences_.values().screenOffAfter}};
    const auto now = std::chrono::steady_clock::now();
    const bool kept = !screenOff_.follow(pass, now);
    if (host_.powerButton) {
        host_.powerButton->hold(screenOff_.offered() && screenOff_.takesPowerButton(),
                                "it lights the screen");
    }
    router_.fromDark(padEvents_, kept, now);
    if (kept) {
        std::erase_if(padEvents_, [](const gamepad::Event& event) {
            return event.pressed;
        });
        window_->dropPresses();
    }
}

void ShellApp::handlePads() {
    std::vector<gamepad::Event> taken = std::exchange(padEvents_, {});
    // The mouse's buttons are held in the game, where the shell is admitted none of them.
    padMouse_.feed(taken, std::chrono::steady_clock::now());
    const std::vector<gamepad::Event> events = padOwner_.admit(std::move(taken));
    for (const gamepad::Event& event : events) {
        shell_.inputDevice().notePad(event);
        roster_.note(event);
    }
    handleEvents(events);
}

void ShellApp::handlePointer() {
    shell_.edgeGuide().follow(window_->fingers());
    keyboardPad_.fingers(window_->fingers(), std::chrono::steady_clock::now());
    // The phone's own navigation, not a keyboard: it leaves the touch controls up.
    if (window_->systemBack()) {
        if (window_->television()) {
            shell_.inputDevice().noteRemote();
        }
        // A TV's Back has to end at the TV's own home screen, and a remote has no Guide button: on
        // Home it opens the Guide menu, and there it leaves openSU.
        const bool leaves = window_->television() && guideMenu_.atMenu() && !guideMenu_.inGame();
        // A remote game has no use for it, as a game on the runner has none: it opens the menu.
        actOn(remoteHasControls() || relay_.forwarding() ? gamepad::Button::Guide
                                                         : gamepad::Button::B);
        if (leaves) {
            window_->lower();
        }
    }
    // A remote game, or one on the stage, that hides its cursor locks the mouse: the window holds
    // it while the game has the controls, so its motion is sent; any menu over the game lets it go.
    const bool locked = (remoteHasControls() && remotePlay_.pointerHidden()) ||
                        (stageHasControls() && stageLocksPointer());
    window_->holdPointer(locked && !window_->pointer().touch);
    if (!relay_.forwarding()) {
        pointer(window_->pointer());
    }
    // A controller in use hides the pointer until the mouse moves or a finger lands.
    window_->showPointer(shell_.inputDevice().current() != input::Device::Pad &&
                         shell_.inputDevice().current() != input::Device::Remote &&
                         !padMouse_.pointer());
    const bool remote = remoteHasControls();
    // Read again each time the game has the controls back, so a change in the Guide applies.
    if (remote && !remoteTouchShow_) {
        const settings::LayerKeys keys = library::layerKeysOf(remotePlay_.game());
        remoteTouchShow_ = settings::resolveTouchShow(gameSettings_.layers(), keys);
        remoteTouch_->sized(settings::resolveTouchSize(gameSettings_.layers(), keys));
        std::optional<settings::TouchLayout> genre;
        if (const std::optional<std::uint32_t> app = library::steamAppOf(remotePlay_.game())) {
            if (const auto facts = steamFacts_.of(*app)) {
                genre = settings::touchLayoutOfTags(facts->tags);
            }
        }
        const settings::TouchLayoutPick layout =
            settings::resolveTouchLayout(gameSettings_.layers(), keys, genre);
        remoteTouch_->wished(touch::LayoutWish{
            .layout = layout.shown, .console = layout.console, .analog = false, .keyboard = true});
    } else if (!remote) {
        remoteTouchShow_.reset();
    }
    const bool controls =
        remote && window_->hasTouchscreen() &&
        settings::touchWanted(remoteTouchShow_.value_or(settings::TouchShow::Dynamic),
                              shell_.inputDevice().touching());
    remoteTouch_->panel(remotePlay_.panel());
    const display::Placed placed = remotePlacement();
    const touch::Box picture{.x = static_cast<float>(placed.x),
                             .y = static_cast<float>(placed.y),
                             .width = static_cast<float>(placed.width),
                             .height = static_cast<float>(placed.height)};
    handleEvents(
        remoteTouch_->follow(controls, window_->touchSurface(), picture, window_->fingers()));
}

void ShellApp::pointer(const PointerFrame& frame) {
    using gpu2d::ui::PointerEvent;
    using gpu2d::ui::PointerKind;
    const ui::Rect keyboard = shell_.keyboardChrome().taken();
    const bool shells = edgeTouch_.shells(
        frame, shell_.edgeGuide().band(),
        {.x = keyboard.x, .y = keyboard.y, .width = keyboard.width, .height = keyboard.height});
    if (remoteHasControls() && !shells) {
        // A finger brings the touch controls back after a controller's press hid them.
        shell_.inputDevice().notePointer(frame.delta.x, frame.delta.y, !frame.primary.empty(),
                                         frame.touch);
        if (!frame.touch || !remoteTouch_->shown()) {
            const display::Placed picture = remotePlacement();
            remoteInput_.pointer(frame, picture, remotePlay_.pointerHidden());
            if (frame.point && picture.width > 0 && picture.height > 0 &&
                (frame.delta.x != 0.0F || frame.delta.y != 0.0F)) {
                padMouse_.yield((frame.point->x - static_cast<float>(picture.x)) /
                                    static_cast<float>(picture.width),
                                (frame.point->y - static_cast<float>(picture.y)) /
                                    static_cast<float>(picture.height));
            }
        } else {
            remoteInput_.releasePointer();
        }
        return;
    }
    if (stageHasControls() && !shells) {
        shell_.inputDevice().notePointer(frame.delta.x, frame.delta.y, !frame.primary.empty(),
                                         frame.touch);
        hostedInput_->pointer(frame, window_->size(), stageLocksPointer() && !frame.touch);
        if (browserPad_ && (frame.delta.x != 0.0F || frame.delta.y != 0.0F)) {
            browserPad_->yield();
        }
        if (frame.point && (frame.delta.x != 0.0F || frame.delta.y != 0.0F)) {
            padMouse_.yield(frame.point->x / static_cast<float>(window_->size().width),
                            frame.point->y / static_cast<float>(window_->size().height));
        }
        return;
    }
    const bool moved = frame.delta.x != 0.0f || frame.delta.y != 0.0f;
    shell_.inputDevice().notePointer(
        frame.delta.x, frame.delta.y,
        !frame.primary.empty() || frame.right || frame.middle || frame.wheel != 0.0f, frame.touch);
    shell_.home().setFinger(frame.touch);
    gpu2d::ui::Navigator& navigator = shell_.screens().navigator();
    if (!shell_.inputDevice().pointing() || !frame.point) {
        if (pointerIn_) {
            pointerIn_ = false;
            pointerHeld_ = false;
            navigator.pointer(PointerEvent{PointerKind::Leave, {}, 0.0f});
        }
        return;
    }
    pointerIn_ = true;
    const gpu2d::Point at{frame.point->x, frame.point->y};
    // Only a pointer that moved takes focus, so a keyboard or pad move is not undone by a pointer
    // resting where the focus used to be; a finger only moves while it is down.
    if (moved && (pointerHeld_ || !frame.touch)) {
        navigator.pointer(PointerEvent{PointerKind::Move, at, 0.0f});
    }
    for (const bool down : frame.primary) {
        pointerHeld_ = down;
        navigator.pointer(PointerEvent{down ? PointerKind::Down : PointerKind::Up, at, 0.0f});
    }
    // A right click asks for the menu of what it is on; it is never Back.
    if (frame.right) {
        navigator.pointer(PointerEvent{PointerKind::Context, at, 0.0f});
    }
    if (frame.wheel != 0.0f) {
        navigator.pointer(PointerEvent{PointerKind::Wheel, at, frame.wheel});
    }
}

void ShellApp::selectLauncher(library::Source source) {
    if (shell_.gameInView() || !shell_.screens().navigator().atRoot()) {
        return;
    }
    homeShelf_.catchUp();
    // Selecting the store's tile in Library: from its top, whatever is open now.
    search_.clear();
    if (browser_.section() != library::Section::Library) {
        clickSection(library::Tab{library::Section::Library});
    } else if (const std::optional<std::size_t> focus = browser_.top()) {
        homeShelf_.show(*focus);
    }
    const std::vector<ui::Tile>& tiles = shell_.shelf().tiles();
    const auto tile = std::ranges::find_if(tiles, [source](const ui::Tile& candidate) {
        const auto* launcher = std::get_if<library::Launcher>(&candidate.item);
        return launcher != nullptr && launcher->source == source;
    });
    if (tile == tiles.end()) {
        // Shown flat, Library has the store's games and not its tile.
        for (const library::ShelfItem& item :
             library::libraryShelf(library_.games(), library_.sources(), {}, {})) {
            const auto* launcher = std::get_if<library::Launcher>(&item);
            if (launcher != nullptr && launcher->source == source) {
                openFolder(*launcher);
                return;
            }
        }
        shell_.setToast("There's no " + std::string{library::label(source)} + " library here.",
                        false);
        return;
    }
    // input-sound.md 3.4 Navigation: a focus move.
    if (shell_.home().focusTile(static_cast<std::size_t>(tile - tiles.begin()))) {
        sounds_.play(audio::Effect::Navigation);
    }
    openFocusedTile();
}

void ShellApp::clickSection(const library::Tab& tab) {
    if (shell_.gameInView() || !shell_.screens().navigator().atRoot()) {
        return;
    }
    moveToSection(tab);
}

void ShellApp::moveToSection(const library::Tab& tab) {
    const int steps = browser_.stepsTo(tab);
    if (steps != 0) {
        cycleSection(steps);
    }
}

void ShellApp::goToSection(const library::Tab& tab) {
    closePages();
    if (tab != browser_.tab()) {
        moveToSection(tab);
        return;
    }
    search_.clear();
    if (const std::optional<std::size_t> focus = browser_.top()) {
        homeShelf_.show(*focus);
    }
}

void ShellApp::goToFolder(const library::Folder& folder) {
    goToSection(library::Tab{library::Section::Library});
    openFolder(folder);
}

void ShellApp::handleGameKeys() {
    if (GameOverlay* overlay = gameScreen_.overlay()) {
        // The watcher is for a game that has the keyboard; otherwise the shell's window keys are
        // the ones to act on, and acting on both would fire every shortcut twice.
        const bool gameHasKeyboard =
            shell_.inGame() &&
            (hostsGames_ ? stageHasControls()
                         : gameScreen_.mode() != display::OverlayMode::Interactive);
        const bool backOpensMenu =
            gameHasKeyboard && builtInOf(launches_.front(), emulatorSettings_.catalog()) != nullptr;
        handleEvents(router_.fromGame(*overlay, gameHasKeyboard, backOpensMenu));
    }
}

void ShellApp::actOn(gamepad::Button button) {
    if (button == gamepad::Button::Guide && focusFollow_.guideReturns(shell_.inGame())) {
        focusFollow_.bringShellBack();
        return;
    }
    if (button == gamepad::Button::Guide) {
        toggleGuide();
        return;
    }
    if (keyboardPad_.isOpen()) {
        keyboardPad_.act(button);
        return;
    }
    if (mappings_.active()) {
        mappings_.act(button);
        return;
    }
    gpu2d::ui::Navigator& navigator = shell_.screens().navigator();
    if (const std::optional<gpu2d::ui::Action> action =
            ui::interfaceActionOf(button, navigator.typing());
        action && !shortcutEditor_.capturing()) {
        navigator.act(*action);
    } else if (button == gamepad::Button::L2 || button == gamepad::Button::R2) {
        leapOnHome(button == gamepad::Button::L2 ? -1 : 1);
    }
}

void ShellApp::leapOnHome(int by) {
    if (shell_.gameInView() || !shell_.screens().navigator().atRoot() ||
        shortcutEditor_.capturing()) {
        return;
    }
    if (shell_.home().leap(by)) {
        // input-sound.md 3.4 Navigation: a focus move.
        sounds_.play(audio::Effect::Navigation);
    }
}

void ShellApp::backOnHome() {
    if (search_.clear()) {
        // input-sound.md 3.4 ExitConsolesApps: back out of what was opened.
        sounds_.play(audio::Effect::ExitConsolesApps);
    } else if (const std::optional<std::size_t> focus = browser_.back()) {
        // input-sound.md 3.4 ExitConsolesApps: back out of a console, an app category or a
        // collection.
        sounds_.play(audio::Effect::ExitConsolesApps);
        homeShelf_.show(*focus);
    } else {
        // Back at the root of the shell has nothing to go back to; it opens the Guide menu.
        toggleGuide();
    }
}

void ShellApp::stepSection(int by) {
    if (shell_.home().settingsAmongTabs() && browser_.atTabsEnd(by)) {
        openSettingsFromTabs();
        return;
    }
    cycleSection(by);
}

void ShellApp::openSettingsFromTabs() {
    settingsScreen_.open([this](int by) {
        const std::vector<library::Tab>& tabs = browser_.tabs();
        moveToSection(by > 0 ? tabs.front() : tabs.back());
    });
}

void ShellApp::cycleSection(int delta) {
    // Search results belong to no section; moving along the dock ends the search.
    if (!search_.clear()) {
        browser_.leave(shell_.home().focusIndex());
    }
    const std::size_t focus = browser_.cycle(delta);
    shell_.setSection(browser_.tab(), true);
    homeShelf_.show(focus);
    // input-sound.md 3.3 (`dg3.a`): the cue is sized by how many tiles the section shows at once.
    const std::size_t visible = ui::visibleTiles(shell_.shelf().tiles().size());
    if (const std::optional<audio::Effect> cue = audio::dominoFor(visible)) {
        sounds_.play(*cue);
    }
}

std::string ShellApp::closeForPeer() {
    if (!launches_.running()) {
        return {};
    }
    if (retro_.status()) {
        if (std::string refused = retro_.suspend(); !refused.empty()) {
            return "not saved: " + refused;
        }
    }
    closeEveryGame();
    return {};
}

void ShellApp::playOrInstall(const library::Game& game) {
    if (!game.installed && !downloadWait_.waitsFor(game)) {
        panels_.install(game);
        return;
    }
    static_cast<void>(launch(game, LaunchRequest{.profile = profiles_.book().active().id}));
}

bool ShellApp::launch(const library::Game& game, LaunchRequest request) {
    // A hidden run's game is on no screen: nobody hears it, or it plays where the run's own
    // environment says. A guest's plays into the guest's own sink.
    if (request.audience == LaunchAudience::Player &&
        (!settings_.hidden || hiddenSound_.silences())) {
        std::vector<std::string> sound =
            hiddenSound_.silences() ? hiddenSound_.environment()
                                    : screenSound_.environment(settings::resolveSoundOutput(
                                          gameSettings_.layers(), library::layerKeysOf(game)));
        request.environment.insert(request.environment.end(), sound.begin(), sound.end());
    }
    if (downloadWait_.waitsFor(game)) {
        downloadWait_.open(game);
        return false;
    }
    if (!game.installed) {
        panels_.offerInstall(game);
        return false;
    }
    if (hiddenSound_.silences() && library::startsThroughSteam(game)) {
        // Steam starts it with Steam's environment, not with the silent one.
        shell_.setToast("A hidden run plays a Steam client's game only with --sound or PULSE_SINK",
                        true);
        return false;
    }
    if (remotePlay_.waiting()) {
        shell_.setToast("Still waiting for " + remotePlay_.game().hostName + " to let you in");
        return false;
    }
    // Play on a game running here goes back to it.
    if (resumeGameHere(game.id)) {
        return true;
    }
    if (remotePlay_.playing()) {
        const library::Game& streamed = remotePlay_.game();
        if (streamed.hostId == game.hostId && streamed.sourceId == game.sourceId) {
            resumeGame();
            return true;
        }
        shell_.setToast("A game is already running.", false);
        return false;
    }
    // Several games run here at once, but a guest's game is streamed alone.
    if (launches_.running() && request.audience != LaunchAudience::Player) {
        shell_.setToast("A game is already running.", false);
        return false;
    }
    if (launches_.running() && !remotePlay_.guests().empty()) {
        shell_.setToast("Close " + launches_.front().title +
                            " first: a guest plays it from another " OPENSU_DISPLAY_NAME,
                        true);
        return false;
    }
    if (launches_.running() && library::playsStreamed(game)) {
        shell_.setToast("Close the games here first to play from " + game.hostName, true);
        return false;
    }
    if (library::playsStreamed(game)) {
        if (!game.hostOnline) {
            shell_.setToast(
                game.hostName + " is offline. Start " OPENSU_DISPLAY_NAME " there first.", false);
            return false;
        }
        if (!game.unavailable.empty()) {
            shell_.setToast(game.unavailable, true);
            return false;
        }
        const library::Game* busy = library::playingOn(library_.games(), game.hostId);
        if (busy != nullptr &&
            (request.seat == RemoteSeat::Choose || busy->sourceId != game.sourceId)) {
            busyHost_.ask(*busy, game, request);
            return false;
        }
        remotePlay_.start(
            game, remoteMap(game),
            window_->importsPictures() ? stream::PictureMemory::Gpu : stream::PictureMemory::Cpu,
            stream::PictureSize{.width = window_->size().width, .height = window_->size().height},
            request.seat);
        return true;
    }
    if (game.launch.empty()) {
        if (playWait_.begin(game, request)) {
            return true;
        }
        shell_.setToast(
            game.unavailable.empty() ? "no way to start " + game.title : game.unavailable, true);
        return false;
    }
    if (request.audience == LaunchAudience::Player &&
        lookParts_.before(layered_.gapsOf(game), [this, game, request] {
            static_cast<void>(launchReady(game, request));
        })) {
        return true;
    }
    return launchReady(game, std::move(request));
}

std::string ShellApp::streamOnline(const library::Game& game, OnlineWay way) {
    if (!launch(game, LaunchRequest{})) {
        return "it was refused here";
    }
    try {
        remotePlay_.hostOnline(game.id, game.title, std::move(way));
    } catch (const std::runtime_error& failure) {
        lucent::warn("remote", "cannot stream online: {}", failure.what());
        return "it cannot be streamed: " + std::string{failure.what()};
    }
    shell_.setToast("The other player has no copy, so " + game.title + " is streamed from here",
                    false);
    return {};
}

void ShellApp::playOnline(const std::string& title, OnlineWay way) {
    library::Game game;
    game.id = "online";
    game.source = library::Source::Remote;
    game.title = title;
    game.hostName = "the host";
    game.installed = true;
    remotePlay_.startOnline(game, remoteMap(game),
                            window_->importsPictures() ? stream::PictureMemory::Gpu
                                                       : stream::PictureMemory::Cpu,
                            std::move(way));
}

bool ShellApp::launchReady(const library::Game& game, LaunchRequest request) {
    if (routeAsk_.waiting()) {
        shell_.setToast("Another game asks how it should start.", false);
        return false;
    }
    if (saveSharing_.holding() || workshopLaunch_.waiting()) {
        shell_.setToast(saveSharing_.holding() ? "A game is waiting for its saves."
                                               : "A game is waiting for its Workshop items.",
                        false);
        return false;
    }
    library::Game started = game;
    if (routeAsk_.begin(started, request)) {
        return true;
    }
    return launchRouted(started, std::move(request));
}

bool ShellApp::launchRouted(const library::Game& game, LaunchRequest request) {
    if (workshopLaunch_.begin(game, request)) {
        return true;
    }
    return launchWithSaves(game, std::move(request));
}

bool ShellApp::launchWithSaves(const library::Game& game, LaunchRequest request) {
    const auto held =
        std::make_shared<const HeldLaunch>(HeldLaunch{.game = game, .request = request});
    if (saveSharing_.before(game, request.profile, [this, held] {
            static_cast<void>(
                startLaunch(held->game, held->request, profileRunnerSaves(held->request.profile)));
        })) {
        shell_.setToast("Syncing " + game.title + "'s saves first");
        return true;
    }
    const std::filesystem::path saves = profileRunnerSaves(request.profile);
    return startLaunch(game, std::move(request), saves);
}

bool ShellApp::throughFumarole() const {
    return integrations_.current().steam == settings::SteamUse::Fumarole;
}

bool ShellApp::seesInterface() const {
    return !window_->inBackground() && !screenOff_.off() && !rest_.resting();
}

std::vector<std::uint32_t> ShellApp::fumaroleApps() const {
    std::vector<std::uint32_t> apps;
    for (const library::Game& game : library_.games()) {
        if (game.installed && game.fromFumarole) {
            if (const std::optional<std::uint32_t> app = library::steamAppOf(game)) {
                apps.push_back(*app);
            }
        }
    }
    return apps;
}

std::optional<library::Game> ShellApp::localGame(const std::string& id) const {
    const auto found = std::ranges::find_if(library_.games(), [&id](const library::Game& game) {
        return game.id == id && game.installed && game.source != library::Source::Remote;
    });
    return found == library_.games().end() ? std::nullopt : std::optional{*found};
}

bool ShellApp::launchSession(const library::Game& game, const std::filesystem::path& saves) {
    if (launches_.running() || remotePlay_.playing() || saveSharing_.holding()) {
        shell_.setToast("A game is already running.", false);
        return false;
    }
    return startLaunch(game, LaunchRequest{.profile = profiles_.book().active().id}, saves);
}

std::vector<std::filesystem::path> ShellApp::netplayBiosOf(const library::Game& game) const {
    std::vector<std::filesystem::path> files;
    const std::optional<library::roms::CoreBios> bios = emulatorSettings_.biosOf(game.sourceId);
    if (!bios) {
        return files;
    }
    for (const library::roms::CoreBios::File& file : bios->files) {
        if (file.present && file.used) {
            files.push_back(emulatorSettings_.biosFolder() / file.firmware.path);
        }
    }
    return files;
}

std::map<std::string, std::string> ShellApp::netplayOptionsOf(const library::Game& game) const {
    const std::optional<library::Game> linked = library::netplayGame(game, {});
    if (!linked) {
        return {};
    }
    return settings::resolveCoreOptions(gameSettings_.layers(), library::layerKeysOf(*linked));
}

std::filesystem::path ShellApp::profileRunnerSaves(const std::string& profile) const {
    return retro::profileSaveFolder(profiles_.runnerSaves(), profile);
}

bool ShellApp::startLaunch(const library::Game& game, LaunchRequest request,
                           const std::filesystem::path& saves) {
    library::Game started = game;
    if (!started.portDisc.empty()) {
        started.launch.args.push_back(started.portDisc.string());
    }
    if (settings_.hidden && started.fromFumarole) {
        library::fumarole::keepSavesHere(started);
    }
    const library::wine::Prepared wine = wineSettings_.prepare(started);
    if (wine.noRunner) {
        panels_.offerWine(game);
        return false;
    }
    if (!wine.refusal.empty()) {
        shell_.setToast(wine.refusal, true);
        return false;
    }
    const library::roms::EmulatorEntry* builtIn = builtInOf(started, emulatorSettings_.catalog());
    const std::optional<library::LaunchSetup> settingsOf = library::launchSetupOf(
        started, emulatorSettings_.catalog(), emulatorDownloads_.setup().wiiControls, false);
    if (const std::string refused = launches_.admits(
            started, builtIn != nullptr, settingsOf ? settingsOf->config : std::filesystem::path{});
        !refused.empty()) {
        shell_.setToast(refused, true);
        return false;
    }
    if (library::takesLaunchOptions(started)) {
        std::string refusal;
        if (const std::optional<library::LaunchOptions> options = library::readLaunchOptions(
                library::launchOptionsOf(gameSettings_.layers(), started), refusal)) {
            library::addLaunchOptions(*options, started);
        }
    }
    library::addLaunchOptions(library::LaunchOptions{.environment = {}, .arguments = request.join},
                              started);
    std::string control = retro_.begin();
    const std::string unwritten = prepareRetroLaunch(
        started, gameSettings_.layers(), emulatorSettings_.catalog(), retro_.settingsFile(),
        emulatorDownloads_.shaderPack().root(), emulatorDownloads_.presets(),
        presentation_.runnerLossless(), saves, romsetLists_.dats(),
        preferences_.values().embeddedRunner && embedsGames());
    if (!unwritten.empty()) {
        static_cast<void>(retro_.end());
        shell_.setToast("Couldn't save " + game.title + "'s settings. " + ui::sentence(unwritten),
                        true);
        return false;
    }

    // A guest's openSU shows and sounds its own launch; this one's interface stays as it was.
    if (request.audience == LaunchAudience::Player) {
        // input-sound.md 3.4 OpenAppRom: every game launch.
        sounds_.play(audio::Effect::OpenAppRom);
        panels_.showLaunch(game.title, game.artwork);
    }
    if (hostedLaunch(started)) {
        relay_.open();
    }
    recordLaunch(game);

    std::optional<library::LaunchSetup> setup = library::launchSetupOf(
        started, emulatorSettings_.catalog(), emulatorDownloads_.setup().wiiControls,
        wiiRemoteSettings_.realRemotes() && device::findWiiRemotes(hidPlaces_).present());
    mouseMode_.forget(game.id);
    // Whoever starts a game is its player 1.
    pads_->setLead(request.audience == LaunchAudience::Player ? roster_.lastPressed()
                                                              : std::string{});
    // A Wii game on real remotes plays them itself: openSU lets them go for it.
    gamepad::HeldPads held = padOwner_.hold(
        playedMap(game),
        setup && setup->realWiiRemotes ? gamepad::WiiRemoteHold::ToGame
                                       : gamepad::WiiRemoteHold::AsPads,
        library::startsThroughSteam(game) ? gamepad::KeptPads::Read : gamepad::KeptPads::Unseen,
        padShownFor(started));
    applyRumble(&game);
    if (setup) {
        setup->padGuid = held.padGuid;
        setup->padMotion = held.motion;
    }
    if (started.launch.shared) {
        // Wine's device service starts with the shared session and reads the pads by these.
        std::vector<std::string>& shared = started.launch.shared->environment;
        shared.insert(shared.end(), held.environment.begin(), held.environment.end());
    }
    std::vector<std::string> environment = std::move(held.environment);
    environment.push_back(std::move(control));
    if (host_.fileRequests) {
        const bool elsewhere =
            library::startsThroughSteam(game) ||
            std::filesystem::path{started.launch.program}.filename() == "flatpak";
        std::ranges::move(host_.fileRequests->environment(elsewhere ? host::ProgramRuns::Elsewhere
                                                                    : host::ProgramRuns::Here),
                          std::back_inserter(environment));
    }
    if (builtIn != nullptr) {
        const std::optional<RetroAchievementsAccount::Login> login = retroAchievements_.login();
        if (login && login->kind == RetroAchievementsAccount::Login::Kind::Token) {
            environment.push_back("OPENSU_ACHIEVEMENTS_USER=" + login->user);
            environment.push_back("OPENSU_ACHIEVEMENTS_TOKEN=" + login->secret);
        }
    }
    if (library::own::nativeOwn(game)) {
        const std::filesystem::path list = onlineAchievements_.fileOf(game);
        std::error_code failed;
        std::filesystem::create_directories(list.parent_path(), failed);
        if (failed) {
            lucent::warn("achievements", "{}: {}", list.parent_path().string(), failed.message());
        }
        environment.push_back("OPENSU_ACHIEVEMENTS_FILE=" + list.string());
    }
    // A program of this system may be a fan port with the SDK; any other ignores the socket.
    if (library::own::nativeOwn(game) || (game.source.info().plugin && !game.windowsInstall)) {
        if (std::optional<std::string> socket = ports_.begin(game, std::move(request.online))) {
            environment.push_back(std::move(*socket));
        }
    }
    environment.insert(environment.end(), wine.environment.begin(), wine.environment.end());
    environment.insert(environment.end(), started.launch.environment.begin(),
                       started.launch.environment.end());
    environment.insert(environment.end(), std::make_move_iterator(request.environment.begin()),
                       std::make_move_iterator(request.environment.end()));
    // Before the game starts, so it reads the screen it is played on as its own.
    presentation_.showOn(request.screen);
    presentation_.follow(gameInFront(), &started);
    std::ranges::move(presentation_.launchEnvironment(window_->displayDp()),
                      std::back_inserter(environment));
    GameLaunch::Convert convert;
    if (started.launch.conversion) {
        if (builtIn != nullptr) {
            convert = [this, built = *builtIn](const library::RomConversion& conversion,
                                               std::string& error) {
                return romsetConverter_.build(conversion, built, error);
            };
        }
    }
    // A Wine game on macOS shows its windows in the shell's through this socket.
    if (const GameOverlay* overlay = gameScreen_.overlay();
        overlay != nullptr && overlay->embedsWineGames()) {
        if (std::optional<std::string> socket = embed_.open()) {
            environment.push_back(std::move(*socket));
        }
    }
    const bool running = launches_.start(std::move(started), std::move(environment),
                                         builtIn != nullptr, std::move(convert), std::move(setup));
    if (!running) {
        embed_.close();
        ports_.ended(game);
    }
    if (running) {
        playingAs_ = std::move(request.profile);
    }
    if (running && request.audience == LaunchAudience::Player && builtIn == nullptr &&
        presentation_.wantsOwnGenerator(game)) {
        shell_.setToast(
            OPENSU_DISPLAY_NAME
                "'s frame generation works in the libretro runner and remote play, so " +
                game.title + " runs without it",
            false);
    }
    return running;
}

std::vector<library::Game> ShellApp::everyCopy(const library::Game& game) const {
    std::vector<library::Game> games = library_.games();
    for (library::Game& listed : games) {
        listed.hostOnline = true;
    }
    return library::copiesOf(games, game);
}

std::vector<library::Game> ShellApp::copiesOffered(const library::Game& game) const {
    const library::TitleCopies titles{library_.games()};
    // A tile that stands for its own copy plays it by default and still offers the other copies.
    std::vector<library::ShelfItem> shelf;
    for (library::Game& copy : library::keepsOwnCopy(browser_, preferences_.values().view)
                                   ? titles.offeredLeading(game)
                                   : titles.offered(game)) {
        shelf.emplace_back(std::move(copy));
    }
    covers_.apply(shelf);
    std::vector<library::Game> copies;
    copies.reserve(shelf.size());
    for (library::ShelfItem& item : shelf) {
        copies.push_back(std::move(std::get<library::Game>(item)));
    }
    return copies;
}

void ShellApp::cancelLaunch() {
    playWait_.cancel();
    routeAsk_.cancel();
    workshopLaunch_.cancel();
    remotePlay_.cancel();
    launches_.cancel();
}

std::filesystem::path ShellApp::resumeFileOf(const library::Game& game) const {
    return library::saves::runnerResumeFile(profiles_.runnerSaves(), profiles_.book().active().id,
                                            game);
}

std::optional<retro::ResumeHeader> ShellApp::resumeOf(const library::Game& game) const {
    if (game.source == library::Source::Rom) {
        return retro::readResumeHeader(resumeFileOf(game));
    }
    const auto suspended = ports_.suspendedAt(game);
    return suspended ? std::optional{retro::ResumeHeader{.saved = *suspended}} : std::nullopt;
}

std::string ShellApp::startFresh(const library::Game& game) {
    if (game.source != library::Source::Rom) {
        ports_.startFresh(game);
        return {};
    }
    std::string error;
    static_cast<void>(retro::discardResume(resumeFileOf(game), error));
    return error;
}

void ShellApp::openGameSettings(const library::Game& game, EditorRows more, EditorLook look) {
    // input-sound.md 3.4 Open: a panel appears.
    sounds_.play(audio::Effect::Open);
    gpu2d::ui::Navigator& navigator = shell_.screens().navigator();
    navigator.push(std::make_unique<LayeredEditor>(
        layered_, navigator, shell_.screens().chrome(), openSearch(), layered_.forGame(game), look,
        look == EditorLook::Panel ? std::string{"Game settings"} : game.title, std::move(more)));
}

void ShellApp::openPlayingSettings() {
    library::Game game = gamePlaying();
    openGameSettings(game,
                     EditorRows{[this, game] {
                                    return details_.settingsRowsOf(game);
                                },
                                &details_},
                     EditorLook::Panel);
}

void ShellApp::setPadPlayer(const std::string& id, std::size_t player) {
    gamepad::PadOrder& order = preferences_.values().padOrder;
    order = gamepad::placedAt(order, pads_->connected(), id, player);
    preferences_.save();
    pads_->setOrder(order);
}

void ShellApp::setPadVibration(const std::string& key, int percent) {
    std::map<std::string, int>& kept = preferences_.values().padVibration;
    if (percent == 100) {
        kept.erase(key);
    } else {
        kept[key] = percent;
    }
    preferences_.save();
    pads_->setPadStrengths(kept);
}

void ShellApp::setPadColour(const std::string& key, const std::string& colour) {
    std::map<std::string, std::string>& kept = preferences_.values().padColours;
    if (colour.empty()) {
        kept.erase(key);
    } else {
        kept[key] = colour;
    }
    preferences_.save();
}

void ShellApp::turnScreenOff() {
    if (!screenOff_.offered()) {
        shell_.setToast("openSU can turn the screen off only in its own session.", false);
    } else if (!screenOff_.turnOff(std::chrono::steady_clock::now())) {
        shell_.setToast("The screen couldn't be turned off.", true);
    }
}

std::optional<host::Screen> ShellApp::otherScreen() const {
    // On a desktop the list takes a process, too slow for a menu that opens at once.
    if (!settings_.loginSession || host_.screens == nullptr) {
        return std::nullopt;
    }
    const std::optional<std::vector<host::Screen>> screens = host_.screens->read();
    if (!screens) {
        return std::nullopt;
    }
    const auto other = std::ranges::find(*screens, false, &host::Screen::inUse);
    return other == screens->end() ? std::nullopt : std::optional{*other};
}

void ShellApp::showOn(const std::string& id) {
    if (const std::string refused = host_.screens->use(id); !refused.empty()) {
        shell_.setToast(ui::sentence(refused), true);
    }
}

std::optional<std::filesystem::path> ShellApp::losslessDll() const {
    return library::findLosslessDll(
        library::steam::Library::discover(resolved_.home, resolved_.steamRoots));
}

std::chrono::nanoseconds ShellApp::presentInterval() const {
    // Every refresh, so motion and a remote picture land on the vsync grid.
    const std::optional<display::Output> output = window_->output();
    const int hz = output && output->refreshHz > 0 ? output->refreshHz : ShellWindow::shellHz;
    return std::chrono::nanoseconds{std::chrono::seconds{1}} / hz;
}

std::vector<std::filesystem::path> ShellApp::achievementFolders() const {
    std::vector<std::filesystem::path> folders;
    const library::steam::Library steam =
        library::steam::Library::discover(resolved_.home, resolved_.steamRoots);
    for (const std::filesystem::path& root : steam.roots()) {
        folders.push_back(library::statsFolder(root));
    }
    folders.push_back(environment_.fumaroleDataDir / "stats");
    return folders;
}

std::optional<AchievementSource> ShellApp::achievementsOf(const library::Game& game,
                                                          std::chrono::minutes age) {
    if (onlineAchievements_.serves(game)) {
        onlineAchievements_.ask(game, age);
        return AchievementSource{.file = onlineAchievements_.fileOf(game)};
    }
    // A list the game keeps itself goes before that of the Steam app it is matched to.
    if (library::own::nativeOwn(game)) {
        std::filesystem::path own = onlineAchievements_.fileOf(game);
        std::error_code missing;
        if (std::filesystem::is_regular_file(own, missing)) {
            return AchievementSource{.file = std::move(own)};
        }
    }
    if (const std::optional<std::uint32_t> app = library::steamAppOf(game)) {
        return AchievementSource{.app = *app};
    }
    if (game.source != library::Source::Rom || game.file.empty()) {
        return std::nullopt;
    }
    std::filesystem::path file = library::saves::runnerAchievementsFile(
        profiles_.runnerSaves(), profiles_.book().active().id, game);
    if (!runnerKeepsAchievements(game)) {
        onlineAchievements_.askRom(game, file, age);
    }
    return AchievementSource{.file = std::move(file)};
}

bool ShellApp::runnerKeepsAchievements(const library::Game& game) const {
    return launches_.runs(game) && builtInOf(game, emulatorSettings_.catalog()) != nullptr &&
           retroAchievements_.status().kind == RetroAchievementsAccount::Login::Kind::Token;
}

const library::Game* ShellApp::gameInFront() const {
    if (!shell_.inGame() || remotePlay_.streaming()) {
        return nullptr;
    }
    if (focusFollow_.following() && focusFollow_.holder() != display::FocusHolder::Game) {
        return nullptr;
    }
    return &launches_.front();
}

void ShellApp::padsFollowFront() {
    if (!padOwner_.held() || !launches_.running()) {
        padsGame_.clear();
        return;
    }
    const library::Game& front = launches_.front();
    if (front.id == padsGame_) {
        return;
    }
    padsGame_ = front.id;
    padOwner_.playWith(playedMap(front));
    lucent::info("pads", "the pads play with {}'s mapping", front.title);
}

void ShellApp::followSetupWindow() {
    const library::Game* front = launches_.running() ? &launches_.front() : nullptr;
    const bool games =
        focusFollow_.following() && focusFollow_.holder() == display::FocusHolder::Game;
    const std::string& shows = setupWindow_.follow(
        front, games ? focusFollow_.focused() : std::nullopt, std::chrono::steady_clock::now());
    if (mouseMode_.showSetup(shows)) {
        lucent::info("pads", "a setup window {}", shows.empty() ? "is gone" : "has the mouse mode");
        replayMapping();
    }
}

input::ButtonMap ShellApp::playedMap(const library::Game& game) const {
    input::ButtonMap map = mappings_.forGame(game);
    // A host's game takes its mouse with the rest of the controls (`RemoteMouse`).
    if (!library::playsStreamed(game) && !movesGameMouse(hostsGames_)) {
        map.dropMouse();
        return map;
    }
    return mouseMode_.applied(game.id, std::move(map));
}

stream::wire::PadMapping ShellApp::remoteMap(const library::Game& game) const {
    return {.map = padOwner_.forwarding(playedMap(game)), .holdDelay = input::holdDelay};
}

void ShellApp::replayMapping() {
    padMouseGame_.clear();
    padsGame_.clear();
}

void ShellApp::chooseMouseMode(bool on) {
    if (!launches_.running()) {
        return;
    }
    const library::Game& front = launches_.front();
    mouseMode_.choose(front.id, on);
    lucent::info("pads", "mouse mode {} for {}", on ? "on" : "off", front.title);
    replayMapping();
}

const library::Game& ShellApp::gamePlaying() const {
    return remotePlay_.streaming() ? remotePlay_.game() : launches_.front();
}

bool ShellApp::menusBlocked() {
    return panels_.active() || paths_.active() || hostFiles_.active() ||
           artworkSettings_.typing() || achievementSettings_.typing() || mappings_.active() ||
           (sessionInstall_ && sessionInstall_->active()) ||
           (rootHelperInstall_ && rootHelperInstall_->active()) ||
           (polkitPrompt_ && polkitPrompt_->asking()) || shortcutEditor_.capturing() ||
           search_.isOpen();
}

void ShellApp::offerRootHelper() {
    if (!rootHelperInstall_ || !linkKeeper_.missedHelper() || !preferences_.values().steadyWifi ||
        shell_.inGame() || launches_.running() || menusBlocked() ||
        shell_.screens().navigator().active()) {
        return;
    }
    const auto& wifi = machine_.wifi().get();
    const std::string version = host_.rootHelper->version();
    if (!wifi || !wifi->connected || preferences_.values().rootHelperAsked == version) {
        return;
    }
    preferences_.values().rootHelperAsked = version;
    preferences_.save();
    rootHelperInstall_->begin();
}

std::optional<FileRequestController::Asker> ShellApp::askerOf(launch::ProcessId process) {
    // Where no process can be looked up, the one game that runs is the one that asks.
    const bool only = !launch::ProcessTree::available() && launches_.count() == 1;
    for (const GameLaunch::Running& running : launches_.games()) {
        if (only || launches_.owns(running.game.id, process)) {
            const library::Game& game = running.game;
            return FileRequestController::Asker{.title = game.title,
                                                .folder = game.installFolder.empty()
                                                              ? game.file.parent_path()
                                                              : game.installFolder};
        }
    }
    return std::nullopt;
}

void ShellApp::closeRunningGame() {
    closeGameHere(launches_.front().id);
}

bool ShellApp::closeGameHere(const std::string& id, const std::string& why) {
    // The overlay holds until no game is left; another game here takes the screen instead.
    const bool last = launches_.count() == 1;
    if (!launches_.close(id, why)) {
        if (!playWait_.holds(id) && !routeAsk_.holds(id) && !workshopLaunch_.holds(id)) {
            return false;
        }
        lucent::info("launch", "{} will not start: closed while it waited", id);
        playWait_.cancel();
        routeAsk_.cancel();
        workshopLaunch_.cancel();
        panels_.endLaunch();
        return true;
    }
    if (last) {
        gameScreen_.closing();
    }
    return true;
}

bool ShellApp::suspendsItself(const library::Game& game) const {
    const std::optional<port::Saves> saves = ports_.saves(game);
    return saves && saves->suspend;
}

bool ShellApp::suspendsHere(const std::string& id) const {
    const std::vector<GameLaunch::Running> running = launches_.games();
    return std::ranges::any_of(running, [this, &id](const GameLaunch::Running& each) {
        return each.game.id == id && suspendsItself(each.game);
    });
}

bool ShellApp::suspendGameHere(const std::string& id) {
    const std::vector<GameLaunch::Running> running = launches_.games();
    const auto here = std::ranges::find_if(running, [&id](const GameLaunch::Running& each) {
        return each.game.id == id;
    });
    return here != running.end() && suspendsItself(here->game) &&
           ports_.act(here->game, port::PortLink::Act::Suspend);
}

void ShellApp::lostByPlayer(const std::string& id, const std::string& device) {
    if (suspendGameHere(id)) {
        lostGames_.leaving(id, device);
        return;
    }
    const library::Game* game = ownGame(id);
    const std::string title = game == nullptr ? id : game->title;
    if (closeGameHere(id)) {
        lostGames_.ended(title, device, LostGames::End::Closed, shell_.inputDevice().inputs());
    }
}

void ShellApp::followSuspension(const PortSession::Suspension& suspension) {
    const std::optional<std::string> lostFrom = lostGames_.take(suspension.gameId);
    const std::uint64_t inputs = shell_.inputDevice().inputs();
    if (suspension.stillOpen || (lostFrom && !suspension.refused.empty())) {
        closeGameHere(suspension.gameId);
        if (lostFrom) {
            lostGames_.ended(suspension.title, *lostFrom,
                             suspension.refused.empty() ? LostGames::End::Suspended
                                                        : LostGames::End::Closed,
                             inputs);
        }
        return;
    }
    if (!suspension.refused.empty()) {
        remotePlay_.notSuspended(suspension.gameId, suspension.refused);
        shell_.setToast(suspension.refused, true);
        return;
    }
    if (lostFrom) {
        lostGames_.ended(suspension.title, *lostFrom, LostGames::End::Suspended, inputs);
        return;
    }
    shell_.setToast(suspension.title + " is suspended and can be resumed", false);
}

void ShellApp::closeEveryGame() {
    gameScreen_.closing();
    launches_.closeAll();
}

bool ShellApp::resumeGameHere(const std::string& id) {
    if (!launches_.bringToFront(id)) {
        return false;
    }
    resumeGame();
    return true;
}

bool ShellApp::stillOpen(bool closeAsked) {
    // The window's close (Alt+F4) over a game closes the game; at rest, a device that hosts games
    // for others goes on serving them with its window put away.
    bool windowClosed = window_->takeWindowClose();
    if (windowClosed && launches_.running() && !quitting_) {
        closeRunningGame();
        windowClosed = false;
    }
    if (windowAway_) {
        windowClosed = windowAway_->service(windowClosed, hostsForOthers());
    }
    closeAsked = closeAsked || windowClosed;
    // The control channel's close stays asked, so it counts once.
    const bool guideQuit = std::exchange(quitAsked_, false);
    const bool asked = closeAsked || guideQuit || (bridge_.closeRequested() && !quitting_);
    if (asked && quitting_) {
        return false;
    }
    if (asked) {
        quitting_ = true;
        if (launches_.running()) {
            lucent::info("shell", "closing {} game(s) before " OPENSU_DISPLAY_NAME " closes",
                         launches_.count());
            closeEveryGame();
        }
    }
    return !quitting_ || launches_.running();
}

void ShellApp::followBackgroundGames() {
    BackgroundGames::Look look{.games = {},
                               .front = launches_.running() && !remotePlay_.streaming()
                                            ? launches_.front().id
                                            : std::string{},
                               .guests = !remotePlay_.guests().empty()};
    for (const GameLaunch::Running& here : launches_.games()) {
        look.games.push_back({.id = here.game.id, .keys = library::layerKeysOf(here.game)});
    }
    background_.follow(look, BackgroundGames::Clock::now());
}

void ShellApp::openNowPlaying() {
    closePages();
    guideMenu_.close();
    nowPlaying_.open();
}

void ShellApp::touchGuide() {
    if (!router_.takesGesture(gamepad::Event{.button = gamepad::Button::Guide, .pressed = true})) {
        actOn(gamepad::Button::Guide);
    }
}

void ShellApp::toggleGuide() {
    if (shell_.touchKeyboard().isOpen()) {
        keyboardPad_.close();
        return;
    }
    if (quickPanel_.isOpen()) {
        quickPanel_.close();
    }
    if (guideMenu_.inFront() || !menusBlocked()) {
        guideMenu_.toggle();
    }
}

void ShellApp::toggleQuickSettings() {
    if (quickPanel_.isOpen()) {
        quickPanel_.close();
        return;
    }
    if (guideMenu_.inFront() || !menusBlocked()) {
        guideMenu_.close();
        quickPanel_.toggle();
    }
}

void ShellApp::closePages() {
    mappings_.close();
    details_.close();
    settingsScreen_.close();
    giveaways_.close();
    friends_.close();
    downloadsScreen_.close();
    nowPlaying_.close();
    // A game's settings, opened over its details or the running game.
    shell_.screens().navigator().clear();
}

void ShellApp::openDownloads(const std::string& key) {
    // Asked from Downloads' own Updates tab, the screen stays and shows its Downloads tab.
    if (!downloadsScreen_.inFront()) {
        closePages();
    }
    downloadsScreen_.open(key);
}

void ShellApp::downloadAgain(const library::Game& game) {
    const std::string refused =
        game.installed ? wineRunners_.fetch() : panels_.installs().start(game);
    if (!refused.empty()) {
        shell_.setToast("Couldn't download it. " + ui::sentence(refused), true);
    }
}

lan::RemoteInstalls* ShellApp::remoteInstalls() {
    return lan_.node() != nullptr ? &lan_.node()->remoteInstalls() : nullptr;
}

std::vector<DevicesController::PairedDevice> ShellApp::pairedDevices() const {
    std::vector<DevicesController::PairedDevice> paired;
    if (lan_.node() == nullptr) {
        return paired;
    }
    const std::vector<lan::Peer> announced = lan_.announced();
    const std::vector<InstallElsewhere::Device> installers = installElsewhere_.devices();
    for (const lan::Peer& peer : lan_.node()->paired()) {
        const auto installer =
            std::ranges::find_if(installers, [&peer](const InstallElsewhere::Device& device) {
                return device.host.id == peer.id;
            });
        const bool installs = installer != installers.end();
        paired.push_back(DevicesController::PairedDevice{
            .id = peer.id,
            .name = peer.name,
            .inReach = installs ||
                       std::ranges::find(announced, peer.id, &lan::Peer::id) != announced.end(),
            .installs = installs,
            .games = installs ? installer->games : std::nullopt});
    }
    return paired;
}

bool ShellApp::foldersBeside() const {
    return shell_.home().listsFolders() &&
           browser_.page() == library::key(library::Tab{library::Section::Library});
}

void ShellApp::toggleFlat() {
    if (search_.searching() || !browser_.hasFolders() || foldersBeside()) {
        return;
    }
    ui::HomeStyle& home = shell_.home();
    const std::string focused =
        home.focusedGame() != nullptr ? home.focusedGame()->id : std::string{};
    const std::string page = browser_.page();
    preferences_.values().view.flat.toggle(page);
    preferences_.save();
    sounds_.play(preferences_.values().view.flat.contains(page) ? audio::Effect::EnterConsolesApps
                                                                : audio::Effect::ExitConsolesApps);
    homeShelf_.catchUp();
    if (const library::Game* now = home.focusedGame(); now == nullptr || now->id != focused) {
        home.focusTile(0);
    }
}

void ShellApp::openShelfPanel() {
    sounds_.play(audio::Effect::OpenContextMenu);
    shell_.screens().navigator().push(
        std::make_unique<ShelfPanelScreen>(shelfOptions_, browser_.section(), [this] {
            refreshLibrary();
        }));
}

void ShellApp::openGameOf(library::Source store, const std::string& id) {
    const library::Game* game = storeGame(store, id);
    if (game == nullptr) {
        shell_.setToast("That game isn't in the library any more.", false);
        return;
    }
    // A copy: opening the page can search, which reads the library again.
    const std::string gameId = game->id;
    // Downloads may be open over the Guide; the game's page is the shell's own.
    guideMenu_.close();
    if (const std::optional<ControlAnswer> refusal = openDetailsOf(gameId)) {
        shell_.setToast("Couldn't open that game's page.", true);
        lucent::warn("downloads", "cannot open {}: {}", gameId, refusal->body);
    }
}

bool ShellApp::gameKeepsInput() {
    const GameOverlay* overlay = gameScreen_.overlay();
    return gameScreen_.running() && gameScreen_.mode() == display::OverlayMode::Hidden &&
           overlay != nullptr && overlay->gameKeepsInput() && !remotePlay_.streaming() &&
           remotePlay_.guests().empty();
}

void ShellApp::openGameKeyboard() {
    if (remotePlay_.streaming() || !launches_.running()) {
        shell_.setToast("The keyboard can only type into a game running on this device.", false);
        return;
    }
    if (!typesIntoGames(hostsGames_, embed_)) {
        shell_.setToast("The keyboard can't type into this game.", false);
        return;
    }
    if (!gameTyping_) {
        try {
            gameTyping_ = openGameTyping(gameDisplay_, embed_);
        } catch (const std::runtime_error& refused) {
            lucent::error("keyboard", "cannot type into the game: {}", refused.what());
            shell_.setToast(std::string{"cannot type into the game: "} + refused.what(), true);
            return;
        }
    }
    GameOverlay* overlay = gameScreen_.overlay();
    keyboardPad_.openOverGame(*gameTyping_,
                              overlay != nullptr ? overlay->textIsLow() : std::nullopt);
}

void ShellApp::syncOverlay() {
    using display::OverlayMode;
    shell_.followChordHint(router_.longHeld(std::chrono::steady_clock::now()), backButtons_);
    // A screen over Home, the keyboard or the mapping editor takes the buttons; the keyboard over a
    // game leaves it the keys it types, and the one for fingers all but the touches on it.
    const bool fingers = shell_.touchKeyboard().isOpen();
    const bool typing = keyboardPad_.overGame() && !fingers;
    const bool interactive = shell_.libraryOverGame() || shell_.screens().navigator().active() ||
                             (shell_.keyboard().isOpen() && !typing) ||
                             shell_.mappingPage().isOpen();
    const bool passive = fingers || shell_.chordHintVisible() || shell_.noticeVisible() ||
                         shell_.edgeGuide().visible() ||
                         shell_.volumeOsd().visible(std::chrono::steady_clock::now());
    const OverlayMode over = interactive ? OverlayMode::Interactive
                             : typing    ? OverlayMode::Typing
                             : passive   ? OverlayMode::Passive
                                         : OverlayMode::Hidden;
    gameScreen_.show(gameScreen_.running() ? over : OverlayMode::Hidden);
    if (GameOverlay* overlay = gameScreen_.overlay()) {
        const ui::Rect keyboard = shell_.keyboardChrome().taken();
        overlay->shellTouches({.edge = static_cast<int>(std::ceil(shell_.edgeGuide().band())),
                               .left = static_cast<int>(keyboard.x),
                               .top = static_cast<int>(keyboard.y),
                               .right = static_cast<int>(std::ceil(keyboard.right())),
                               .bottom = static_cast<int>(std::ceil(keyboard.bottom()))});
    }
}

std::string ShellApp::outputLine() const {
    const std::optional<display::Output> output = window_ ? window_->output() : std::nullopt;
    if (!output) {
        return {};
    }
    return std::to_string(output->width) + " x " + std::to_string(output->height) + " at " +
           std::to_string(output->refreshHz) + " Hz";
}

std::unique_ptr<update::SelfUpdate> ShellApp::makeSelfUpdate() {
    if (!packageInstaller_) {
        return nullptr;
    }
    return std::make_unique<update::SelfUpdate>(*packageInstaller_, std::string{buildVersion},
                                                environment_.cacheDir, environment_.releaseApi);
}

std::unique_ptr<update::FlatpakUpdates> ShellApp::makeFlatpakUpdates() const {
    const std::filesystem::path flatpak =
        launch::resolveExecutable("flatpak", environment_.executablePath);
    if (flatpak.empty()) {
        return nullptr;
    }
    return std::make_unique<update::FlatpakUpdates>(flatpak.string());
}

void ShellApp::serviceUpdates(std::chrono::steady_clock::time_point now) {
    updatesScreen_.service();
    if (now < nextUpdateCheck_ || shell_.inGame() || remotePlay_.streaming() ||
        remotePlay_.glance().guests > 0 || shell_.screens().navigator().active()) {
        return;
    }
    nextUpdateCheck_ = now + updateCheckEvery;
    updatesScreen_.checkAll();
}

void ShellApp::openSettingsAt(const std::string& page) {
    quickPanel_.close();
    closePages();
    settingsScreen_.openCategory(page);
}

void ShellApp::serviceDevices(std::chrono::steady_clock::time_point now) {
    if (wifi_) {
        const WifiInterest interest = devices_.showsWifi() ? WifiInterest::Page
                                      : quickPanel_.isOpen() || settingsScreen_.isOpen()
                                          ? WifiInterest::State
                                          : WifiInterest::None;
        wifi_->poll(now, interest);
        if (const std::optional<WifiNotice> notice = wifi_->takeNotice()) {
            shell_.setToast(notice->text, notice->error);
        }
    }
    if (bluetooth_) {
        const BluetoothInterest interest = devices_.showsBluetooth() ? BluetoothInterest::Scan
                                           : quickPanel_.shows(QuickLayoutEditor::bluetoothPin())
                                               ? BluetoothInterest::State
                                               : BluetoothInterest::None;
        bluetooth_->poll(now, interest);
        if (const std::optional<BluetoothNotice> notice = bluetooth_->takeNotice()) {
            shell_.setToast(notice->text, notice->error);
        }
    }
    devices_.tick(now);
    padCalibration_.service(now);
    triggerFollow_.service(launches_.running());
    gyroCalibration_.service(now);
    screenshots_.service(now);
}

void ShellApp::setHidden(const library::Game& game, bool hidden) {
    preferences_.values().hidden.set(game, hidden);
    preferences_.save();
    shell_.setToast(game.title + (hidden ? " hidden" : " shown again"));
}

std::optional<bool> ShellApp::onHome(const library::ShelfItem& item) const {
    return library::onHome(library_.games(), item, preferences_.values().home);
}

void ShellApp::setOnHome(const library::ShelfItem& item, bool on) {
    library::setOnHome(library_.games(), item, on, preferences_.values().home);
    preferences_.save();
    // Paired openSUs show this Home after theirs.
    shareLibrary();
    const auto* game = std::get_if<library::Game>(&item);
    const std::optional<library::Folder> folder = library::folderOf(item);
    const std::string name = game != nullptr ? game->title : folder ? library::name(*folder) : "";
    shell_.setToast(name + (on ? " added to Home" : " removed from Home"));
}

gamepad::PadShown ShellApp::padShownFor(const library::Game& game) const {
    const library::EmulatorOption* emulator = library::runningEmulator(game);
    if (emulator != nullptr && library::bindsPads(emulator->id)) {
        return gamepad::PadShown::BoundXbox;
    }
    return settings::showsPlayStationPad(gameSettings_.layers(), library::layerKeysOf(game))
               ? gamepad::PadShown::PlayStation
               : gamepad::PadShown::Xbox;
}

void ShellApp::applyRumble(const library::Game* game) {
    pads_->setRumbleStrength(settings::resolveRumble(gameSettings_.layers(),
                                                     game != nullptr ? library::layerKeysOf(*game)
                                                                     : settings::LayerKeys{}));
}

void ShellApp::recordLaunch(const library::Game& game) {
    preferences_.values().lastPlayed.record(game.id, std::chrono::system_clock::now());
    library_.amend([this](std::vector<library::Game>& games) {
        preferences_.values().lastPlayed.apply(games);
    });
    preferences_.save();
}

void ShellApp::shareLibrary() {
    lan_.share(covers_.shown(library_.games()), remotePlay_.hosting(),
               library::homeGameIds(library_.games(), preferences_.values().home));
}

void ShellApp::serveGuests() {
    lan::CoverDesk* desk = lan_.coverDesk();
    if (desk == nullptr) {
        return;
    }
    covers_.serve(*desk);
    for (const lan::wire::GameMatch& match : desk->takeMatches()) {
        if (const library::Game* game = ownGame(match.game)) {
            keepMatch(*game, match.key, match.title);
        }
    }
}

void ShellApp::keepMatch(const library::Game& game, const std::string& key,
                         const std::string& title) {
    if (game.source == library::Source::Remote) {
        const bool asked = lan_.askPeers(
            [host = game.hostId, match = lan::wire::GameMatch{game.sourceId, key, title}](
                const lan::LanNode& node, const std::stop_token& stop) {
                std::string error;
                if (!node.matchGame(stop, host, match, error)) {
                    lucent::warn("match", "{}: telling its host: {}", match.game, error);
                }
            });
        shell_.setToast(asked ? game.title + " is now matched to " + title
                              : "Cannot reach " + game.hostName,
                        !asked);
        return;
    }
    const settings::Layer layer{settings::Layer::Kind::Game, library::dataId(game)};
    gameSettings_.layers().set(layer, library::matchKey, key);
    gameSettings_.layers().set(layer, library::matchTitleKey, title);
    gameSettings_.save();
    shell_.setToast(game.title + " is now matched to " + title, false);
    // The source's own art comes back with a fresh read, for the match to replace.
    reloadCatalog();
}

void ShellApp::keepName(const library::Game& game, const std::string& name) {
    const settings::Layer layer{settings::Layer::Kind::Game, library::dataId(game)};
    if (name == library::sourceTitleOf(game)) {
        gameSettings_.layers().clear(layer, library::nameKey);
    } else {
        gameSettings_.layers().set(layer, library::nameKey, name);
    }
    gameSettings_.save();
    shell_.setToast("Renamed to " + name, false);
    reloadCatalog();
}

std::optional<library::Game> ShellApp::shownGame(const std::string& id) const {
    const library::Game* own = ownGame(id);
    // A title's tile moves to whichever copy tops it.
    const std::vector<library::Game> copies =
        own == nullptr ? std::vector<library::Game>{} : library::copiesOf(library_.games(), *own);
    for (const ui::Tile& tile : shell_.shelf().tiles()) {
        const auto* game = std::get_if<library::Game>(&tile.item);
        if (game == nullptr ||
            (game->id != id &&
             std::ranges::find(copies, game->id, &library::Game::id) == copies.end())) {
            continue;
        }
        std::vector<library::Game> shown{*game};
        preferences_.values().lastPlayed.apply(shown);
        return std::move(shown.front());
    }
    return std::nullopt;
}

const library::Game* ShellApp::ownGame(const std::string& id) const {
    return library_.find(id);
}

const library::Game* ShellApp::storeGame(library::Source store, const std::string& id) const {
    const std::string sourceId = library::gameOfKey(id);
    const auto found =
        std::ranges::find_if(library_.games(), [store, &sourceId](const library::Game& one) {
            return one.source == store && one.sourceId == sourceId;
        });
    return found == library_.games().end() ? nullptr : &*found;
}

ui::Trail ShellApp::currentTrail() const {
    const settings::Settings& chosen = preferences_.values();
    TrailState state{.tab = browser_.tab(), .folders = browser_.path()};
    if (const library::PlayerFolder* folder = chosen.folders.find(state.tab.folder)) {
        state.tabName = folder->name;
    }
    if (search_.searching()) {
        state.search = chosen.view.search;
    }
    if (chosen.view.filter.any()) {
        state.filter = library::words(chosen.view.filter, filters_.choices());
    }
    if (const ui::GameDetails* details = details_.details()) {
        state.game = details->title;
        state.achievements = achievements_.isOpen();
        state.workshop = workshop_.isOpen();
        state.workshopItem = workshop_.openItem();
        state.mods = mods_.isOpen();
        state.mod = mods_.openMod();
    }
    state.settings = settingsScreen_.category();
    state.giveaways = giveaways_.isOpen();
    state.offer = giveaways_.openOffer();
    state.friends = friends_.isOpen();
    state.friendName = friends_.openName();
    state.installGames = installGames_.isOpen();
    state.downloads = downloadsScreen_.isOpen();
    state.updates = updatesScreen_.isOpen();
    state.nowPlaying = nowPlaying_.isOpen();
    return trailOf(state);
}

void ShellApp::activateCrumb(std::size_t index) {
    const ui::Trail trail = currentTrail();
    if (index >= trail.size() || !ui::isPlace(trail[index]) || shell_.gameInView() ||
        panels_.active()) {
        return;
    }
    // The details page, and the Settings screen are the only panels the trail
    // stays clickable over.
    details_.close();
    const bool settingsAlone =
        settingsScreen_.isOpen() && !paths_.active() && !shell_.keyboard().isOpen();
    if (shell_.screens().navigator().active() && !settingsAlone) {
        return;
    }
    const ui::Crumb& crumb = trail[index];
    if (crumb.kind == ui::CrumbKind::Settings) {
        settingsScreen_.showCategories();
    } else if (crumb.kind == ui::CrumbKind::Section && crumb.tab != browser_.tab()) {
        clickSection(crumb.tab);
    } else if (crumb.kind != ui::CrumbKind::Search) {
        search_.clear();
        const std::optional<std::size_t> focus =
            crumb.kind == ui::CrumbKind::Section  ? browser_.top()
            : crumb.kind == ui::CrumbKind::Folder ? browser_.backTo(crumb.depth)
                                                  : std::nullopt;
        if (focus) {
            homeShelf_.show(*focus);
        }
    }
}

ui::HintContext ShellApp::hints() const {
    // The menus draw their own prompts.
    if (mappings_.active() || shell_.keyboard().isOpen()) {
        return ui::HintContext{};
    }
    // The toolkit screens' hint bar names what their focus does.
    if (!shell_.screens().navigator().atRoot()) {
        return ui::HintContext{};
    }
    if (shortcutEditor_.capturing()) {
        return ui::HintContext{.back = true};
    }
    using Kind = ui::HomeStyle::Press::Kind;
    const ui::HomeStyle& home = shell_.home();
    const library::Game* focused = home.focusedGame();
    const bool game = focused != nullptr;
    const bool folder = home.focusedFolder().has_value();
    // A does what the focus in this style says, which can be a button or a section.
    const Kind press = home.pressed().kind;
    const bool tile = press == Kind::Tile;
    const bool play = game && press == Kind::Play;
    const bool flatten =
        !shell_.gameInView() && !search_.searching() && browser_.hasFolders() && !foldersBeside();
    return ui::HintContext{.back = browser_.canBack(),
                           .clearSearch = search_.searching(),
                           .select = press != Kind::Nothing &&
                                     (!tile || game || folder || home.focusedPlace() != nullptr ||
                                      home.focusedAdd() != nullptr),
                           .details = press == Kind::Details || (tile && game),
                           .play = play,
                           .install = play && !focused->installed &&
                                      focused->source != library::Source::Remote,
                           .menu = game || folder,
                           .search = !shell_.gameInView(),
                           .layout = !shell_.gameInView(),
                           .flatten = flatten,
                           .flat = homeShelf_.flatPages().contains(browser_.page()),
                           .pad = shell_.inputDevice().current() == input::Device::Pad,
                           .remote = shell_.inputDevice().current() == input::Device::Remote};
}

std::optional<launch::SteamState> ShellApp::steamClientState() const {
    if (!integrations_.steamMode()) {
        return std::nullopt;
    }
    return steam_.state();
}

void ShellApp::syncChrome() {
    const ui::HintContext corner = hints();
    shell_.setHints(corner);
    shell_.setLaunchers(
        launcherBadges(steamClientState(), downloadsScreen_.board().rows(), library_.sources(),
                       library_.pairedRunning() + launches_.count(), updatesScreen_.pending()));
    const gpu2d::ui::Navigator& navigator = shell_.screens().navigator();
    // iiSU's Home has no title (pl3.q); openSU's names the focused tile, except over a
    // screen, whose trail names where it is.
    shell_.setTitle(navigator.atRoot() ? shell_.home().pillTitle() : std::string{});
    shell_.setTrail(currentTrail());
    const bool free = !shell_.keyboard().isOpen() && !shell_.mappingPage().isOpen();
    // A finger's buttons wait until it lifts, so nothing moves under its first press.
    if (!pointerHeld_ || !shell_.inputDevice().touching()) {
        touchShown_ = shell_.inputDevice().touching();
    }
    const bool touch = touchShown_ && free;
    shell_.setTouchButtons(ui::Hud::TouchButtons{
        .back = touch && (!navigator.atRoot() || corner.back || corner.clearSearch),
        .menu = touch && (guideMenu_.inFront() || !menusBlocked()),
        .prompts = touch});
    const bool bars = free && shell_.showsBars();
    shell_.topBar().setLive(ui::TopBarChrome::Live{.crumbs = bars && !shell_.gameInView(),
                                                   .launchers = bars && !shell_.gameInView(),
                                                   .buttons = bars && touch});
    shell_.cornerHints().setLive(free);
}

void ShellApp::publishSnapshot() {
    ShellSnapshot next;
    next.games = library_.games().size();
    next.installed = library_.installed();
    const ui::HomeStyle& home = shell_.home();
    next.artworkPending = shell_.artworkPending();
    next.libraryLoading = shell_.shelf().showsLibraryLoading();
    next.imagesPending = shell_.screens().images().pending();
    next.worstFrameUs = static_cast<std::size_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(frameTiming_.worst()).count());
    next.framesDrawn = static_cast<std::size_t>(frameTiming_.drawn());
    if (const library::Game* focused = home.focusedGame(); focused != nullptr) {
        next.focusedId = focused->id;
    } else if (const std::optional<library::Folder> folder = home.focusedFolder()) {
        next.focusedId = std::holds_alternative<library::Console>(*folder)
                             ? "console:" + library::key(*folder)
                             : library::key(*folder);
    } else if (const library::Place* place = home.focusedPlace()) {
        next.focusedId = std::string{place->key()};
    } else if (const library::AddTile* add = home.focusedAdd()) {
        next.focusedId = add->id;
    }
    next.focusedTitle = home.focusedTitle();
    next.section = library::key(browser_.tab());
    next.tabs.clear();
    for (const library::Tab& tab : browser_.tabs()) {
        next.tabs += (next.tabs.empty() ? "" : ",") + library::key(tab);
    }
    next.interfaceStyle = std::string{config::key(interfaceThemeSettings_.style())};
    next.searchOpen = search_.isOpen();
    next.searchText = preferences_.values().view.search;
    next.contextMenuOpen = contextMenu_.isOpen();
    next.detailsOpen = details_.isOpen();
    next.settingsOpen = settingsScreen_.isOpen();
    // Home is no screen to the tools that read this.
    if (const gpu2d::ui::Navigator& navigator = shell_.screens().navigator(); !navigator.atRoot()) {
        next.screen = navigator.top()->id();
        next.screenFocus = navigator.focused();
        next.lookQuestion = lookParts_.open();
    }
    next.nightLightKelvin = static_cast<std::size_t>(nightLight_.kelvin());
    next.nightLightShown = nightLight_.active();
    next.screenOff = screenOff_.off();
    next.folderPickerOpen = paths_.active() || hostFiles_.active();
    next.capturingShortcut = shortcutEditor_.capturing();
    next.mapping = shell_.mappingPage().state();
    next.mappingFocus = shell_.mappingPage().focusName();
    next.mappingTab = shell_.mappingPage().tabName();
    next.padCheck = padCalibration_.shownReading();
    next.volumeShown = shell_.volumeOsd().holding();
    next.chordHint = gamepad::name(shell_.chordHint().modifier().value_or(gamepad::Button::None));
    next.uiScale = static_cast<std::size_t>(interfaceSize(preferences_.values(), sizedScreen_));
    if (const auto& level = volume_.system().state()) {
        next.volumePercent = level->percent;
        next.volumeMuted = level->muted;
    }
    for (const ui::Crumb& crumb : currentTrail()) {
        next.breadcrumb += (next.breadcrumb.empty() ? "" : " > ") + crumb.label;
    }
    next.iconSize = static_cast<std::size_t>(shell_.grid().iconSize());
    next.shelfFlat = browser_.hasFolders() && homeShelf_.flatPages().contains(browser_.page());
    next.shelf = browser_.folder() ? library::key(*browser_.folder()) : next.section;
    next.focusIndex = home.focusIndex();
    next.page = static_cast<std::size_t>(std::max(home.page(), 0));
    next.pageCount = static_cast<std::size_t>(std::max(home.pageCount(), 1));
    next.status = shell_.status();
    next.toast = shell_.toast();
    next.toastIsError = shell_.toastIsError();
    next.launching = launches_.running();
    // What the loop has applied, not what was asked for, so a request that never reached the
    // loop cannot read as in game.
    next.inGame = shell_.inGame();
    for (const EmbedSocket::Window& window : embed_.windows()) {
        next.gameWindows.push_back(
            GameWindowLine{.program = embed_.programOf(window.peer),
                           .title = window.title,
                           .kind = window.kind,
                           .width = static_cast<std::size_t>(std::max(window.width, 0.0)),
                           .height = static_cast<std::size_t>(std::max(window.height, 0.0)),
                           .main = &window == embed_.main()});
    }
    next.libraryOverGame = shell_.libraryOverGame();
    next.gameId = launches_.running() ? launches_.front().id : std::string{};
    for (const GameLaunch::Running& here : launches_.games()) {
        next.gameIds += (next.gameIds.empty() ? "" : ",") + here.game.id;
    }
    next.guideMenuOpen = guideMenu_.isOpen();
    next.edgeGuide = shell_.edgeGuide().visible();
    next.downloadsOpen = downloadsScreen_.isOpen();
    next.downloads = downloadsScreen_.lines();
    for (const InstallElsewhere::Job& job : installElsewhere_.jobs()) {
        next.elsewhere.push_back(
            ElsewhereLine{.device = job.hostName,
                          .game = job.status.game,
                          .title = job.status.title,
                          .state = std::string{lan::wire::key(job.status.stage)},
                          .percent = job.status.percent,
                          .note = job.status.note,
                          .away = job.away});
    }
    for (const InstallElsewhere::Device& device : installElsewhere_.devices()) {
        next.installers.push_back(InstallerLine{.device = device.host.name, .games = device.games});
    }
    next.steam = std::string{launch::name(steam_.state())};
    next.inputDevice = std::string{input::name(shell_.inputDevice().current())};
    next.pointing = shell_.inputDevice().pointing();
    next.launchers = describe(
        launcherBadges(steamClientState(), downloadsScreen_.board().rows(), library_.sources(),
                       library_.pairedRunning() + launches_.count(), updatesScreen_.pending()));
    const LanService::Glance lan = lan_.glance();
    next.lanOn = lan.on;
    next.lanSeen = lan.seen;
    next.lanPaired = lan.paired;
    next.lanCode = lan.code;
    next.lanImport = lanRoms_.glance();
    next.onlineStep = onlinePlay_.glance();
    // A code is a bearer secret: only a hidden run's tools read it off the channel.
    next.onlineCode = settings_.hidden ? onlinePlay_.code() : std::string{};
    if (const ui::GameDetails* shown = details_.details()) {
        if (const ui::SettingsRow* saves = ui::factOf(*shown, "Saves")) {
            next.lanSaves = saves->value;
        }
    }
    next.profile = profiles_.book().active().name;
    next.profiles = profiles_.book().all().size();
    const RemotePlay::Glance remote = remotePlay_.glance();
    next.remotePlay = remote.state;
    next.remotePeer = remote.peer;
    next.remoteGuests = remote.guests;
    next.remoteHeld = remote.held;
    next.remoteAsk = remote.asking;
    next.remoteRoundTripUs = remote.roundTripUs;
    next.remoteBytesPerSecond = remote.bytesPerSecond;
    next.remoteVideo = remote.video;
    next.remoteAudio = remote.audio;

    bridge_.publish(std::move(next));
}

void ShellApp::serviceControlRequests() {
    // Buttons injected over the channel take the same path as a real press, so
    // what the channel exercises is the shell's own handling.
    const ControlBridge::Input queued = bridge_.takeInput(std::chrono::steady_clock::now());
    // Keys and text go to the window's event queue and come back as the keyboard's next frames.
    for (const ControlBridge::Keystroke& stroke : queued.keystrokes) {
        if (const auto* combo = std::get_if<input::Combo>(&stroke)) {
            window_->press(*combo);
        } else {
            window_->type(std::get<std::string>(stroke));
        }
    }
    // The pointer's too, so a posted button is held across frames as the mouse's is.
    for (const PointerInjection& injected : queued.pointer) {
        postPointer(injected);
    }
    if (queued.linkCap) {
        remotePlay_.capLink(*queued.linkCap);
    }
    if (queued.endRemote) {
        remotePlay_.end();
    }
    if (queued.clipboard) {
        window_->setClipboard(*queued.clipboard);
    }
    // An injection carries its releases: without them a direction would repeat forever.
    for (const auto& [event, device] : queued.buttons) {
        if (device == input::Device::KeyboardMouse) {
            shell_.inputDevice().noteKey();
        } else if (device == input::Device::Remote) {
            shell_.inputDevice().noteRemote();
            // Its Menu key, which lists what the other keys do not do.
            if (event.button == gamepad::Button::Start) {
                if (event.pressed) {
                    openRemoteActions();
                }
                continue;
            }
        } else {
            shell_.inputDevice().notePad(event);
        }
        handleEvents({event});
    }

    serviceRecord();
    if (const std::optional<ControlCommand> probe = bridge_.commandWanted()) {
        bridge_.answerCommand(runProbe(*probe));
    }
    const std::optional<FrameKind> wanted = bridge_.frameWanted();
    if (!wanted) {
        return;
    }
    if (*wanted == FrameKind::Remote) {
        bridge_.answerFrame(remotePicture_->pixels(remotePlay_.picture()));
        return;
    }
    homeShelf_.catchUp();
    bridge_.answerFrame(FramePixels{.pixels = capture(), .number = 0});
}

void ShellApp::drawShell(ui::Canvas& canvas, const gpu2d::Surface& target) {
    shell_.draw(canvas, target);
    if (openingSplash_) {
        const bool ready = !shell_.shelf().showsLibraryLoading() && shell_.artworkPending() == 0;
        openingSplash_->draw(canvas, target, std::chrono::steady_clock::now(), ready);
    }
}

gpu2d::image::Bitmap ShellApp::capture() {
    return renderShell(*window_, shell_, [this](ui::Canvas& canvas, const gpu2d::Surface& target) {
        drawShell(canvas, target);
    });
}

void ShellApp::serviceRecord() {
    const std::optional<ControlBridge::RecordCall> call = bridge_.recordWanted();
    if (!call) {
        return;
    }
    using Clock = fileio::FrameRecord::Clock;
    if (!call->start) {
        if (!record_) {
            bridge_.answerRecord(std::nullopt, std::nullopt);
            return;
        }
        const fileio::FrameRecord::Totals totals = record_->finish(Clock::now());
        record_.reset();
        lucent::info("record", "ended: {} frames, {} repeated{}{}", totals.frames, totals.repeated,
                     totals.error.empty() ? "" : "; ", totals.error);
        bridge_.answerRecord(std::nullopt,
                             RecordTotals{totals.frames, totals.repeated, totals.error});
        return;
    }
    gpu2d::image::Bitmap first = capture();
    if (record_ || first.empty()) {
        bridge_.answerRecord(std::nullopt, std::nullopt);
        return;
    }
    const Clock::time_point start = Clock::now();
    const auto startedMicros = std::chrono::duration_cast<std::chrono::microseconds>(
                                   std::chrono::system_clock::now().time_since_epoch())
                                   .count();
    record_ = std::make_unique<fileio::FrameRecord>(
        call->start->path, call->start->fps,
        fileio::FrameRecord::Size{.width = first.width, .height = first.height}, start);
    record_->add(std::move(first.rgba), start);
    lucent::info("record", "{}x{} at {} a second to {}", record_->width(), record_->height(),
                 call->start->fps, call->start->path.string());
    bridge_.answerRecord(
        RecordStarted{record_->width(), record_->height(), call->start->fps, startedMicros},
        std::nullopt);
}

void ShellApp::recordFrame() {
    if (!record_) {
        return;
    }
    const fileio::FrameRecord::Clock::time_point now = fileio::FrameRecord::Clock::now();
    if (record_->due(now)) {
        record_->add(capture().rgba, now);
    }
}

void ShellApp::postPointer(const PointerInjection& injected) {
    using Kind = PointerInjection::Kind;
    const auto sdlButton = [](PointerInjection::Button button) -> std::uint8_t {
        switch (button) {
        case PointerInjection::Button::Middle:
            return SDL_BUTTON_MIDDLE;
        case PointerInjection::Button::Right:
            return SDL_BUTTON_RIGHT;
        case PointerInjection::Button::Left:
            break;
        }
        return SDL_BUTTON_LEFT;
    };
    const ui::Point at{injected.x, injected.y};
    switch (injected.kind) {
    case Kind::Move:
        window_->movePointer(at);
        break;
    case Kind::Click:
        window_->pressPointer(at, SDL_BUTTON_LEFT, true);
        window_->pressPointer(at, SDL_BUTTON_LEFT, false);
        break;
    case Kind::Tap:
        window_->tapPointer(at);
        break;
    case Kind::FingerDown:
        window_->postFinger(at, touch::Finger::Phase::Down);
        break;
    case Kind::FingerMove:
        window_->postFinger(at, touch::Finger::Phase::Move);
        break;
    case Kind::FingerUp:
        window_->postFinger(at, touch::Finger::Phase::Up);
        break;
    case Kind::Down:
    case Kind::Up:
        window_->pressPointer(at, sdlButton(injected.button), injected.kind == Kind::Down);
        break;
    case Kind::Wheel:
        window_->turnWheel(at, injected.wheel, injected.sideways);
        break;
    case Kind::Nudge:
        window_->nudgePointer(at);
        break;
    }
}

bool ShellApp::remoteHasControls() {
    return remotePlay_.showing() && !shell_.libraryOverGame() && !guideMenu_.isOpen() &&
           !menusBlocked() && !shell_.screens().navigator().active();
}

void ShellApp::sendRemoteInput() {
    if (!remotePlay_.streaming()) {
        return;
    }
    for (const gamepad::Rumble& rumble : remotePlay_.takeRumble()) {
        pads_->rumble({}, rumble);
    }
    if (!remoteHasControls()) {
        remoteInput_.release();
        const RemoteInput::State released = remoteInput_.take();
        remotePlay_.input(released.pad, released.motion, released.keys, released.mouse);
        return;
    }
    remoteInput_.axes(pads_->axes());
    remoteInput_.motions(pads_->motions());
    remoteInput_.touchSticks(remoteTouch_->sticks());
    const touch::DeskInput desk = remoteTouch_->desk();
    remoteInput_.touchMouse(desk.mouseButtons, remoteTouch_->takeLook());
    std::vector<std::uint8_t> held = window_->keysHeld();
    for (const std::uint8_t key : desk.keys) {
        if (std::ranges::find(held, key) == held.end()) {
            held.push_back(key);
        }
    }
    remoteInput_.keys(held);
    const RemoteInput::State state = remoteInput_.take();
    remotePlay_.input(state.pad, state.motion, state.keys, state.mouse);
}

bool ShellApp::stageInFront() const {
    return hostsGames_ && (shell_.inGame() || padOwner_.lent() || browserInFront());
}

bool ShellApp::stageLocksPointer() {
    // The browser points where the window's pointer is, whatever cursor the stage reports.
    return !browserInFront() && hostedInput_->hidesCursor();
}

bool ShellApp::hostsForOthers() const {
    return lan_.node() != nullptr && preferences_.values().lanShareGames;
}

bool ShellApp::browserInFront() const {
    return webBrowser_ && webBrowser_->isOpen();
}

bool ShellApp::stageHasControls() {
    if (hostedInput_ == nullptr || hostedPicture_ == nullptr) {
        return false;
    }
    if (browserInFront()) {
        return !guideMenu_.isOpen();
    }
    if (shell_.libraryOverGame()) {
        return false;
    }
    // Steam's page has them until the player leaves it.
    if (!shell_.inGame()) {
        return true;
    }
    return !display::takesPads(gameScreen_.mode()) && !guideMenu_.isOpen() && !menusBlocked() &&
           !shell_.screens().navigator().active();
}

void ShellApp::leaveWebPage() {
    if (const WebPageEnds ends = std::exchange(webEnds_, {}); ends.left) {
        ends.left();
    }
}

bool ShellApp::openWebPage(const std::string& url, const BrowserRun& run, WebPageEnds ends,
                           std::string& failure) {
    leaveWebPage();
    if (!webBrowser_) {
        try {
            webBrowser_ =
                openWebBrowser(WebBrowserPlaces{.program = environment_.browser,
                                                .profile = environment_.dataDir / "browser",
                                                .output = environment_.runtimeDir / "browser.log",
                                                .group = environment_.session + "-browser.scope",
                                                .containment = containment_,
                                                .stage = gameDisplay_},
                               *stageFront_);
        } catch (const std::runtime_error& refused) {
            failure = refused.what();
            return false;
        }
    }
    if (!webBrowser_->open(url, run, failure)) {
        return false;
    }
    webEnds_ = std::move(ends);
    if (!browserPad_) {
        try {
            browserPad_ = std::make_unique<BrowserPad>(gameDisplay_);
        } catch (const std::runtime_error& refused) {
            lucent::error("browser", "the pad cannot reach the browser: {}", refused.what());
        }
    }
    return true;
}

decltype(SteamGridDbCovers::Hooks::pickOnWeb) ShellApp::webPicturePicker() {
    if (!hasWebBrowser()) {
        return {};
    }
    return [this](const std::string& url, std::function<void(const std::string&)> picked,
                  std::string& failure) {
        return openWebPage(url, BrowserRun{.watch = {}, .pickImage = true},
                           WebPageEnds{.reached = std::move(picked)}, failure);
    };
}

void ShellApp::serviceWebBrowser() {
    if (!webBrowser_) {
        return;
    }
    if (const std::optional<std::string> reached = webBrowser_->poll()) {
        if (const WebPageEnds ends = std::exchange(webEnds_, {}); ends.reached) {
            ends.reached(*reached);
        }
    }
    if (!webBrowser_->isOpen()) {
        leaveWebPage();
        browserPad_.reset();
    } else if (browserPad_) {
        browserPad_->follow(std::chrono::steady_clock::now());
    }
}

void ShellApp::showPadPointer() {
    const auto pointer = browserPad_ ? browserPad_->pointer() : padMouse_.pointer();
    shell_.setPicturePointer(pointer ? std::optional{ui::Point{pointer->first, pointer->second}}
                                     : std::nullopt);
}

void ShellApp::sendStageInput() {
    if (hostedPicture_ == nullptr) {
        hostedInput_.reset();
        stageInputRefused_ = false;
        return;
    }
    if (!hostedInput_ && !stageInputRefused_) {
        try {
            hostedInput_ = std::make_unique<HostedInput>(gameDisplay_);
        } catch (const std::runtime_error& refused) {
            lucent::error("stage", "the keyboard and mouse cannot reach the stage: {}",
                          refused.what());
            stageInputRefused_ = true;
        }
    }
    if (hostedInput_) {
        hostedInput_->send(stageHasControls(), window_->keysHeld());
    }
}

bool ShellApp::gameHasControls() {
    if (remotePlay_.streaming()) {
        return remoteHasControls();
    }
    return shell_.inGame() && !guideMenu_.isOpen() && !menusBlocked() &&
           !shell_.screens().navigator().active();
}

void ShellApp::followPadMouse() {
    // Taken every frame, so a hold starts from the turn since its own press.
    PadMouse::Pads pads{.turns = pads_->takeTurns(), .axes = {}};
    const bool remote = remotePlay_.streaming();
    if ((!launches_.running() && !remote) || remote != padMouseRemote_) {
        padMouseGame_.clear();
        padMouse_.end();
        gameActions_.clear();
        padMouseRemote_ = remote;
        return;
    }
    const library::Game& front = gamePlaying();
    if (front.id != padMouseGame_) {
        padMouseGame_ = front.id;
        const input::ButtonMap map = playedMap(front);
        padMouse_.play(map);
        gameActions_ = map.actions();
        if (remote) {
            remotePlay_.playWith(remoteMap(front));
        }
    }
    if (!padMouse_.bound() || (!remote && !movesGameMouse(hostsGames_))) {
        return;
    }
    const bool controls = gameHasControls();
    pads.axes = pads_->axes();
    gpu2d::PixelSize picture = window_->size();
    if (remote) {
        const display::Placed placed = remotePlacement();
        picture = {.width = placed.width, .height = placed.height};
    }
    padMouse_.follow(controls, pads, picture, std::chrono::steady_clock::now());
}

bool ShellApp::followStagePicture() {
    if (!stageInFront()) {
        hostedPicture_.reset();
        stagePictureRefused_ = false;
        return false;
    }
    if (stagePictureRefused_) {
        return false;
    }
    try {
        if (!hostedPicture_) {
            if (!window_->importsPictures()) {
                throw std::runtime_error{"this GPU cannot sample DMA-BUFs"};
            }
            if (!stageCapture_) {
                throw std::runtime_error{"the shell runs outside Gamescope"};
            }
            hostedPicture_ =
                std::make_unique<HostedPicture>(window_->device(), *stageCapture_, [this] {
                    rest_.pictureCame();
                });
        }
        return true;
    } catch (const std::runtime_error& refused) {
        lucent::error("stage", "cannot show the stage's picture: {}", refused.what());
        hostedPicture_.reset();
        stagePictureRefused_ = true;
        return false;
    }
}

display::Placed ShellApp::remotePlacement() const {
    const gpu2d::PixelSize window = window_->size();
    return remotePicture_->placement({.width = window.width, .height = window.height},
                                     static_cast<int>(window_->contentInsets().top),
                                     remoteTouch_->band());
}

std::chrono::steady_clock::time_point ShellApp::pictureVblank(std::chrono::nanoseconds refresh) {
    if (!remotePlay_.generating()) {
        return std::chrono::steady_clock::now();
    }
    const std::chrono::steady_clock::time_point next = window_->nextVblank(refresh);
    // The pass woke for this vblank; the clock's own guess may still be the one before. The plan's
    // time is moved onto the vblanks as seen now, or the next plan would keep its error.
    if (!pictureDue_ || !pictureIsDue()) {
        return next;
    }
    return std::max(next, window_->vblankNear(*pictureDue_, refresh));
}

void ShellApp::followGamePicture() {
    const std::chrono::nanoseconds refresh = presentInterval();
    window_->presentEvery(refresh);
    if (!remotePlay_.streaming()) {
        remotePicture_->clear();
        remoteScaled_ = false;
        // The library covers the game, so its frames are not imported while it is up.
        if (shell_.libraryOverGame()) {
            window_->leaveVblanks();
            return;
        }
        shell_.setPictureBand(0);
        shell_.setPictureControls(std::nullopt, 0);
        shell_.setStreamMeter(std::nullopt);
        if (followStagePicture()) {
            shell_.setPicture(hostedPicture_->view(), hostedPicture_->revision());
            return;
        }
        window_->leaveVblanks();
        const GameOverlay* overlay = gameScreen_.overlay();
        gameBackdrop_->follow(overlay != nullptr && !overlay->seesGame() &&
                                  gameScreen_.mode() == display::OverlayMode::Interactive,
                              retro_);
        shell_.setPicture(gameBackdrop_->view(), 0);
        return;
    }
    const gpu2d::PixelSize window = window_->size();
    remotePlay_.showsIn(window.width, window.height);
    remotePicture_->shapeAs(remotePlay_.shape());
    if (!remoteScaled_) {
        remotePicture_->scaleAs(settings::resolveScaling(gameSettings_.layers(),
                                                         library::layerKeysOf(remotePlay_.game()),
                                                         settings::Upscaler::Guest),
                                remotePlay_.nearest());
        remoteScaled_ = true;
    }
    shell_.setPicture(remotePicture_->view(), remotePicture_->revision());
    shell_.setPictureShape(remotePlay_.shape(), remotePicture_->scaling());
    shell_.setPictureBand(remoteTouch_->band());
    const std::optional<gpu2d::TextureView> controls = remoteTouch_->view();
    shell_.setPictureControls(controls, remoteTouch_->revision());
    shell_.setStreamMeter(preferences_.values().streamMeter
                              ? remotePlay_.reading()
                              : std::optional<stream::StreamReading>{});
}

void ShellApp::followPictureDue() {
    const std::chrono::nanoseconds refresh = presentInterval();
    pictureDue_.reset();
    if (!remotePlay_.streaming()) {
        if (hostedPicture_ && !shell_.libraryOverGame()) {
            if (const std::optional<std::chrono::steady_clock::time_point> came =
                    hostedPicture_->cameAt()) {
                pictureDue_ = window_->drawAt(*came, refresh);
            }
        }
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (const std::optional<std::uint64_t> due = remotePlay_.pictureDue(
            stream::wire::microsOf(now), static_cast<std::uint64_t>(refresh.count()))) {
        const std::chrono::steady_clock::time_point at{std::chrono::microseconds{*due}};
        pictureDue_ = remotePlay_.generating() ? at : window_->drawAt(at, refresh);
    }
    // Without the display's vblanks a generated frame's time is only near one, and a stream at the
    // display's own rate would beat against it, so each pass draws.
    if (!window_->seesVblanks() &&
        (remotePlay_.generating() || remotePlay_.fillsRefresh(refresh))) {
        pictureDue_ = now;
    }
}

bool ShellApp::pictureIsDue() const {
    return pictureDue_ && *pictureDue_ <= std::chrono::steady_clock::now();
}

bool ShellApp::takeGamePicture() {
    if (!remotePlay_.streaming()) {
        if (!hostedPicture_ || shell_.libraryOverGame()) {
            return false;
        }
        const std::uint64_t before = hostedPicture_->revision();
        hostedPicture_->take();
        shell_.setPicture(hostedPicture_->view(), hostedPicture_->revision());
        return hostedPicture_->revision() != before;
    }
    const std::chrono::nanoseconds refresh = presentInterval();
    const std::optional<stream::GuestVideo::Frame> frame =
        remotePlay_.takePicture(stream::wire::microsOf(pictureVblank(refresh)),
                                static_cast<std::uint64_t>(refresh.count()));
    if (!frame) {
        return false;
    }
    const bool shows = remotePicture_->show(*frame);
    if (!shows) {
        remotePlay_.readPicturesBack();
    }
    shell_.setPicture(remotePicture_->view(), remotePicture_->revision());
    return shows;
}

/// Applies what the launch thread and the control channel asked for. Everything
/// that touches the window or the shell happens here, on the loop's thread.
void ShellApp::serviceRequests() {
    const bool launching = launches_.running();
    ports_.service();
    for (const PortSession::Suspension& each : ports_.takeSuspensions()) {
        followSuspension(each);
    }
    std::vector<std::string> playing;
    for (const GameLaunch::Running& here : launches_.games()) {
        playing.push_back(here.game.id);
    }
    saveSharing_.playing(std::move(playing));
    followBackgroundGames();
    hiddenSound_.follow(HiddenGameSound::Clock::now(), [this](launch::ProcessId pid) {
        return launches_.owns(pid);
    });
    if (const std::optional<library::Game> ended = launches_.takeEnded()) {
        embed_.close();
        ports_.ended(*ended);
        if (lan::LanNode* node = lan_.node()) {
            giveNoMore(node->shelf(), *ended);
        }
        layered_.keepScreenTurn(*ended);
        lanNetplay_.ended(*ended);
        lanDrive_.ended(*ended);
        netplayRun_.ended(*ended);
        onlinePlay_.ended();
        saveSharing_.ended(*ended, playingAs_);
        if (const std::optional<std::uint32_t> app =
                ended->fromFumarole ? library::steamAppOf(*ended) : std::nullopt) {
            workshopRefresh_.played(*app);
        }
        static_cast<void>(achievementsOf(*ended, std::chrono::minutes{0}));
    }
    if (padOwner_.held() && !launching) {
        padOwner_.release();
        applyRumble(nullptr);
    }
    if (const std::optional<launch::LaunchProgress> progress = mailbox_.takeProgress()) {
        const bool measured = progress->stage == launch::LaunchProgress::Stage::Updating;
        panels_.update(launch::describe(*progress),
                       measured ? std::optional{progress->fraction} : std::nullopt);
        remotePlay_.hostStage(launch::describe(*progress));
    }
    playWait_.service();
    workshopService_.service();
    friendsService_.stay(messageNotices_.on() && throughFumarole(),
                         preferences_.values().friendsShownAs, FriendsService::Clock::now());
    friendsService_.service(FriendsService::Clock::now());
    messageNotices_.service();
    routeAsk_.service();
    workshopLaunch_.service();
    workshopRefresh_.service(WorkshopRefresh::Clock::now(),
                             !settings_.hidden && !launches_.running() && !remotePlay_.streaming());
    achievementWatch_.service(
        launches_.running() ? achievementsOf(launches_.front(), OnlineAchievements::whilePlayed)
                            : std::nullopt,
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count());
    // Here, not in the wait's hook: a guest's launch starts the wait under the host's lock.
    if (std::optional<std::string> line = playWait_.newLine()) {
        remotePlay_.hostStage(std::move(*line));
    }
    const std::string remoteStage = remotePlay_.stage();
    if (!remoteStage.empty()) {
        if (!panels_.active()) {
            panels_.showLaunch(remotePlay_.game().title, remotePlay_.game().artwork);
        }
        panels_.update(remoteStage, std::nullopt);
    }
    if (!launching && !playWait_.waiting() && !routeAsk_.waiting() && !workshopLaunch_.waiting() &&
        !launches_.running() && remoteStage.empty()) {
        panels_.endLaunch();
        relay_.close();
    }
    panels_.service();
    installQuestions_.service();
    servicePluginAccount();
    if (const std::optional<std::string> reload = bridge_.takeReload()) {
        if (!reload->empty()) {
            shell_.setToast(*reload);
        }
        reloadCatalog();
    }
    const bool running = mailbox_.gameRunning();
    // A remote game plays in this window, so only a game here moves the window aside.
    if (running != gameScreen_.running()) {
        gameScreen_.setRunning(running);
    }
    relay_.follow(running, display::takesPads(gameScreen_.mode()), pads_->connected().size(),
                  window_->touchSurface());
    if (const bool inGame = running || remotePlay_.showing(); inGame != shell_.inGame()) {
        shell_.setInGame(inGame);
        window_->keepScreenOn(inGame);
        shell_.edgeGuide().offerKeyboard(running && typesIntoGames(hostsGames_, embed_));
        closePages();
        panels_.endLaunch();
        if (launches_.frontIsBlank() && remotePlay_.playedFrom().empty()) {
            const library::Game& front = launches_.front();
            if (embed_.gameLeft()) {
                panels_.showClosing(front.title, front.artwork);
            } else {
                panels_.showLaunch(front.title, front.artwork);
                panels_.update(
                    launch::describe({.stage = launch::LaunchProgress::Stage::BetweenWindows}),
                    std::nullopt);
            }
        } else if (!running) {
            // Emulators write their play time as a game ends.
            plugins_.request(library_.games());
        }
    }
    // A game beside others shows its window: the library and its launch panel make way for it.
    if (mailbox_.takeShown() && running) {
        closePages();
        panels_.endLaunch();
        shell_.setLibraryOverGame(false);
    }
    if (std::optional<LaunchMailbox::Toast> toast = mailbox_.takeToast()) {
        shell_.setToast(std::move(toast->text), toast->error);
    }
}

int ShellApp::run() {
    reloadCatalog();

    if (!openWindow(OPENSU_DISPLAY_NAME, settings_.hidden)) {
        return 1;
    }
    // A hidden shell inside Gamescope takes the same overlay and focus path; only its window is
    // unmapped.
    if (session_) {
        // Spanning the screen also draws the home screen at the output's own resolution.
        if (session_->coversMonitor()) {
            const gpu2d::PixelSize size = window_->fillMonitor();
            shell_.setSize(size.width, size.height);
        }
        gameScreen_.attachOverlay(embed_);
        focusFollow_.attach(session_->focusSource(), window_->x11Window());
        padOwner_.serveDesktop(session_->hidesWindow());
        if (!settings_.hidden) {
            windowAway_ = std::make_unique<WindowAway>(
                environment_.assetsDir / "icons" / "opensu.svg", *session_, window_->sdlWindow());
        }
    }
    if (settings_.playSounds) {
        sounds_.open();
    }

    // The control channel is part of the product, not a debug flag: it is how an
    // automated run drives the shell without a controller.
    if (settings_.controlChannel) {
        const std::string token = settings_.guardsControl ? makeControlToken() : std::string{};
        control_ = std::make_unique<ControlChannel>(bridge_, signIn_, settings_.controlPort, token,
                                                    [this] {
                                                        return agentAccess_.allowed();
                                                    });
        if (control_->start() && settings_.guardsControl) {
            publishControlToken(controlTokenFile(environment_.runtimeDir, control_->port()), token);
        }
    }

    // Steam comes up in the background, in its mode, while the shell is already usable.
    integrationSwitch_.begin();

    while (stillOpen(window_->pollEvents(downloadHold_.held()  ? ShellWindow::Behind::Turns
                                         : launches_.running() ? ShellWindow::Behind::Listens
                                                               : ShellWindow::Behind::Stops))) {
        frameTiming_.start(std::chrono::steady_clock::now());
        const std::string_view stretch = rest_.resting()            ? "at rest"
                                         : !shell_.inGame()         ? "out of game"
                                         : shell_.libraryOverGame() ? "library over a game"
                                         : hostsGames_              ? "in game, on the stage"
                                                                    : "in game, beside the shell";
        if (!loopCost_ || stretch != loopStretch_) {
            loopStretch_ = stretch;
            loopCost_.reset();
            loopCost_.emplace(std::string{stretch});
        }
        // A resize changes the framebuffer, so the layout is recomputed before anything is drawn.
        if (const std::optional<gpu2d::PixelSize> size = window_->takeResize()) {
            shell_.setSize(size->width, size->height);
        }
        shell_.setDisplayDp(window_->displayDp());
        shell_.setSafeArea(window_->contentInsets());
        // Files added to a ROM folder while openSU was away show when it comes back.
        if (window_->takeForeground()) {
            lucent::info("catalog", "back in the foreground; listing the library again");
            reloadCatalog();
        }

        integrationSwitch_.service();
        if (session_) {
            session_->service();
        }
        if (stageCapture_) {
            stageCapture_->service();
        }
        padOwner_.lendToSteam(steamGridDbAccount_.signingIn() || offerClaim_.inSteam());
        focusFollow_.service(padOwner_.held() || padOwner_.lent());
        // Between a game's windows Gamescope focuses the shell's window, which then draws its own.
        shell_.setStandsIn(remotePlay_.streaming() ||
                           (shell_.inGame() && focusFollow_.following() &&
                            focusFollow_.holder() == display::FocusHolder::OpenSU));
        shell_.setGameBelow(!hostsGames_);
        shell_.setPictureInFront(stageInFront() && !shell_.inGame());
        if (const std::optional<display::Output> output = window_->output()) {
            presentation_.setScreen(*output);
            if (session_) {
                session_->startGamesAt(*output);
            }
        }
        if (session_) {
            // Steam's own windows are on the shared stage.
            session_->showGame(launches_.running() && !padOwner_.lent() ? launches_.front().id
                                                                        : std::string{});
        }
        presentation_.showOn(remotePlay_.playerScreen());
        presentation_.follow(gameInFront(), launches_.running() ? &launches_.front() : nullptr);
        followSetupWindow();
        padsFollowFront();
        // One game's windows are Gamescope's or the player's to pick; among several games the
        // chosen one is in front.
        stageFront_->follow(launches_.running() ? std::string_view{launches_.front().id}
                                                : std::string_view{},
                            launches_.count() > 1);
        stageFront_->service();
        nightLight_.service(preferences_.values().nightLight, std::chrono::system_clock::now());
        padOwner_.follow(focusFollow_.following(), focusFollow_.holder(),
                         display::takesPads(gameScreen_.mode()), window_->hasFocus());
        followScreenOff();
        handlePads();
        followPadMouse();
        handleKeyboard();
        handlePointer();
        remoteActions_.service();
        handleRemote();
        handleGameKeys();
        if (host_.activity) {
            host_.activity->follow(shell_.inputDevice().padInputs(),
                                   std::chrono::steady_clock::now());
        }
        const bool busy = shell_.inGame() || remotePlay_.streaming() || launches_.running();
        // The presses that only woke the screen are the player's too.
        const std::uint64_t inputs = shell_.inputDevice().inputs() + screenOff_.kept();
        bool away = host_.idle && host_.idle->away();
        if (host_.idleSleep) {
            away = host_.idleSleep->follow(inputs, busy,
                                           hostsForOthers() || preferences_.values().keepAwake ||
                                               screenOff_.picked(),
                                           std::chrono::steady_clock::now());
        }
        const bool resting = rest_.follow(away, busy, inputs, std::chrono::steady_clock::now());
        // In the background nothing is heard, and Android may take the device's stream away. A game
        // that has the player to itself pays for no sound thread of the shell's.
        sounds_.rest(resting || window_->inBackground() || (gameKeepsInput() && sounds_.quiet()));
        if (GameOverlay* overlay = gameScreen_.overlay()) {
            overlay->service();
        }
        volume_.poll(std::chrono::steady_clock::now());
        if (settingsScreen_.isOpen() || quickPanel_.isOpen()) {
            brightness_.poll(std::chrono::steady_clock::now());
        }
        systemControls_.poll(std::chrono::steady_clock::now());
        if (screenSound_.poll(std::chrono::steady_clock::now(), !screenOff_.off())) {
            window_->screenChanged();
        }
        if (const std::optional<ScreenSound::Reading>& reading = screenSound_.reading()) {
            sizeFor(sizedScreenOf(reading->identity, reading->connector, reading->monitorName));
        }
        resolution_.tick(std::chrono::steady_clock::now());
        tv_.tick();
        sounds_.follow(screenSound_.deviceName(), std::chrono::steady_clock::now());
        volume_.follow(screenSound_.target().value_or(audio::NamedSink{}).sink);
        paths_.poll();
        if (fileRequests_) {
            fileRequests_->service();
        }
        if (const auto direction = repeat_.poll(std::chrono::steady_clock::now())) {
            actOn(*direction);
        }

        serviceControlRequests();
        sendRemoteInput();
        sendStageInput();
        serviceWebBrowser();
        showPadPointer();
        serviceRequests();
        serviceCatalog();
        servicePlay();
        if (const std::optional<std::string> path = std::exchange(add_, std::nullopt)) {
            mods_.offerTo(library_.games(), *path, [this, path = *path] {
                ownGames_.add(path);
            });
        }
        integrationWizard_.service();
        plugins_.service();
        lan_.service();
        if (host_.sleep) {
            const bool hosts = hostsForOthers();
            host_.sleep->hold(hosts || preferences_.values().keepAwake,
                              hosts ? "hosting games for other devices"
                                    : "Keep awake is on in Settings");
        }
        lanRoms_.service();
        lanDrive_.service();
        lanProfiles_.service();
        lanLoginAsks_.service();
        lanNetplay_.service();
        onlinePlay_.service();
        portOnline_.service();
        saveSharing_.service();
        remotePlay_.service(launches_.running() || saveSharing_.holding() || playWait_.waiting() ||
                                routeAsk_.waiting() || workshopLaunch_.waiting(),
                            // A guest is offered the game here only while it runs alone.
                            launches_.count() == 1 ? &launches_.front() : nullptr, playingAs_,
                            mailbox_.gameRunning());
        passedAsks_.service(remotePlay_.streaming() ? remotePlay_.game().hostId : std::string{});
        portInvites_.service();
        givenFiles_.service();
        togetherQuestions_.service();
        lookParts_.service();
        launchQuestions_.service(remotePlay_.playedFrom(), remotePlay_.streaming()
                                                               ? remotePlay_.game().hostId
                                                               : std::string{});
        hostFiles_.service(remotePlay_.streaming() ? remotePlay_.game().hostId : std::string{});
        closeAsks_.service();
        lostGames_.service(shell_.inputDevice().inputs());
        batteryWarning_.service(machine_.battery().get(), std::chrono::steady_clock::now());
        busyHost_.service(library_.games());
        installElsewhere_.service();
        installGames_.service();
        delivery_.service();
        covers_.service();
        serveGuests();
        serviceDevices(std::chrono::steady_clock::now());
        serviceUpdates(std::chrono::steady_clock::now());
        agentAccess_.service();
        linkKeeper_.service(std::chrono::steady_clock::now());
        offerRootHelper();
        if (sessionInstall_) {
            static_cast<void>(sessionInstall_->service());
        }
        if (rootHelperInstall_ && rootHelperInstall_->service()) {
            ringLights_.applySaved();
            agentAccess_.applySaved();
            systemControls_.read();
            settingsScreen_.mark(devicesWifiPage);
        }
        if (polkitPrompt_) {
            polkitPrompt_->service();
        }
        emulatorDownloads_.service();
        layered_.service();
        wineRunners_.service(std::chrono::steady_clock::now());
        prefixUpdates_.service();
        downloadsScreen_.service();
        downloadWait_.service();
        downloadHold_.follow(downloadsScreen_.board().rows(), std::chrono::steady_clock::now());
        showInstallsOnTiles();
        peerInstalls_.service();
        nowPlaying_.service();
        profiles_.service();
        themes_.service();
        settingsScreen_.service();
        // After every owner whose values it shows, and before the page that reads its tiles.
        homeShelf_.catchUp();
        onlineAchievements_.service();
        // After every owner whose values its page shows.
        details_.service();
        giveaways_.service();
        achievements_.service();
        workshop_.service();
        mods_.service();
        friends_.service();
        ownGames_.service();
        gameMatch_.service();
        saveCopy_.service();
        gamePage_.service(std::chrono::steady_clock::now());
        guideMenu_.service();
        if (window_->screenKeyboardHidden()) {
            keyboardPad_.close();
        }
        keyboardPad_.follow(shell_.inGame());
        // Keys type into a focused field; the pad and fingers type through openSU's keyboard.
        window_->takeText(shell_.screens().navigator().typing() &&
                              shell_.inputDevice().current() == input::Device::KeyboardMouse,
                          keyboardPad_.systemTyping());
        syncOverlay();
        syncChrome();
        sounds_.playAsked();
        menuMusic_.service(interfaceThemeSettings_.current(),
                           !window_->inBackground() &&
                               MenuMusic::wanted(preferences_.values(), shell_.inGame()));
        shell_.tick(std::chrono::steady_clock::now());
        publishSnapshot();
        // An unmapped window draws nothing, and its artwork still streams in.
        shell_.loadArtwork();
        followGamePicture();
        followPictureDue();
        const std::uint64_t chrome = shell_.chromePrint();
        std::uint64_t print = shell_.framePrint(chrome);
        const bool shellChanged = rest_.changed(print);
        // Gamescope shows nothing while the screen is off, and a window waiting for it would not
        // hear the touch that wakes it.
        const bool draws = !screenOff_.off() && !window_->inBackground() &&
                           (rest_.draws(std::chrono::duration_cast<std::chrono::minutes>(
                                            std::chrono::system_clock::now().time_since_epoch())
                                            .count(),
                                        print, pictureIsDue()) ||
                            openingSplash_ || bridge_.frameWanted() || bridge_.recordWanted());
        const LoopCost::Why why = shellChanged     ? LoopCost::Why::Shell
                                  : pictureIsDue() ? LoopCost::Why::Picture
                                                   : LoopCost::Why::Other;
        // Taken once the swapchain gave a picture to draw into, so a remote frame does not sit
        // out the wait for the next vsync before it is drawn.
        bool pictured = false;
        if (loopCost_) {
            loopCost_->presentBegins();
        }
        const auto undrawn = std::chrono::steady_clock::now();
        const ShellWindow::Presented presented =
            draws ? window_->present([this, &pictured, &print,
                                      chrome](ui::Canvas& canvas, const gpu2d::Surface& target) {
                if (takeGamePicture()) {
                    print = shell_.framePrint(chrome);
                }
                pictured = true;
                drawShell(canvas, target);
            })
                  : ShellWindow::Presented{
                        .began = undrawn, .acquired = undrawn, .submitted = undrawn};
        if (loopCost_) {
            loopCost_->presentEnds(presented.drawn ? std::optional{why} : std::nullopt);
        }
        if (presented.drawn) {
            frameTiming_.drew();
            rest_.drew(print);
            if (openingSplash_ && openingSplash_->over()) {
                openingSplash_.reset();
            }
        }
        recordFrame();
        if (presented.drawn && remotePlay_.streaming()) {
            remotePlay_.passed(stream::wire::microsOf(presented.began),
                               stream::wire::microsOf(presented.acquired),
                               stream::wire::microsOf(presented.submitted));
        }
        if (const std::optional<std::uint32_t> shown = remotePicture_->takeFresh()) {
            remotePlay_.presented(*shown, stream::wire::microsOf(presented.submitted),
                                  presented.drawn);
        }
        // Nothing was drawn: the picture is taken for the next pass, which reports it. A stage's
        // frames nobody can see go back to Gamescope instead.
        if (!pictured && pictureIsDue() &&
            (draws || (screenOff_.off() && remotePlay_.streaming()))) {
            takeGamePicture();
        }
        machine_.service(std::chrono::steady_clock::now());
        if (loopCost_) {
            loopCost_->pass();
        }
        if (resting) {
            rest_.sleep(&ShellWindow::pending);
        } else if (!presented.drawn && gameKeepsInput()) {
            rest_.sleepOverGame(&ShellWindow::pending);
        } else if (!presented.drawn || (pictured && !shellChanged)) {
            // One due that could not be drawn is no reason to hurry.
            const bool hurries = presented.drawn || (!draws && !screenOff_.off());
            const auto until = presented.began + window_->frameInterval();
            GameOverlay* overlay = gameScreen_.overlay();
            if (overlay == nullptr || remotePlay_.streaming() ||
                !overlay->awaitInput(until, &ShellWindow::pending)) {
                rest_.sleep(&ShellWindow::pending, until, [this, hurries] {
                    followPictureDue();
                    return hurries ? pictureDue_ : std::nullopt;
                });
            }
        }
    }

    loopCost_.reset();
    // Anything waiting on a frame will never get one now.
    bridge_.abandonFrame();
    if (control_) {
        control_->stop();
    }
    return 0;
}

bool ShellApp::openWindow(const std::string& title, bool hidden) {
    try {
        window_ = std::make_unique<ShellWindow>(
            ShellWindow::Options{.title = title,
                                 .width = settings_.width,
                                 .height = settings_.height,
                                 .hidden = hidden,
                                 .scale = settings_.scale,
                                 .television = settings_.television,
                                 .waylandDesktop = !environment_.desktopWaylandDisplay.empty(),
                                 .heard = [this] {
                                     rest_.heard();
                                 }});
        shell_.attach(window_->device());
        remotePicture_ =
            std::make_unique<RemotePicture>(window_->device(), window_->importsPictures());
        remoteTouch_ =
            std::make_unique<RemoteTouch>(window_->device(), environment_.assetsDir / "touch");
        gameBackdrop_ = std::make_unique<GameBackdrop>(window_->device());
        if (settings_.loginSession) {
            openingSplash_ = OpeningSplash::open(window_->device(), OpeningSplash::theme);
        }
    } catch (const gpu2d::GpuError& error) {
        lucent::error("shell", "could not open a window: {}", error.what());
        window_.reset();
        // The login session has no desktop to answer a box on.
        if (!hidden && !settings_.loginSession) {
            sayNoGraphics(error.what());
        }
        return false;
    }
    gameScreen_.attach(*window_);
    keyboardPad_.setSystemKeyboard(window_->hasScreenKeyboard());
    return true;
}

bool ShellApp::renderToFile(const std::string& path, bool keyboardPrompts) {
    if (keyboardPrompts) {
        shell_.inputDevice().noteKey();
    }
    if (library_.games().empty()) {
        loadCatalogNow();
        homeShelf_.catchUp();
    } else {
        homeShelf_.show(shell_.home().focusIndex());
    }

    // Textures need a device, and the device a window, which is never mapped.
    if (!openWindow("opensu render", true)) {
        return false;
    }
    shell_.loadArtworkNow();
    lucent::info("render", "loaded artwork for {} of {} tiles", shell_.shelf().loadedArtwork(),
                 shell_.shelf().tiles().size());
    // A still frame shows the grid at rest, after its entrance.
    shell_.tick(std::chrono::steady_clock::now());
    syncChrome();
    shell_.settle();

    const gpu2d::image::Bitmap frame = capture();
    std::string error;
    const std::string png = gpu2d::image::encodePng(frame.rgba, static_cast<unsigned>(frame.width),
                                                    static_cast<unsigned>(frame.height), error);
    if (png.empty()) {
        lucent::error("render", "could not encode the frame: {}", error);
        return false;
    }

    std::ofstream out{path, std::ios::binary};
    out.write(png.data(), static_cast<std::streamsize>(png.size()));
    const bool written = out.good();
    if (written) {
        lucent::info("render", "wrote {}", path);
    } else {
        lucent::error("render", "could not write {}", path);
    }
    return written;
}

} // namespace opensu::app