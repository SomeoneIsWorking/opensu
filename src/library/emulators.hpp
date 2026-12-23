// emulators — which emulator starts each system's games on this machine, and how.
//
// The emulators are the catalog's (`emulator_catalog`). One is installed when openSU
// downloaded its AppImage, or, for each of its launchers in turn, a program of it is on PATH, an
// AppImage of it is in one of the usual folders, its Flatpak is installed, or its Android app is;
// the first found is the one that runs. A built-in emulator is installed when its core is found
// (`libretro_cores`) and runs on openSU's runner, `opensu-retro`. The first emulator of
// the catalog found for a system serves it, except a core openSU ships, which serves a game
// only when picked (the mGBA link core, for linked play); an override from configuration replaces
// the search for its system.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "android_apps.hpp"
#include "appimage_runtime.hpp"
#include "config/config.hpp"
#include "core_target.hpp"
#include "downloaded_emulators.hpp"
#include "emulator_catalog.hpp"
#include "game.hpp"
#include "libretro_cores.hpp"
#include "shader_pack.hpp"
#include "visual_presets.hpp"
#include "wii_controls.hpp"

namespace opensu::library::roms {

/// How a built-in emulator's runner runs: as the player's, or for a hidden shell's tool run with no
/// sound device and no pads (`Silent`, its window drawn where it is) or also drawing offscreen
/// (`Hidden`).
enum class RunnerMode : std::uint8_t { Player, Silent, Hidden };

/// Where emulators are looked for.
struct EmulatorSearch {
    std::vector<std::filesystem::path> executablePath;
    std::vector<std::filesystem::path> appImageDirs;
    /// Flatpak installations' `app` directories.
    std::vector<std::filesystem::path> flatpakDirs;
    /// Where macOS app bundles are installed; none off macOS.
    std::vector<std::filesystem::path> macAppDirs;
    /// Installed Android apps' package names (`installedAndroidApps`).
    std::vector<std::string> androidApps;
    /// openSU's own downloads; empty for none.
    std::filesystem::path downloads;
    /// Whether AppImages can start here.
    FuseSupport fuse;
    /// Where built-in emulators' cores are looked for.
    CoreSearch cores;
    /// openSU's libretro runner, which built-in emulators start; empty for none.
    std::filesystem::path runner;
    /// The runner's system folder, where cores look for their BIOS files.
    std::filesystem::path system;
    /// How the runner starts.
    RunnerMode runnerMode{RunnerMode::Player};

    /// PATH, then openSU's downloads under `dataDir`, ~/Applications, ~/AppImages and
    /// ~/.local/bin for AppImages, then the user's and the system's Flatpak installations; cores
    /// as `CoreSearch::standard` looks for them, run by `runner` with BIOS files in `system`,
    /// as `runnerMode` says; the shell names each launch's saves folder
    /// (`prepareRetroLaunch`).
    [[nodiscard]] static EmulatorSearch
    standard(const std::filesystem::path& home, const std::filesystem::path& dataDir,
             std::vector<std::filesystem::path> executablePath, std::filesystem::path runner,
             std::filesystem::path system, RunnerMode runnerMode);
};

/// How an emulator got onto this machine.
enum class InstallSource : std::uint8_t {
    /// A program on PATH: a system package or the player's own build.
    Program,
    /// An AppImage the player put in one of the usual folders.
    AppImage,
    /// An AppImage openSU downloaded.
    Downloaded,
    Flatpak,
    /// An installed Android app, started by an intent.
    AndroidApp,
    /// A macOS app bundle, started by the program inside it.
    MacApp,
    /// A core openSU downloaded from the libretro buildbot.
    DownloadedCore,
    /// A core openSU downloaded from its own build's release (`EmulatorEntry::release`).
    ReleasedCore,
    /// A core in RetroArch's or the system's core folder.
    Core,
};

/// The source's name as the player reads it.
[[nodiscard]] std::string_view label(InstallSource source);
/// Whether openSU downloaded it, so it updates and removes it.
[[nodiscard]] bool downloadedByOpenSU(InstallSource source) noexcept;

/// An emulator found here.
struct EmulatorInstall {
    std::string id;
    InstallSource source{InstallSource::Program};
    /// The program, the AppImage, the Flatpak's app id, or the core.
    std::string where;
    /// Empty when the source does not say.
    std::string version;
    /// The program and its words, `{rom}` where the game goes.
    std::vector<std::string> command;
    /// Why it cannot start here, with what fixes it; empty when it can.
    std::string problem;
};

class Emulators {
  public:
    /// Each system's command: words with `{rom}` where the game's file goes, or the file
    /// appended when no word holds it.
    using Commands = std::map<std::string, std::vector<std::string>, std::less<>>;

