// A Mac's two lines of Wine, the Rosetta builds and the arm64 releases, from a made release list
// and made archives through the shipping download, settings and rotation: which line a Mac is kept
// on, an arm64 Wine unpacked by hand taken over, the arm64 one asked for in Settings, and an old
// macOS told what it needs. Runs on every platform, the macOS given.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "clock/file_time.hpp"
#include "clock/iso_time.hpp"
#include "launch/command.hpp"
#include "library/ge_proton.hpp"
#include "preferences.hpp"
#include "support/release_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "wine_runners.hpp"
#include "wine_settings.hpp"

namespace {

namespace fs = std::filesystem;
namespace ge = opensu::library::ge_proton;
using namespace opensu;

constexpr ge::MacVersion current{.major = 26, .minor = 4};
constexpr ge::MacVersion old{.major = 15, .minor = 6};
constexpr const char* firstTag = "wine-arm64-1a76d2f-fex-abc1333";
constexpr const char* secondTag = "wine-arm64-df571d4-fex-829c048";
constexpr const char* thirdTag = "wine-arm64-0000001-fex-0000002-dxmt-0000003";

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}

std::string sha256Of(const std::string& bytes) {
    return lucent::content::sha256_hex(
        lucent::content::sha256(std::as_bytes(std::span{bytes.data(), bytes.size()})));
}

/// geproton-mac's release list, with a runner archive that tells its tag.
class Releases {
  public:
    explicit Releases(fs::path scratch) : scratch_{std::move(scratch)} {
    }

    /// Lists `tag`, a prerelease published at `when`; with `sound` false its digest is another's.
    void addArm64(const std::string& tag, const std::string& when, bool sound = true) {
        const fs::path made = scratch_ / tag;
        write(made / "wine-arm64" / "bin" / "wine", tag);
        write(made / "wine-arm64" / "lib/wine/aarch64-windows/kernel32.dll", "");
        const fs::path archive = scratch_ / (tag + ".tar.gz");
        const std::optional<int> packed = launch::runStreaming(
            "tar", {"-C", made.string(), "-czf", archive.string(), "wine-arm64"},
            [](std::string_view) {
            },
            {});
        expect(packed == 0, "an archive is made");
        std::ifstream in{archive, std::ios::binary};
        const std::string bytes{std::istreambuf_iterator<char>{in},
                                std::istreambuf_iterator<char>{}};
        const std::string path = "/dl/" + tag + "/wine-arm64.tar.gz";
        server_.put(path, bytes);
        list_.push_back(
            {{"tag_name", tag},
             {"published_at", when},
             {"prerelease", true},
             {"assets",
              {{{"id", static_cast<int>(list_.size()) + 1},
                {"name", "wine-arm64.tar.gz"},
                {"size", bytes.size()},
                {"digest", "sha256:" + (sound ? sha256Of(bytes) : std::string(64, '0'))},
                {"browser_download_url", server_.base() + path}},
               {{"id", static_cast<int>(list_.size()) + 1000},
                {"name", "wine-arm64-sdk.tar.gz"},
                {"browser_download_url", server_.base() + "/dl/sdk"}}}}});
        server_.put("/releases", list_.dump());
    }

    [[nodiscard]] std::string api() const {
        return server_.base() + "/releases";
    }

  private:
    fs::path scratch_;
    nlohmann::json list_ = nlohmann::json::array();
    test::ReleaseServer server_;
};

/// A Mac's Settings › Runners › Wine and its runners, with GOG signed in.
struct Mac {
    Mac(fs::path root, std::string api, ge::MacVersion version)
        : dir{std::move(root)}, config{configIn(dir)},
          preferences{settings::Store{dir / "settings.json"},
                      [](const std::string&) {
                      }},
          runners{dir,
                  {},
                  std::move(api),
                  false,
                  app::WineRunners::Hooks{.say =
                                              [this](const std::string& text, bool error) {
                                                  said = text;
                                                  failed = error;
                                              },
                                          .changed =
                                              [this] {
                                                  wine.rescan();
                                              },
                                          .wanted =
                                              [] {
                                                  return true;
                                              },
                                          .keepCurrent =
                                              [this] {
                                                  return preferences.values().keepGeProtonCurrent;
                                              },
                                          .inUse =
                                              [this] {
                                                  return wine.inUse();
                                              },
                                          .gameRunning =
                                              [] {
                                                  return false;
                                              },
                                          .chosen =
                                              [this] {
                                                  return wine.chosen();
                                              },
                                          .moved =
                                              [this](const app::WineRunners::Moved& moved) {
                                                  wine.follow(moved);
                                              }},
                  version},
          wine{preferences, config, integrations, runners,
               app::WineSettings::Hooks{.say =
                                            [this](const std::string& text, bool) {
                                                said = text;
                                            },
                                        .games =
                                            [] {
                                                return std::vector<library::Game>{};
                                            },
                                        .gameRunning =
                                            [] {
                                                return false;
                                            }}} {
        settle();
        wine.rescan();
    }

