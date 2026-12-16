// openSU's own update against a loopback release host: versions in release order, a newer release
// found and its package downloaded, verified and handed to the installer only on Update, the same
// package handed again after a refusal, a wrong digest refused, an install that ends kept for the
// next start with no check after it, and the running release current.
#include "self_update.hpp"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "release_version.hpp"
#include "support/release_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using test::expect;
using Step = update::SelfUpdate::Step;

class FakeInstaller final : public update::PackageInstaller {
  public:
    [[nodiscard]] std::string assetPattern() const override {
        return "openSU-[0-9][^/]*-android\\.apk";
    }
    [[nodiscard]] std::string_view note() const override {
        return "The system asks first";
    }
    [[nodiscard]] std::string_view installing() const override {
        return "Confirm";
    }
    [[nodiscard]] std::string install(const std::filesystem::path& package,
                                      const std::string& version) override {
        std::ifstream in{package, std::ios::binary};
        handed.emplace_back(std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{});
        versions.push_back(version);
        return refusal;
    }
    [[nodiscard]] std::optional<std::string> takeFailure() override {
        return std::exchange(failure, std::nullopt);
    }
    [[nodiscard]] bool takeInstalled() override {
        return std::exchange(installed, false);
    }

    std::vector<std::string> handed;
    std::vector<std::string> versions;
    std::string refusal;
    std::optional<std::string> failure;
    bool installed{false};
};

/// Services `self` until neither a check nor a download runs.
update::SelfUpdate::Status settle(update::SelfUpdate& self) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{10};
    while (std::chrono::steady_clock::now() < until) {
        static_cast<void>(self.service());
        const update::SelfUpdate::Status status = self.status();
        if (status.step != Step::Checking && status.step != Step::Downloading) {
            return status;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{5});
    }
    expect(false, "the worker ends within 10 s");
    return self.status();
}

void checkOrder() {
    const auto version = [](std::string_view text) {
        const std::optional<update::ReleaseVersion> parsed = update::releaseVersionOf(text);
        expect(parsed.has_value(), "each spelling of a build or tag is a version");
        return *parsed;
    };
    expect(version("v0.7.3") > version("0.7.2-766-gdf9a74fe-dirty"), "a tag after a build's");
    expect(version("0.7.2-12-gabc") > version("v0.7.2"), "commits after a tag come after it");
    expect(version("0.7.2-dirty") == version("v0.7.2"), "a dirty tag is the tag");
    expect(version("1.0.0") > version("0.99.99-999-gabc"), "major before minor");
    expect(!update::releaseVersionOf("latest") && !update::releaseVersionOf("0.7") &&
               !update::releaseVersionOf("0.7.2x"),
           "other spellings are no version");
}

} // namespace

int main() try {
    checkOrder();

    test::ReleaseServer server;
    const std::string apk = "an APK's bytes";
    server.publish("opensu", "v0.7.3", 41, "openSU-0.7.3-android.apk", apk);
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "self_update"};
    FakeInstaller installer;
    update::SelfUpdate self{installer, "0.7.2-15-gabc1234", scratch.path() / "cache",
                            server.base() + "/api/opensu"};

    expect(self.status().step == Step::Unchecked && !self.status().updatable, "nothing checked");
    self.check();
    update::SelfUpdate::Status found = settle(self);
    expect(found.step == Step::Available && found.newest == "v0.7.3" && found.updatable,
           "a newer release is available");
    expect(installer.handed.empty(), "nothing is installed before Update");

    installer.refusal = "Allow openSU to install apps, then press Update again";
    self.update();
    const update::SelfUpdate::Status refused = settle(self);
    expect(installer.handed.size() == 1 && installer.handed.front() == apk,
           "the downloaded package is the release's");
    expect(refused.step == Step::Failed && refused.error == installer.refusal && refused.updatable,
           "a refusal is shown and Update stays");

    installer.refusal.clear();
    server.publish("opensu", "v0.7.3", 41, "openSU-0.7.3-android.apk", "other bytes");
    self.update();
    static_cast<void>(self.service());
    expect(installer.handed.size() == 2 && installer.handed.back() == apk &&
               self.status().step == Step::Installing && installer.versions.back() == "v0.7.3",
           "Update again hands the same package and its version without downloading it again");

    installer.failure = "the update was cancelled";
    static_cast<void>(self.service());
    expect(self.status().step == Step::Failed && self.status().error == "the update was cancelled",
           "the system's answer is shown");

    server.publish("opensu", "v0.7.4", 42, "openSU-0.7.4-android.apk", apk, std::string(64, '0'));
    self.check();
    expect(settle(self).step == Step::Available, "the next release is found");
    self.update();
    const update::SelfUpdate::Status wrong = settle(self);
    expect(wrong.step == Step::Failed && wrong.error.find("SHA-256") != std::string::npos &&
               installer.handed.size() == 2,
           "a package whose digest is not the release's is never handed over");

    FakeInstaller finishing;
    update::SelfUpdate staged{finishing, "0.7.2", scratch.path() / "cache-staged",
                              server.base() + "/api/opensu"};
    server.publish("opensu", "v0.7.5", 43, "openSU-0.7.5-android.apk", apk);
    staged.check();
    expect(settle(staged).step == Step::Available, "a newer release to install");
    staged.update();
    expect(settle(staged).step == Step::Installing, "the installer has it");
    finishing.installed = true;
    static_cast<void>(staged.service());
    expect(staged.status().step == Step::Installed && staged.status().newest == "v0.7.5" &&
               !staged.status().updatable,
           "a finished install waits for the next start");
    staged.check();
    expect(staged.status().step == Step::Installed, "no check undoes an install");

    FakeInstaller unused;
    update::SelfUpdate current{unused, "0.7.5", scratch.path() / "cache-current",
                               server.base() + "/api/opensu"};
    current.check();
    const update::SelfUpdate::Status same = settle(current);
    expect(same.step == Step::Current && !same.updatable, "the running release is current");

    std::puts("self_update: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