    /// Finds the catalog's emulators. `overrides` are keyed by system ("ps2").
    [[nodiscard]] static Emulators discover(EmulatorCatalog catalog, const EmulatorSearch& search,
                                            const Commands& overrides);

    [[nodiscard]] const EmulatorCatalog& catalog() const noexcept {
        return catalog_;
    }

    /// The emulator `id` as found here, or nothing when it is not installed.
    [[nodiscard]] const EmulatorInstall* installed(std::string_view id) const;

    /// Every emulator of `system`, each as it would start `rom`: installed or not, in the order
    /// the catalog lists them. A configured override is listed first as "Custom".
    [[nodiscard]] std::vector<EmulatorOption> options(std::string_view system,
                                                      const std::filesystem::path& rom) const;

    /// The name of the emulator `launch` uses for `system`, or nothing when none serves it.
    [[nodiscard]] std::string chosenName(std::string_view system) const;

    /// The command that starts `rom` on `system`; nothing when no emulator for it was found.
    [[nodiscard]] std::optional<LaunchSpec> launch(std::string_view system,
                                                   const std::filesystem::path& rom) const;

    /// The emulators that would serve `system`, for telling the player what to install.
    [[nodiscard]] std::vector<std::string_view> candidates(std::string_view system) const;

    /// The name an override from configuration is listed under.
    static constexpr std::string_view customName = "Custom";

  private:
    EmulatorCatalog catalog_;
    Commands overrides_;
    /// The installed emulators by id.
    std::map<std::string, EmulatorInstall, std::less<>> installs_;
    Commands commands_;
    /// The emulator found for each system, by name.
    std::map<std::string, std::string, std::less<>> names_;
};

/// What a search for emulators needs: the catalog, where to look, the configured overrides.
struct EmulatorSetup {
    EmulatorCatalog catalog;
    EmulatorSearch search;
    Emulators::Commands overrides;
    /// The buildbot folder cores are downloaded from, ending in /.
    std::string coreSource{coreTarget.buildbotFolder};
    /// Where release listings are kept (`EmulatorRelease`); empty keeps none.
    std::filesystem::path cacheDir{};
    /// openSU's shader pack; an empty folder for none.
    ShaderPack shaders{std::filesystem::path{}};
    /// The shader pack zip downloaded.
    std::string shaderSource{shaderPackUrl};
    /// The visual preset catalog and its art; none for no presets.
    VisualPresets presets{};
    /// How each Wii game's remote is played on a pad.
    WiiControls wiiControls{};
    /// Where newer release sources come from; none in a setup that downloads nothing.
    std::optional<SourceFeed> feed{};
    /// Reads the catalog again, with the newest sources `feed` kept.
    std::function<EmulatorCatalog()> rereadCatalog{};
    /// Whether standalone emulators and the configured overrides count; without them only the
    /// built-in emulators are searched for.
    bool standalone{true};

    /// The standard search for `config`, with the catalog shipped in its assets folder. A `hidden`
    /// shell starts the runner silent inside a Gamescope, whose screen alone its window reaches,
    /// else hidden. Without a runner it has no core, shader pack or preset, and nothing to
    /// download.
    [[nodiscard]] static EmulatorSetup standard(const config::Config& config, bool hidden,
                                                bool standalone);

    /// Whether `entry` counts in this setup.
    [[nodiscard]] bool counts(const EmulatorEntry& entry) const noexcept {
        return standalone || entry.builtIn();
    }

    /// Searches now; what is installed changes as the player installs and removes.
    [[nodiscard]] Emulators discover() const {
        if (!standalone) {
            return Emulators::discover(catalog.builtInOnly(), search, {});
        }
        return Emulators::discover(catalog, search, overrides);
    }
};

} // namespace opensu::library::roms