    static config::Config configIn(const fs::path& dir) {
        config::Config config;
        config.dataDir = dir;
        config.home = dir;
        return config;
    }

    /// Serves until the job running ends, and once more for what it left.
    void settle() {
        do {
            std::this_thread::sleep_for(std::chrono::milliseconds{5});
        } while (runners.busy());
    }
    /// The next day's scheduled check, done; whether one ran.
    bool nextDay() {
        now += std::chrono::hours{25};
        runners.service(now);
        const bool ran = runners.busy();
        settle();
        runners.service(now);
        settle();
        return ran;
    }
    [[nodiscard]] fs::path wineOf(const std::string& tag) const {
        return ge::runnersDir(dir) / tag / "bin" / "wine";
    }
    [[nodiscard]] bool has(const std::string& tag) const {
        return fs::exists(wineOf(tag));
    }
    [[nodiscard]] fs::path& pick() {
        return preferences.values().wineRunner;
    }
    /// The row `id`; one without an id when the page has none.
    [[nodiscard]] ui::SettingsRow row(const std::string& id) const {
        const ui::SettingsCategory page = wine.page();
        const auto found = std::ranges::find(page.rows, id, &ui::SettingsRow::id);
        return found == page.rows.end() ? ui::SettingsRow{} : *found;
    }

    fs::path dir;
    config::Config config;
    settings::Integrations integrations;
    std::string said;
    bool failed{false};
    app::Preferences preferences;
    app::WineRunners runners;
    app::WineSettings wine;
    app::WineRunners::Clock::time_point now = app::WineRunners::Clock::now();
};

/// A runner openSU has, its files written at `made`: the Rosetta build, or a copy unpacked by hand.
void place(const fs::path& build, std::string_view made = "2026-12-25T12:00:00Z") {
    write(build / "bin" / "wine", "placed");
    const std::int64_t at = clock::parseIsoTime(made).value_or(0);
    expect(at != 0, "a date");
    fs::last_write_time(build / "bin" / "wine",
                        clock::fileTimeOf(std::chrono::sys_seconds{std::chrono::seconds{at}}));
}

void aCopyPlacedByHandIsTakenOver(const fs::path& root, const Releases& releases) {
    place(ge::runnersDir(root) / firstTag);
    place(ge::runnersDir(root) / "GE-Proton11-12-macos-14");
    write(ge::runnersDir(root) / firstTag / "lib/wine/aarch64-windows/kernel32.dll", "");
    Mac mac{root, releases.api(), current};
    mac.pick() = mac.wineOf(firstTag);
    mac.preferences.values().keepGeProtonCurrent = false;
    expect(mac.runners.line() == ge::Line::MacArm64, "the Mac is on the arm64 line");
    expect(mac.nextDay(), "a copy placed by hand is checked though updates were turned off");
    expect(mac.has(secondTag) && mac.pick() == mac.wineOf(secondTag),
           "the last published arm64 release is installed and games move to it");
    expect(mac.preferences.values().keepGeProtonCurrent, "and openSU keeps it current from now on");
    expect(mac.has(firstTag) && mac.has("GE-Proton11-12-macos-14"), "nothing else is taken away");
    expect(mac.said == "Installed Wine arm64 df571d4-829c048", "the player is told");
}

void aCopyThatIsTheNewestIsKept(const fs::path& root, const Releases& releases) {
    place(ge::runnersDir(root) / secondTag);
    Mac mac{root, releases.api(), current};
    mac.pick() = mac.wineOf(secondTag);
    mac.preferences.values().keepGeProtonCurrent = false;
    expect(mac.nextDay() && mac.pick() == mac.wineOf(secondTag) &&
               mac.preferences.values().keepGeProtonCurrent,
           "a hand-placed copy of the newest release is taken over as it is");
    std::ifstream wine{mac.wineOf(secondTag)};
    std::string text;
    std::getline(wine, text);
    expect(text == "placed", "without downloading it again");
    mac.preferences.values().keepGeProtonCurrent = false;
    expect(!mac.nextDay(), "updates turned off after that stay off");
}

void aCopyNewerThanTheListIsKept(const fs::path& root) {
    Releases releases{root / "made"};
    releases.addArm64(firstTag, "2026-12-25T12:29:16Z");
    const fs::path data = root / "data";
    const fs::path placed = ge::runnersDir(data) / "Wine-Apple-silicon";
    place(placed, "2026-12-25T18:40:00Z");
    write(placed / "lib/wine/aarch64-windows/kernel32.dll", "");
    Mac mac{data, releases.api(), current};
    mac.pick() = placed / "bin" / "wine";
    expect(mac.nextDay() && mac.pick() == placed / "bin" / "wine" && !mac.has(firstTag),
           "a list behind the copy placed by hand does not take games back to an older release");
    releases.addArm64(secondTag, "2026-12-25T19:02:44Z");
    expect(mac.nextDay() && mac.pick() == mac.wineOf(secondTag),
           "the next release listed takes it over");
}

