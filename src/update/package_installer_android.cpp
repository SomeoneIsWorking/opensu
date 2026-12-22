#include "activity_call.hpp"
#include "lucent/log.h"
#include "package_installer.hpp"

namespace opensu::update {
namespace {

using android::ActivityCall;

/// `ShellActivity.installUpdate`: the archive checked against the installed app, then a
/// PackageInstaller session the player confirms.
class AndroidPackageInstaller final : public PackageInstaller {
  public:
    [[nodiscard]] std::string assetPattern() const override {
        return "openSU-[0-9][^/]*-android\\.apk";
    }

    [[nodiscard]] std::string_view note() const override {
        return "The system asks before it replaces this build";
    }

    [[nodiscard]] std::string_view installing() const override {
        return "Confirm on the system's screen";
    }

    [[nodiscard]] std::string install(const std::filesystem::path& package,
                                      const std::string& /*version*/) override {
        const ActivityCall call;
        if (!call.ready()) {
            return "the Activity cannot be reached";
        }
        jstring path = call.env()->NewStringUTF(package.string().c_str());
        auto* answer = static_cast<jstring>(call.env()->CallObjectMethod(
            call.activity(), call.method("installUpdate", "(Ljava/lang/String;)Ljava/lang/String;"),
            path));
        if (std::string thrown = call.takeException(); !thrown.empty()) {
            return thrown;
        }
        return answer != nullptr ? call.string(answer) : std::string{};
    }

    [[nodiscard]] std::optional<std::string> takeFailure() override {
        const ActivityCall call;
        if (!call.ready()) {
            return std::nullopt;
        }
        auto* answer = static_cast<jstring>(call.env()->CallObjectMethod(
            call.activity(), call.method("takeUpdateFailure", "()Ljava/lang/String;")));
        if (!call.takeException().empty() || answer == nullptr) {
            return std::nullopt;
        }
        return call.string(answer);
    }

    /// Android replaces and restarts the app itself; this build never sees the end.
    [[nodiscard]] bool takeInstalled() override {
        return false;
    }
};

} // namespace

std::unique_ptr<PackageInstaller>
systemPackageInstaller(const std::filesystem::path& /*executable*/,
                       const std::filesystem::path& /*program*/) {
    const ActivityCall call;
    if (!call.ready()) {
        return nullptr;
    }
    const bool offered =
        call.env()->CallBooleanMethod(call.activity(), call.method("updatesItself", "()Z")) != 0;
    if (const std::string thrown = call.takeException(); !thrown.empty()) {
        lucent::warn("update", "whether this build updates itself cannot be read: {}", thrown);
        return nullptr;
    }
    return offered ? std::make_unique<AndroidPackageInstaller>() : nullptr;
}

void startStagedInstall(const std::filesystem::path& /*executable*/, char** /*argv*/) {
}

} // namespace opensu::update
