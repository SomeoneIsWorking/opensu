#include "self_update.hpp"

#include <system_error>
#include <utility>

#include "lucent/log.h"
#include "release_version.hpp"

namespace opensu::update {
namespace {

namespace fs = std::filesystem;
using library::roms::ReleaseAsset;

} // namespace

SelfUpdate::SelfUpdate(PackageInstaller& installer, std::string running, const fs::path& cacheDir,
                       const std::string& api)
    : installer_{installer}, running_{std::move(running)}, dir_{cacheDir / "update"},
      source_{.api = api.empty() ? std::string{releaseApi} : api,
              .asset = installer.assetPattern(),
              .downloads = api.empty() ? std::string{releaseDownloads} : net::originOf(api)},
      release_{web_, cacheDir} {
}

SelfUpdate::~SelfUpdate() {
    worker_.request_stop();
}

bool SelfUpdate::busy() const {
    const std::scoped_lock lock{mutex_};
    return status_.step == Step::Checking || status_.step == Step::Downloading ||
           status_.step == Step::Installing || status_.step == Step::Installed;
}

void SelfUpdate::set(Status status) {
    const std::scoped_lock lock{mutex_};
    status_ = std::move(status);
    changed_ = true;
}

void SelfUpdate::check() {
    if (busy()) {
        return;
    }
    set(Status{
        .step = Step::Checking, .newest = {}, .fraction = 0.0, .error = {}, .updatable = false});
    if (worker_.joinable()) {
        worker_.join();
    }
    worker_ = std::jthread{[this](const std::stop_token& stop) {
        runCheck(stop);
    }};
}

void SelfUpdate::runCheck(const std::stop_token& stop) {
    const net::Result<ReleaseAsset> latest = release_.latestByTag(stop, source_);
    if (latest.stopped()) {
        return;
    }
    if (!latest) {
        lucent::warn("update", "the release cannot be read: {}", latest.error());
        set(Status{.step = Step::Failed,
                   .newest = {},
                   .fraction = 0.0,
                   .error = latest.error(),
                   .updatable = false});
        return;
    }
    const std::optional<ReleaseVersion> newest = releaseVersionOf(latest->version);
    const std::optional<ReleaseVersion> running = releaseVersionOf(running_);
    if (!newest || !running) {
        const std::string error =
            "the versions " + running_ + " and " + latest->version + " cannot be compared";
        lucent::warn("update", "{}", error);
        set(Status{.step = Step::Failed, .newest = latest->version, .error = error});
        return;
    }
    const bool newer = *newest > *running;
    lucent::info("update", "the newest release is {}; this build is {}", latest->version, running_);
    const std::scoped_lock lock{mutex_};
    if (!asset_ || asset_->assetId != latest->assetId) {
        package_.reset();
    }
    asset_ = newer ? std::optional{*latest} : std::nullopt;
    status_ = Status{.step = newer ? Step::Available : Step::Current,
                     .newest = latest->version,
                     .fraction = 0.0,
                     .error = {},
                     .updatable = newer};
    changed_ = true;
}

void SelfUpdate::update() {
    std::optional<ReleaseAsset> asset;
    {
        const std::scoped_lock lock{mutex_};
        if (!status_.updatable || status_.step == Step::Checking ||
            status_.step == Step::Downloading) {
            return;
        }
        if (package_) {
            handOver_ = true;
            return;
        }
        asset = asset_;
    }
    if (!asset) {
        return;
    }
    if (asset->sha256.empty()) {
        set(Status{.step = Step::Failed,
                   .newest = asset->version,
                   .error = "the release publishes no SHA-256 for " + asset->name});
        return;
    }
    set(Status{.step = Step::Downloading,
               .newest = asset->version,
               .fraction = 0.0,
               .error = {},
               .updatable = true});
    if (worker_.joinable()) {
        worker_.join();
    }
    worker_ = std::jthread{[this, asset = std::move(*asset)](const std::stop_token& stop) {
        runDownload(stop, asset);
    }};
}

void SelfUpdate::runDownload(const std::stop_token& stop, const ReleaseAsset& asset) {
    std::error_code ec;
    fs::remove_all(dir_, ec);
    fs::create_directories(dir_, ec);
    if (ec) {
        set(Status{.step = Step::Failed,
                   .newest = asset.version,
                   .error = "cannot make " + dir_.string() + ": " + ec.message(),
                   .updatable = true});
        return;
    }
    const fs::path file = dir_ / asset.name;
    const net::Result<std::string> fetched = release_.fetch(
        stop, asset, file, [this, &stop](std::uint64_t received, std::uint64_t total) {
            if (total != 0) {
                const std::scoped_lock lock{mutex_};
                status_.fraction = static_cast<double>(received) / static_cast<double>(total);
                changed_ = true;
            }
            return !stop.stop_requested();
        });
    if (fetched.stopped()) {
        return;
    }
    if (!fetched) {
        lucent::warn("update", "{} {}: {}", asset.name, asset.version, fetched.error());
        set(Status{.step = Step::Failed,
                   .newest = asset.version,
                   .error = fetched.error(),
                   .updatable = true});
        return;
    }
    lucent::info("update", "downloaded {} {}, SHA-256 {}", asset.name, asset.version, *fetched);
    const std::scoped_lock lock{mutex_};
    package_ = file;
    handOver_ = true;
    status_ = Status{.step = Step::Downloading,
                     .newest = asset.version,
                     .fraction = 1.0,
                     .error = {},
                     .updatable = true};
    changed_ = true;
}

bool SelfUpdate::service() {
    std::optional<fs::path> handed;
    std::string newest;
    {
        const std::scoped_lock lock{mutex_};
        if (handOver_ && package_) {
            handOver_ = false;
            handed = package_;
            newest = status_.newest;
        }
    }
    if (handed) {
        const std::string refused = installer_.install(*handed, newest);
        if (refused.empty()) {
            lucent::info("update", "the installer has {}", handed->filename().string());
            set(Status{.step = Step::Installing,
                       .newest = newest,
                       .fraction = 1.0,
                       .error = {},
                       .updatable = true});
        } else {
            lucent::warn("update", "{} is not installed: {}", handed->filename().string(), refused);
            set(Status{
                .step = Step::Failed, .newest = newest, .error = refused, .updatable = true});
        }
    }
    if (status().step != Step::Installing) {
        const std::scoped_lock lock{mutex_};
        return std::exchange(changed_, false);
    }
    if (installer_.takeInstalled()) {
        const std::scoped_lock lock{mutex_};
        lucent::info("update", "{} is installed for the next start", status_.newest);
        status_ = Status{.step = Step::Installed,
                         .newest = status_.newest,
                         .fraction = 1.0,
                         .error = {},
                         .updatable = false};
        changed_ = true;
    }
    if (const std::optional<std::string> failed = installer_.takeFailure()) {
        lucent::warn("update", "the install did not happen: {}", *failed);
        const std::scoped_lock lock{mutex_};
        status_ = Status{
            .step = Step::Failed, .newest = status_.newest, .error = *failed, .updatable = true};
        changed_ = true;
    }
    const std::scoped_lock lock{mutex_};
    return std::exchange(changed_, false);
}

SelfUpdate::Status SelfUpdate::status() const {
    const std::scoped_lock lock{mutex_};
    return status_;
}

} // namespace opensu::update
