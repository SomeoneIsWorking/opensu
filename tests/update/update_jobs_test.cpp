// The OS image and Flatpak jobs: the image's update state read into what runs, what is newer and
// what is staged, a check and a staging through a stand-in transport, and `flatpak remote-ls`'s
// listing read into the refs with newer builds.
#include <chrono>
#include <cstdio>
#include <optional>
#include <string>
#include <thread>

#include "flatpak_updates.hpp"
#include "os_image.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using test::expect;
using OsStep = update::OsImage::Step;

/// The state file as opensu-os writes it around `bootc status --format=json`.
std::string stateJson(const std::string& state, const std::string& at, bool cached, bool staged) {
    const std::string booted = R"({"image":{"image":{"image":"ghcr.io/x/opensu-os:latest"},)"
                               R"("version":"44.20261215.0","imageDigest":"sha256:aaa111"}})";
    const std::string cache =
        cached ? R"(,"cachedUpdate":{"version":"44.20261216.0","imageDigest":"sha256:bbb222"})"
               : "";
    const std::string stagedEntry =
        staged ? R"({"image":{"version":"44.20261216.0","imageDigest":"sha256:bbb222"}})" : "null";
    return R"({"state":")" + state + R"(","error":null,"at":")" + at +
           R"(","status":{"status":{"booted":)" + booted.substr(0, booted.size() - 1) + cache +
           R"(},"staged":)" + stagedEntry + "}}}";
}

class StandIn final : public update::OsImageTransport {
  public:
    [[nodiscard]] std::string check() override {
        ++checks;
        written = stateJson("idle", "t1", true, false);
        return {};
    }
    [[nodiscard]] std::string stage() override {
        written = stateJson("applying", "t2", true, false);
        stages = true;
        return {};
    }
    [[nodiscard]] std::optional<std::string> state() override {
        if (stages) {
            stages = false;
            std::string now = written.value_or(std::string{});
            written = stateJson("idle", "t3", false, true);
            return now;
        }
        return written;
    }

    std::optional<std::string> written;
    int checks{0};
    bool stages{false};
};

update::OsImage::Status settle(update::OsImage& image, OsStep until) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds{20};
    while (std::chrono::steady_clock::now() < end) {
        static_cast<void>(image.service());
        if (image.status().step == until) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    return image.status();
}

void parsesTheState() {
    const update::OsImage::Status idle =
        update::OsImage::parse(stateJson("idle", "t", true, false));
    expect(idle.step == OsStep::Available && idle.booted.version == "44.20261215.0" &&
               idle.available && idle.available->digest == "sha256:bbb222" && !idle.staged,
           "a cached update is a newer image");
    const update::OsImage::Status staged =
        update::OsImage::parse(stateJson("idle", "t", false, true));
    expect(staged.step == OsStep::Staged && staged.staged &&
               staged.staged->version == "44.20261216.0",
           "a staged image waits for the next boot");
    expect(update::OsImage::parse(stateJson("idle", "t", false, false)).step == OsStep::Current,
           "no cached update, the running image is the newest");
    expect(update::OsImage::parse(stateJson("applying", "t", true, false)).step == OsStep::Staging,
           "applying is staging");
    const update::OsImage::Status failed = update::OsImage::parse(
        R"({"state":"failed","error":"error: pulling: 404","at":"t","status":null})");
    expect(failed.step == OsStep::Failed && failed.error == "error: pulling: 404",
           "a failure says the updater's last lines");
    expect(update::OsImage::parse("not json").step == OsStep::Failed, "garbage is a failure");
}

void checksAndStages() {
    StandIn standIn;
    update::OsImage image{standIn};
    image.read();
    expect(settle(image, OsStep::Available).step == OsStep::Available && standIn.checks == 1,
           "with no state since boot, reading runs the check");
    image.update();
    const update::OsImage::Status staged = settle(image, OsStep::Staged);
    expect(staged.step == OsStep::Staged && staged.staged &&
               staged.staged->digest == "sha256:bbb222",
           "Update stages the image and waits for the staging's end");
}

void parsesFlatpaks() {
    const std::vector<update::FlatpakUpdates::App> apps = update::FlatpakUpdates::parse(
        "org.kde.haruna\tHaruna\tstable\t1.9.1\n"
        "org.localsend.localsend_app\tLocalSend\tstable\t1.19.1\n"
        "org.freedesktop.Platform.GL.default\t\t25.08\t\n"
        "org.freedesktop.Platform.VulkanLayer.gamescope\tgamescope\t26.08\t3.17.1\n\n");
    expect(apps.size() == 4 && apps[0].id == "org.kde.haruna" && apps[0].name == "Haruna" &&
               apps[0].branch == "stable" && apps[1].version == "1.19.1",
           "each line is a ref with a newer build");
    expect(apps[2].name == "org.freedesktop.Platform.GL.default" && apps[2].version.empty() &&
               apps[2].branch == "25.08",
           "a ref with no name is named by its id");
    expect(apps[3].branch == "26.08" && apps[3].version == "3.17.1",
           "an extension's branch tells one runtime's copy from another's");
}

} // namespace

int main() try {
    parsesTheState();
    checksAndStages();
    parsesFlatpaks();
    std::puts("update_jobs: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
