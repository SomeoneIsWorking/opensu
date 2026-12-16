#include <cerrno>
#include <cstring>
#include <functional>
#include <mutex>
#include <system_error>
#include <thread>
#include <unistd.h>
#include <utility>

#include "lucent/log.h"
#include "package_installer.hpp"
#include "versioned_install.hpp"

namespace opensu::update {
namespace {

namespace fs = std::filesystem;

/// The release's Linux package; only an x86-64 one is published.
constexpr std::string_view appImagePattern = "openSU-[0-9][^/]*-x86_64\\.AppImage";

/// Puts a downloaded package in place; empty when done, else why not.
using Put = std::function<std::string(const fs::path& package, const std::string& version)>;

/// An install that runs on a worker of its own and says once how it ended.
class WorkerInstaller final : public PackageInstaller {
  public:
    WorkerInstaller(std::string_view note, Put put) : note_{note}, put_{std::move(put)} {
    }
    ~WorkerInstaller() override {
        if (worker_.joinable()) {
            worker_.join();
        }
    }
    WorkerInstaller(const WorkerInstaller&) = delete;
    WorkerInstaller& operator=(const WorkerInstaller&) = delete;
    WorkerInstaller(WorkerInstaller&&) = delete;
    WorkerInstaller& operator=(WorkerInstaller&&) = delete;

    [[nodiscard]] std::string assetPattern() const override {
        return std::string{appImagePattern};
    }

    [[nodiscard]] std::string_view note() const override {
        return note_;
    }

    [[nodiscard]] std::string_view installing() const override {
        return "Installing";
    }

    [[nodiscard]] std::string install(const fs::path& package,
                                      const std::string& version) override {
        {
            const std::scoped_lock lock{mutex_};
            if (running_) {
                return "an install is already under way";
            }
            running_ = true;
        }
        if (worker_.joinable()) {
            worker_.join();
        }
        worker_ = std::thread{[this, package, version] {
            std::string refused = put_(package, version);
            const std::scoped_lock lock{mutex_};
            running_ = false;
            if (refused.empty()) {
                installed_ = true;
            } else {
                failure_ = std::move(refused);
            }
        }};
        return {};
    }

    [[nodiscard]] std::optional<std::string> takeFailure() override {
        const std::scoped_lock lock{mutex_};
        return std::exchange(failure_, std::nullopt);
    }

    [[nodiscard]] bool takeInstalled() override {
        const std::scoped_lock lock{mutex_};
        return std::exchange(installed_, false);
    }

  private:
    std::string_view note_;
    Put put_;
    std::mutex mutex_;
    bool running_{false};
    bool installed_{false};
    std::optional<std::string> failure_;
    std::thread worker_;
};

/// The downloaded AppImage renamed over the one this openSU runs from, `file`.
std::string replaceAppImage(const fs::path& file, const fs::path& package) {
    const fs::path fresh = file.parent_path() / ("." + file.filename().string() + ".new");
    std::error_code ec;
    fs::copy_file(package, fresh, fs::copy_options::overwrite_existing, ec);
    if (!ec) {
        fs::permissions(fresh,
                        fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec |
                            fs::perms::others_read | fs::perms::others_exec,
                        ec);
    }
    if (!ec) {
        fs::rename(fresh, file, ec);
    }
    if (ec) {
        std::error_code ignored;
        fs::remove(fresh, ignored);
        return "cannot replace " + file.string() + ": " + ec.message();
    }
    lucent::info("update", "{} replaced by {}", file.string(), package.filename().string());
    return {};
}

} // namespace

std::unique_ptr<PackageInstaller> systemPackageInstaller(const fs::path& executable,
                                                         const fs::path& program) {
#if defined(__x86_64__)
    if (!program.empty() && program != executable) {
        return std::make_unique<WorkerInstaller>(
            "Replaces this AppImage; takes effect when it next starts",
            [program](const fs::path& package, const std::string& /*version*/) {
                return replaceAppImage(program, package);
            });
    }
    if (std::optional<VersionedInstall> install = VersionedInstall::of(executable)) {
        return std::make_unique<WorkerInstaller>(
            "Takes effect when " OPENSU_DISPLAY_NAME " next starts; this version is kept",
            [install = std::move(*install)](const fs::path& package, const std::string& version) {
                return install.stage(package, version);
            });
    }
#endif
    static_cast<void>(executable);
    static_cast<void>(program);
    return nullptr;
}

void startStagedInstall(const fs::path& executable, char** argv) {
    const std::optional<VersionedInstall> install = VersionedInstall::of(executable);
    if (!install) {
        return;
    }
    const std::optional<fs::path> promoted = install->promote();
    if (!promoted) {
        return;
    }
    ::execv(promoted->c_str(), argv);
    lucent::warn("update", "cannot start {}: {}; running this version", promoted->string(),
                 std::strerror(errno));
}

} // namespace opensu::update
