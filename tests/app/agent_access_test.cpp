// The agent switch: kept, read by the control channel's thread, and the remote logins stopped and
// given back through the root helper once it is in place.
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#include "agent_access.hpp"
#include "support/test_main.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

class FakeHelper final : public host::RootHelper {
  public:
    bool installed() const override {
        return isInstalled;
    }
    bool runs() const override {
        return isInstalled;
    }
    std::string version() const override {
        return "test";
    }
    std::string installBlocker() const override {
        return {};
    }
    host::RootStep stage() override {
        return {};
    }
    host::InstallResult install() override {
        isInstalled = true;
        return {};
    }
    std::string ringLights(std::uint32_t /*rgb*/) override {
        return {};
    }
    std::string power(const std::string& /*profile*/, int /*watts*/,
                      std::optional<int> /*most*/) override {
        return {};
    }
    std::string rainbow(int /*level*/) override {
        return {};
    }
    std::string remoteLogins(bool allowed) override {
        logins.push_back(allowed);
        return answer;
    }
    std::string wifiScans(bool /*allowed*/) override {
        return {};
    }

    bool isInstalled{true};
    std::string answer;
    std::vector<bool> logins;
};

struct Rig {
    explicit Rig(const char* name)
        : root{fs::path{OPENSU_TEST_SCRATCH} / "agent_access" / name},
          preferences{(fs::remove_all(root), fs::create_directories(root),
                       settings::Store{root / "settings.json"}),
                      [](const std::string&) {
                      }} {
    }

    app::AgentAccess access() {
        return app::AgentAccess{preferences,
                                &helper,
                                {.refused =
                                     [this](const std::string& why) {
                                         refusals.push_back(why);
                                     },
                                 .installHelper =
                                     [this] {
                                         ++installs;
                                     }}};
    }

    /// Runs frames until the helper was asked `count` times and answered.
    void settle(app::AgentAccess& access, std::size_t count) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds{5};
        while (!access.idle() && std::chrono::steady_clock::now() < end) {
            access.service();
            std::this_thread::sleep_for(std::chrono::milliseconds{1});
        }
        expect(access.idle() && helper.logins.size() == count, "the helper is asked as often");
    }

    fs::path root;
    app::Preferences preferences;
    FakeHelper helper;
    std::vector<std::string> refusals;
    int installs{0};
};

void offStopsTheLoginsAndOnGivesThemBack() {
    Rig rig{"switch"};
    app::AgentAccess access = rig.access();
    expect(access.allowed() && access.rows().size() == 1, "agents are allowed until told");
    rig.settle(access, 0);
    access.run("agents.access");
    expect(!access.allowed(), "off at once");
    rig.settle(access, 1);
    expect(!rig.helper.logins.back(), "the logins stop");
    expect(!settings::Store{rig.root / "settings.json"}.load().agentAccess, "and it is kept");
    access.run("agents.access");
    rig.settle(access, 2);
    expect(access.allowed() && rig.helper.logins.back(), "on gives them back");
}

void savedOffHoldsAtStart() {
    Rig rig{"start"};
    rig.preferences.values().agentAccess = false;
    app::AgentAccess access = rig.access();
    expect(!access.allowed(), "a start keeps agents out");
    rig.settle(access, 1);
    expect(!rig.helper.logins.back(), "and stops the logins again");
}

void withoutTheHelperTheRowOffersIt() {
    Rig rig{"helper"};
    rig.helper.isInstalled = false;
    app::AgentAccess access = rig.access();
    access.run("agents.access");
    rig.settle(access, 0);
    expect(!access.allowed() && access.rows().size() == 2 &&
               access.rows().back().id == "agents.stopLogins",
           "the channel is closed, and the logins' row says what is left");
    access.run("agents.stopLogins");
    expect(rig.installs == 1, "it installs the helper");
    rig.helper.isInstalled = true;
    access.applySaved();
    rig.settle(access, 1);
    expect(!rig.helper.logins.back() && access.rows().size() == 1, "which then stops them");
}

void aSettingsRequestCountsAndARefusalIsTold() {
    Rig rig{"request"};
    app::AgentAccess access = rig.access();
    rig.helper.answer = "sshd would not stop";
    rig.preferences.values().agentAccess = false;
    access.service();
    expect(!access.allowed(), "a changed setting is followed");
    rig.settle(access, 1);
    expect(rig.refusals.size() == 1, "and the helper's refusal reaches the player");
}

} // namespace

int main() try {
    offStopsTheLoginsAndOnGivesThemBack();
    savedOffHoldsAtStart();
    withoutTheHelperTheRowOffersIt();
    aSettingsRequestCountsAndARefusalIsTold();
    std::printf("agent access: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