void anArm64MacFollowsArm64(const fs::path& root) {
    Releases releases{root / "made"};
    releases.addArm64(firstTag, "2026-12-25T12:29:16Z");
    Mac mac{root / "data", releases.api(), current};
    expect(!mac.row("wine.arm64").id.empty() && mac.row("wine.arm64").kind == ui::RowKind::Action,
           "Settings offers the arm64 Wine");
    mac.wine.run("wine.arm64", 0);
    mac.settle();
    mac.runners.service(mac.now);
    expect(mac.has(firstTag) && mac.row("wine.arm64").id.empty(), "asked for, it is installed");
    expect(mac.pick().empty(), "and the player picks it");
    mac.pick() = mac.wineOf(firstTag);
    expect(mac.row("wine.keep").label == "Keep arm64 Wine up to date",
           "the update rows then speak of it");

    releases.addArm64(thirdTag, "2026-12-26T10:00:00Z");
    releases.addArm64(secondTag, "2026-12-25T19:02:44Z");
    expect(mac.nextDay() && mac.pick() == mac.wineOf(thirdTag),
           "the runner games use moves along with the releases, by when they were published");
    mac.pick() = mac.wineOf(firstTag);
    releases.addArm64("wine-arm64-0000003-fex-0000003", "2026-12-27T10:00:00Z");
    expect(mac.nextDay() && mac.pick() == mac.wineOf(firstTag) && mac.has(firstTag) &&
               mac.has(thirdTag),
           "an older one the player picked stays the pick, past the newest two");

    releases.addArm64("wine-arm64-0000004-fex-0000004", "2026-12-28T10:00:00Z", false);
    expect(mac.nextDay() && !mac.has("wine-arm64-0000004-fex-0000004") && mac.failed,
           "a tarball that is not the release's is not installed");
}

void aListBehindAnInstalledReleaseMovesNothing(const fs::path& root) {
    Releases releases{root / "made"};
    releases.addArm64(firstTag, "2026-12-25T12:29:16Z");
    const fs::path data = root / "data";
    std::string error;
    for (const auto& [tag, published] : {std::pair{firstTag, "2026-12-25T12:29:16Z"},
                                         std::pair{secondTag, "2026-12-25T19:02:44Z"}}) {
        place(ge::runnersDir(data) / tag);
        expect(ge::notePublished(ge::runnersDir(data) / tag, published, error), "noted");
    }
    Mac mac{data, releases.api(), current};
    mac.pick() = mac.wineOf(secondTag);
    expect(mac.nextDay() && mac.pick() == mac.wineOf(secondTag),
           "a list that does not have the newest release yet leaves games on it");
}

void aRosettaMacStaysOnRosetta(const fs::path& root, const Releases& releases) {
    place(ge::runnersDir(root) / "GE-Proton11-12-macos-14");
    Mac mac{root, releases.api(), current};
    expect(mac.runners.line() == ge::Line::Own && mac.nextDay() && !mac.has(secondTag) &&
               mac.pick().empty() && mac.has("GE-Proton11-12-macos-14"),
           "a Mac on the Rosetta build is not moved, nor given the arm64 one unasked");
}

void anOldMacIsTold(const fs::path& root, const Releases& releases) {
    Mac mac{root, releases.api(), old};
    const ui::SettingsRow row = mac.row("wine.arm64");
    expect(!row.id.empty() && row.kind == ui::RowKind::Info &&
               row.note == "The arm64 Wine needs macOS 26.4 or later, and this Mac has 15.6",
           "an older macOS is told what it needs instead of being offered it");
    expect(mac.runners.getArm64() == row.note && !mac.runners.busy(), "and downloads nothing");
}

} // namespace

int main() try {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "mac_wine"};
    Releases releases{scratch.path() / "made"};
    // Out of the order they were published in, as GitHub lists them.
    releases.addArm64("wine-arm64-53d7a28-fex-f6e7bb5", "2026-12-25T10:37:01Z");
    releases.addArm64(secondTag, "2026-12-25T19:02:44Z");
    releases.addArm64(firstTag, "2026-12-25T12:29:16Z");
    aCopyPlacedByHandIsTakenOver(scratch.path() / "by-hand", releases);
    aCopyThatIsTheNewestIsKept(scratch.path() / "newest", releases);
    aCopyNewerThanTheListIsKept(scratch.path() / "newer");
    anArm64MacFollowsArm64(scratch.path() / "arm64");
    aListBehindAnInstalledReleaseMovesNothing(scratch.path() / "behind");
    aRosettaMacStaysOnRosetta(scratch.path() / "rosetta", releases);
    anOldMacIsTold(scratch.path() / "old", releases);
    std::puts("mac_wine: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
