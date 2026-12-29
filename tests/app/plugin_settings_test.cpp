// The Plugins page against a stand-in repository: a plugin is offered, comes with Add, is asked
// about before it runs, is updated and removed, and one that is not what was published does not
// arrive.
#include "plugin_settings.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "gpu2d/ui/screen.hpp"
#include "plugin/plugin_catalogue.hpp"
#include "preferences.hpp"
#include "support/fake_interface_text.hpp"
#include "support/feed_signer.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "support/theme_repository.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using nlohmann::json;
using test::expect;
using Repository = test::ThemeRepository;

config::Config configIn(const fs::path& root) {
    config::Config config;
    config.home = root;
    config.dataDir = root / "data";
    config.assetsDir = root / "assets";
    return config;
}

struct Rig {
    Rig(const fs::path& root, const std::string& repository, const net::FeedKey& key)
        : config{configIn(root)}, preferences{settings::Store{root / "settings.json"},
                                              [](const std::string&) {
                                              }},
          downloads{{.folder = config.dataDir / "plugins",
                     .index = root / "plugins.json",
                     .repository = repository,
                     .kind = plugin::pluginKind(),
                     .check = plugin::readied,
                     .key = key}},
          plugins{config, preferences, true,
                  app::PluginService::Hooks{[this](const std::string& text, bool) {
                                                said.push_back(text);
                                            },
                                            [] {
                                            },
                                            [] {
                                            }}},
          page{plugins,
               downloads,
               screens.navigator,
               sounds,
               config.home,
               {.account = {}, .say = [this](const std::string& text, bool error) {
                    said.push_back(error ? "error: " + text : text);
                }}} {
    }

    /// Frames with the page shown until `holds`; refused after ten seconds.
    void until(const std::function<bool()>& holds, const char* what) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds{10};
        page.service(true);
        while (!holds()) {
            expect(std::chrono::steady_clock::now() < end, what);
            std::this_thread::sleep_for(std::chrono::milliseconds{2});
            page.service(true);
        }
    }
    void untilRow(const std::string& id) {
        until(
            [this, &id] {
                return has(id);
            },
            (id + " is there").c_str());
    }
    void untilSaid(const std::string& text) {
        until(
            [this, &text] {
                return !said.empty() && said.back() == text;
            },
            ("it says: " + text).c_str());
    }
    [[nodiscard]] bool has(const std::string& id) const {
        const ui::SettingsCategory shown = page.page();
        return std::ranges::find(shown.rows, id, &ui::SettingsRow::id) != shown.rows.end();
    }
    [[nodiscard]] bool on(const std::string& id) const {
        const ui::SettingsCategory shown = page.page();
        const auto row = std::ranges::find(shown.rows, id, &ui::SettingsRow::id);
        return row != shown.rows.end() && row->on;
    }
    /// Closes the page and opens it again.
    void openAgain() {
        page.service(false);
        page.service(true);
    }

    config::Config config;
    app::Preferences preferences;
    std::vector<std::string> said;
    test::InterfaceRig screens;
    audio::SdlSoundPlayer sounds;
    catalogue::Downloads downloads;
    app::PluginService plugins;
    app::PluginSettings page;
};

Repository::Files filesOf(const std::string& version) {
    return {{"plugin.json", R"({"id": "probe", "name": "Probe", "version": ")" + version +
                                R"(", "api": 1, "permissions": {}})"},
            {"main.lua", "opensu.register_playtime_source{claims = {source = 'rom', "
                         "systems = {'switch'}}, read = function() return {} end}"}};
}

/// Publishes `files` as the plugin for this system.
void publish(Repository& repository, const test::FeedSigner& signer, int revision,
             const Repository::Files& files, const std::string& version) {
    const std::string system = plugin::systemNames().front();
    json entry = Repository::entryOf("probe", files, "Probe");
    entry["builds"] = {{system, entry["files"]}};
    entry.erase("files");
    entry["version"] = version;
    json other = entry;
    other["id"] = "elsewhere";
    other["builds"] = {{"some-other-system", entry["builds"][system]}};
    const std::string index = json{{"revision", revision}, {"plugins", {entry, other}}}.dump();
    repository.publish(index, signer.sign(index));
    repository.serve("probe/" + system, files, "plugins");
}

void aPluginIsAddedUpdatedAndRemoved(const fs::path& root) {
    Repository repository;
    const test::FeedSigner signer;
    publish(repository, signer, 1, filesOf("1.0"), "1.0");
    Rig rig{root, repository.base(), signer.key()};
    rig.page.service(false);
    expect(!rig.has("plugins.probe.get"), "nothing is read before the page opens");
    rig.untilRow("plugins.probe.get");
    expect(!rig.has("plugins.elsewhere.get"), "one with no files for this system is not offered");

    rig.page.run("plugins.probe.get", 0);
    rig.until(
        [&rig] {
            return rig.screens.navigator.top() != nullptr;
        },
        "it asks once the plugin is here");
    const auto* question = dynamic_cast<const gpu2d::ui::Dialog*>(rig.screens.navigator.top());
    expect(question != nullptr && question->title() == "Turn on Probe?" &&
               !rig.on("plugins.probe") && !rig.has("plugins.probe.get"),
           "and it stays off until the player says so");
    rig.screens.navigator.clear();
    rig.plugins.setEnabled("probe", true);
    expect(rig.on("plugins.probe") && rig.has("plugins.probe.remove"), "then it is on");

    publish(repository, signer, 2, filesOf("2.0"), "2.0");
    rig.openAgain();
    rig.untilRow("plugins.probe.get");
    rig.page.run("plugins.probe.get", 0);
    rig.untilSaid("Probe is up to date");
    expect(rig.on("plugins.probe") && !rig.has("plugins.probe.get") &&
               rig.plugins.plugins().front().manifest.version == "2.0",
           "the new one runs in its place");

    rig.page.run("plugins.probe.remove", 0);
    expect(rig.screens.navigator.top() != nullptr, "removing asks first");
    rig.screens.frame();
    rig.screens.navigator.act(gpu2d::ui::Action::Accept);
    rig.untilSaid("Probe removed");
    expect(rig.plugins.plugins().empty() && rig.has("plugins.probe.get"),
           "it is gone, and can be added again");
}

void whatWasNotPublishedDoesNotArrive(const fs::path& root) {
    Repository repository;
    const test::FeedSigner signer;
    publish(repository, signer, 1, filesOf("1.0"), "1.0");
    repository.serve("probe/" + plugin::systemNames().front(), {{"main.lua", "return 3"}},
                     "plugins");
    Rig rig{root, repository.base(), signer.key()};
    rig.untilRow("plugins.probe.get");
    rig.page.run("plugins.probe.get", 0);
    rig.untilSaid("error: Probe: main.lua is not the file that was published");
    expect(rig.plugins.plugins().empty(), "nothing of it is here");
}

} // namespace

int main() try {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "plugin_settings"};
    aPluginIsAddedUpdatedAndRemoved(scratch.path() / "flow");
    whatWasNotPublishedDoesNotArrive(scratch.path() / "changed");
    std::printf("plugin settings: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
