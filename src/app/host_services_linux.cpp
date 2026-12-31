#include "host_services.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <pwd.h>
#include <unistd.h>

#include "host/bluetooth_pairing.hpp"
#include "host/drm_modes.hpp"
#include "host/wine_file_requests.hpp"
#include "launch/command.hpp"
#include "lucent/log.h"
#include "secrets/secret_store.hpp"
#include "session/root_properties.hpp"
#include "session_file_requests.hpp"
#include "tv/network_television.hpp"
#include "update/versioned_install.hpp"
#include "wayland_desktop_idle.hpp"

namespace opensu::app {
namespace {

/// The player's login name, which a Wi-Fi network saved for the player alone names.
std::string loginName() {
    const passwd* entry = getpwuid(getuid());
    return entry != nullptr && entry->pw_name != nullptr ? std::string{entry->pw_name}
                                                         : std::string{};
}

/// The screens openSU's own Gamescope drives; none when it cannot be asked to switch.
std::unique_ptr<host::Screens> sessionScreens(const std::string& waylandDisplay) {
    try {
        auto root = std::make_shared<session::RootProperties>(
            display::GameDisplaySource::fixed(
                {.x11Display = {}, .waylandDisplay = waylandDisplay, .eiSocket = {}}),
            "move between the screens");
        return host::makeSessionScreens(
            "/sys/class/drm",
            {.forceBuiltIn =
                 [root](bool builtIn) {
                     root->setCardinal("GAMESCOPE_DISPLAY_FORCE_INTERNAL", builtIn ? 1 : 0);
                     root->flush();
                 },
             .setMode =
                 [root](const std::optional<host::ScreenMode>& mode) {
                     const host::ScreenMode asked = mode.value_or(host::ScreenMode{});
                     root->setCardinals("GAMESCOPE_OUTPUT_MODE",
                                        std::array{static_cast<std::uint32_t>(asked.width),
                                                   static_cast<std::uint32_t>(asked.height),
                                                   static_cast<std::uint32_t>(asked.hz)});
                     root->flush();
                 },
             .modes =
                 [](const std::filesystem::path& connector) {
                     return host::modesOf(connector);
                 }});
    } catch (const std::runtime_error& refused) {
        lucent::warn("screens", "{}", refused.what());
        return nullptr;
    }
}

/// The TV's pairing, kept with the player's other secrets.
tv::Kept tvKept(const config::Config& config) {
    static constexpr std::string_view name = "tv-remote";
    const secrets::SecretStore store{config.configDir / secrets::secretsFolder, config.keyring};
    return {
        .read =
            [store] {
                std::string error;
                const std::optional<secrets::SecretStore::Found> found = store.read(name, error);
                if (!error.empty()) {
                    lucent::warn("tv", "the TV's key could not be read: {}", error);
                }
                return found ? found->value : std::string{};
            },
        .write =
            [store](const std::string& kept) {
                std::string error;
                const bool done =
                    kept.empty()
                        ? store.forget(name, error)
                        : store.save(name, "The TV " OPENSU_DISPLAY_NAME " controls", kept, error)
                              .has_value();
                if (!done) {
                    lucent::warn("tv", "the TV's key could not be kept: {}", error);
                }
            }};
}

} // namespace

host::SessionPaths HostServices::sessionPaths(const config::Config& config) {
    host::SessionPaths paths;
    // A session entry naming a version's folder would outlive that folder.
    const std::optional<update::VersionedInstall> versioned =
        update::VersionedInstall::of(config.executable);
    paths.program = versioned ? versioned->command() : config.program;
    paths.stage = config.runtimeDir / "session-install";
    paths.pkexec = launch::resolveExecutable("pkexec", config.executablePath);
    paths.rootStepStandIn = config.rootStepStandIn;
    if (!config.sessionRootStandIn.empty()) {
        for (std::filesystem::path& dir : paths.entryDirs) {
            dir = config.sessionRootStandIn / dir.relative_path();
        }
        paths.selector = config.sessionRootStandIn / paths.selector.relative_path();
        paths.switchEntry = config.sessionRootStandIn / paths.switchEntry.relative_path();
    }
    paths.request = host::DesktopRequest{config.desktopRequest};
    paths.compositorScope = config.session + "-compositor.scope";
    return paths;
}

std::string HostServices::switchToSession(const config::Config& config) {
    return host::makeSessionMode(host::systemRunner(), sessionPaths(config))->switchToSession();
}

host::RootHelperPaths HostServices::rootHelperPaths(const config::Config& config) {
    host::RootHelperPaths paths;
    paths.stage = config.runtimeDir / "root-helper-install";
    paths.pkexec = launch::resolveExecutable("pkexec", config.executablePath);
    paths.rootStepStandIn = config.rootStepStandIn;
    return paths;
}

HostServices HostServices::detect(const config::Config& config, bool hidden, bool loginSession,
                                  launch::Containment containment) {
    HostServices services = over(host::systemRunner(), host::systemSpawner(config.executablePath),
                                 "/sys", hidden, sessionPaths(config), rootHelperPaths(config));
    services.spawn = host::systemSpawner(config.executablePath);
    services.polkit = host::startPolkitAgent(config.messageLocale, config.polkitHelperStandIn);
    const bool ownSession = loginSession && !hidden;
    std::vector<std::unique_ptr<host::FileRequests>> requests;
    using Tested = config::Config::TestedFileRequests;
    if (ownSession || config.testedFileRequests == Tested::Session) {
        requests.push_back(openSessionFileRequests(config, containment, ownSession));
    } else if (!hidden || config.testedFileRequests == Tested::Desktop) {
        requests.push_back(openGameFileRequests(config, containment));
    }
    // A hidden run may share the runtime folder with the openSU the player uses.
    requests.push_back(
        host::serveWineFileRequests(config.runtimeDir / ("files-" + std::to_string(getpid()))));
    std::erase(requests, nullptr);
    if (!requests.empty()) {
        services.fileRequests = host::joinFileRequests(std::move(requests));
    }
    services.screens =
        loginSession && config.insideGamescope
            ? sessionScreens(config.gamescopeWaylandDisplay)
            : host::makeKScreenScreens(host::systemRunner(), config.desktopWaylandDisplay);
    if (hidden) {
        services.screens =
            host::makeReadOnlyScreens(std::move(services.screens), std::string{hiddenRunRefusal});
    } else {
        services.television = tv::makeNetworkTelevision(tvKept(config));
        services.sleep = std::make_unique<host::LogindBlock>(host::Blocked::Sleep);
        services.power = host::withoutOwnBlock(std::move(services.power), *services.sleep);
        try {
            services.activity = host::makeScreenSaverActivity();
        } catch (const std::runtime_error& refused) {
            lucent::info("idle", "openSU cannot tell the desktop of pad input: {}", refused.what());
        }
        if (!loginSession) {
            try {
                services.notices = host::makeDesktopNotices();
            } catch (const std::runtime_error& refused) {
                lucent::info("host", "openSU shows no desktop notifications: {}", refused.what());
            }
        }
        if (loginSession) {
            services.powerButton = std::make_unique<host::LogindBlock>(host::Blocked::PowerButton);
            services.idleSleep = host::makeIdleSleep(services.backlight.get(), *services.power);
        }
    }
    if (!config.desktopWaylandDisplay.empty()) {
        try {
            services.idle =
                std::make_unique<session::WaylandDesktopIdle>(config.desktopWaylandDisplay);
        } catch (const std::runtime_error& refused) {
            lucent::info("idle", "openSU cannot tell when the desktop is idle: {}", refused.what());
        }
    }
    return services;
}

HostServices HostServices::over(const host::Runner& run, const host::Spawner& spawn,
                                const std::filesystem::path& sysRoot, bool hidden,
                                host::SessionPaths paths, host::RootHelperPaths helper) {
    HostServices services;
    const bool standInStep = !paths.rootStepStandIn.empty();
    services.power = hidden ? host::makeRefusingPower(std::string{hiddenRunRefusal})
                            : host::makeLogindPower(run);
    services.session = host::makeSessionMode(run, std::move(paths));
    if (hidden) {
        services.session = host::makeReadOnlySessionMode(
            std::move(services.session), std::string{hiddenRunRefusal}, standInStep);
    }
    services.bluetooth = host::makeBluez(run, spawn, host::pairOnSystemBus);
    services.wifi =
        host::makeNetworkManagerWifi(run, host::systemNetworkManagerCalls(), loginName());
    services.backlight = host::makeLogindBacklight(run, sysRoot / "class/backlight");
    const bool standInHelper = !helper.rootStepStandIn.empty();
    services.rootHelper = host::makeSudoRootHelper(run, std::move(helper));
    if (hidden) {
        services.rootHelper = host::makeReadOnlyRootHelper(
            std::move(services.rootHelper), std::string{hiddenRunRefusal}, standInHelper);
    }
    services.sensors = host::makeSysfsSensors(sysRoot);
    services.powerProfiles =
        host::withArmouryLimits(*services.rootHelper, sysRoot, host::makePowerStationProfiles(run));
    if (hidden) {
        services.bluetooth = host::makeReadOnlyBluetooth(std::move(services.bluetooth),
                                                         std::string{hiddenRunRefusal});
        services.wifi =
            host::makeReadOnlyWifiNetworks(std::move(services.wifi), std::string{hiddenRunRefusal});
        if (services.backlight) {
            services.backlight = host::makeReadOnlyBacklight(std::move(services.backlight));
        }
        services.powerProfiles = host::makeReadOnlyPowerProfiles(std::move(services.powerProfiles),
                                                                 std::string{hiddenRunRefusal});
    }
    return services;
}

} // namespace opensu::app
