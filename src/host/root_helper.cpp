#include "root_helper.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <utility>
#include <vector>

#include "secrets/crypto.hpp"
#include "secrets/secret.hpp"
#include "session_scripts.hpp"

namespace opensu::host {
namespace {

constexpr const char* installerName = "install-root-helper.sh";
constexpr const char* stagedHelperName = "opensu-root-helper";

class SudoRootHelper final : public RootHelper {
  public:
    SudoRootHelper(Runner run, RootHelperPaths paths)
        : run_{std::move(run)}, paths_{std::move(paths)} {
    }

    bool installed() const override {
        return isThisOne(paths_.helper) || isThisOne(paths_.imageHelper);
    }
    bool runs() const override {
        std::error_code error;
        return std::filesystem::is_regular_file(inPlace(), error);
    }
    std::string version() const override {
        return secrets::hexText(secrets::crypto::sha256(rootHelperScript));
    }
    std::string installBlocker() const override {
        return rootStepBlocker(rootHelperInstallPlan(paths_));
    }
    RootStep stage() override {
        return stageRootStep(rootHelperInstallPlan(paths_));
    }
    InstallResult install() override {
        return runRootStep(run_, rootHelperInstallPlan(paths_), [this] {
            return installed();
        });
    }
    std::string ringLights(std::uint32_t rgb) override {
        std::array<char, 7> hex{};
        std::snprintf(hex.data(), hex.size(), "%06x", rgb & 0xFFFFFFU);
        return helper({"ring-lights", hex.data()}, "set the stick lights");
    }
    std::string rainbow(int level) override {
        return helper({"ring-lights", "rainbow", std::to_string(std::clamp(level, 1, 3))},
                      "set the stick lights");
    }
    std::string power(const std::string& profile, int watts, std::optional<int> most) override {
        std::vector<std::string> args{"power", profile, std::to_string(watts)};
        if (most) {
            args.push_back(std::to_string(*most));
        }
        return helper(std::move(args), "set the power limits");
    }
    std::string remoteLogins(bool allowed) override {
        return helper({"remote-logins", allowed ? "on" : "off"},
                      allowed ? "allow remote logins" : "stop remote logins");
    }
    std::string wifiScans(bool allowed) override {
        return helper({"wifi-scans", allowed ? "on" : "off"},
                      allowed ? "allow Wi-Fi scans" : "hold Wi-Fi scans");
    }

  private:
    static bool isThisOne(const std::filesystem::path& file) {
        std::ifstream in{file, std::ios::binary};
        const std::string bytes{std::istreambuf_iterator<char>{in}, {}};
        return bytes == rootHelperScript;
    }
    /// This openSU's helper, else the installed one of any version, else the image's.
    std::filesystem::path inPlace() const {
        if (isThisOne(paths_.helper)) {
            return paths_.helper;
        }
        std::error_code error;
        const bool images =
            isThisOne(paths_.imageHelper) || (!std::filesystem::exists(paths_.helper, error) &&
                                              std::filesystem::exists(paths_.imageHelper, error));
        return images ? paths_.imageHelper : paths_.helper;
    }

    std::string helper(std::vector<std::string> args, const std::string& what) {
        args.insert(args.begin(), {"-n", inPlace().string()});
        return refusalOf("sudo", run_("sudo", args), what);
    }

    Runner run_;
    RootHelperPaths paths_;
};

class ReadOnlyRootHelper final : public RootHelper {
  public:
    ReadOnlyRootHelper(std::unique_ptr<RootHelper> inner, std::string reason, bool standInStep)
        : inner_{std::move(inner)}, reason_{std::move(reason)}, standInStep_{standInStep} {
    }

    bool installed() const override {
        return inner_->installed();
    }
    bool runs() const override {
        return inner_->runs();
    }
    std::string version() const override {
        return inner_->version();
    }
    std::string installBlocker() const override {
        return inner_->installBlocker();
    }
    RootStep stage() override {
        return inner_->stage();
    }
    InstallResult install() override {
        if (standInStep_) {
            return inner_->install();
        }
        return {InstallResult::Kind::Failed, reason_};
    }
    std::string ringLights(std::uint32_t /*rgb*/) override {
        return reason_;
    }
    std::string power(const std::string& /*profile*/, int /*watts*/,
                      std::optional<int> /*most*/) override {
        return reason_;
    }
    std::string rainbow(int /*level*/) override {
        return reason_;
    }
    std::string remoteLogins(bool /*allowed*/) override {
        return reason_;
    }
    std::string wifiScans(bool /*allowed*/) override {
        return reason_;
    }

  private:
    std::unique_ptr<RootHelper> inner_;
    std::string reason_;
    bool standInStep_;
};

} // namespace

RootStepPlan rootHelperInstallPlan(const RootHelperPaths& paths) {
    return RootStepPlan{.tag = "root-helper",
                        .what = OPENSU_DISPLAY_NAME "'s root helper",
                        .stage = paths.stage,
                        .pkexec = paths.pkexec,
                        .files = {{installerName, std::string{installRootHelperScript}},
                                  {stagedHelperName, std::string{rootHelperScript}}},
                        .installer = installerName,
                        .standIn = paths.rootStepStandIn};
}

std::unique_ptr<RootHelper> makeSudoRootHelper(Runner run, RootHelperPaths paths) {
    return std::make_unique<SudoRootHelper>(std::move(run), std::move(paths));
}

std::unique_ptr<RootHelper> makeReadOnlyRootHelper(std::unique_ptr<RootHelper> inner,
                                                   std::string reason, bool standInStep) {
    return std::make_unique<ReadOnlyRootHelper>(std::move(inner), std::move(reason), standInStep);
}

} // namespace opensu::host
