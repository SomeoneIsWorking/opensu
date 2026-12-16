#include "os_image.hpp"

#include <chrono>
#include <utility>

#include <nlohmann/json.hpp>

#include "lucent/log.h"

namespace opensu::update {
namespace {

using Json = nlohmann::json;
using Step = OsImage::Step;

/// How often a staging's progress is read.
constexpr std::chrono::milliseconds stagePoll{2000};
/// The slice a wait is cut into, so a stop is seen soon.
constexpr std::chrono::milliseconds waitSlice{100};

/// One of bootc's image statuses (`ImageStatus`): its version and digest.
std::optional<OsImage::Image> imageOf(const Json& status) {
    if (!status.is_object()) {
        return std::nullopt;
    }
    return OsImage::Image{.version = status.value("version", Json{}).is_string()
                                         ? status.at("version").get<std::string>()
                                         : std::string{},
                          .digest = status.value("imageDigest", std::string{})};
}

/// A boot entry's image (`BootEntry::image`).
std::optional<OsImage::Image> entryImage(const Json& entry) {
    return entry.is_object() && entry.contains("image") ? imageOf(entry.at("image")) : std::nullopt;
}

OsImage::Status failed(std::string error) {
    return OsImage::Status{.step = Step::Failed, .error = std::move(error)};
}

/// Sleeps `span` unless `stop` is asked first; whether it slept through.
bool rest(const std::stop_token& stop, std::chrono::milliseconds span) {
    const auto until = std::chrono::steady_clock::now() + span;
    while (std::chrono::steady_clock::now() < until) {
        if (stop.stop_requested()) {
            return false;
        }
        std::this_thread::sleep_for(waitSlice);
    }
    return !stop.stop_requested();
}

} // namespace

OsImage::Status OsImage::parse(std::string_view json) {
    const Json root = Json::parse(json, nullptr, false);
    if (!root.is_object()) {
        return failed("the update state is not JSON");
    }
    const std::string state = root.value("state", std::string{});
    const Json& host = root.contains("status") ? root.at("status") : Json{};
    const Json& bootc = host.is_object() && host.contains("status") ? host.at("status") : Json{};
    Status status;
    if (bootc.is_object()) {
        const Json& booted = bootc.contains("booted") ? bootc.at("booted") : Json{};
        status.booted = entryImage(booted).value_or(Image{});
        if (booted.is_object() && booted.contains("cachedUpdate")) {
            status.available = imageOf(booted.at("cachedUpdate"));
        }
        if (status.available && status.available->digest == status.booted.digest) {
            status.available.reset();
        }
        if (bootc.contains("staged")) {
            status.staged = entryImage(bootc.at("staged"));
        }
    }
    status.at = root.value("at", std::string{});
    if (root.contains("error") && root.at("error").is_string()) {
        status.error = root.at("error").get<std::string>();
    }
    if (state == "checking") {
        status.step = Step::Checking;
    } else if (state == "applying") {
        status.step = Step::Staging;
    } else if (state == "failed") {
        status.step = Step::Failed;
        if (status.error.empty()) {
            status.error = "the image's updater failed";
        }
    } else if (state != "idle") {
        return failed("the update state reads \"" + state + "\"");
    } else if (status.staged) {
        status.step = Step::Staged;
    } else {
        status.step = status.available ? Step::Available : Step::Current;
    }
    return status;
}

OsImage::~OsImage() {
    worker_.request_stop();
}

bool OsImage::busy() const {
    const std::scoped_lock lock{mutex_};
    return status_.step == Step::Checking || status_.step == Step::Staging;
}

void OsImage::set(Status status) {
    const std::scoped_lock lock{mutex_};
    status_ = std::move(status);
    changed_ = true;
}

void OsImage::take(const Status& missing) {
    const std::optional<std::string> written = transport_.state();
    set(written ? parse(*written) : missing);
}

void OsImage::start(void (OsImage::*job)(const std::stop_token&)) {
    if (worker_.joinable()) {
        worker_.request_stop();
        worker_.join();
    }
    worker_ = std::jthread{[this, job](const std::stop_token& stop) {
        (this->*job)(stop);
    }};
}

void OsImage::read() {
    if (busy()) {
        return;
    }
    if (const std::optional<std::string> written = transport_.state()) {
        set(parse(*written));
        return;
    }
    check();
}

void OsImage::check() {
    if (busy()) {
        return;
    }
    Status checking = status();
    checking.step = Step::Checking;
    checking.error.clear();
    set(std::move(checking));
    start(&OsImage::runCheck);
}

void OsImage::runCheck(const std::stop_token& stop) {
    const std::string refused = transport_.check();
    if (stop.stop_requested()) {
        return;
    }
    if (!refused.empty()) {
        lucent::warn("update", "the OS image's check did not run: {}", refused);
        set(failed(refused));
        return;
    }
    take(failed("the check wrote no update state"));
    const Status now = status();
    lucent::info("update", "the OS image runs {}; newer: {}", now.booted.version,
                 now.available ? now.available->version : std::string{"none"});
}

void OsImage::update() {
    {
        const std::scoped_lock lock{mutex_};
        if (status_.step != Step::Available) {
            return;
        }
        status_.step = Step::Staging;
        changed_ = true;
    }
    start(&OsImage::runStage);
}

void OsImage::runStage(const std::stop_token& stop) {
    const std::optional<std::string> before = transport_.state();
    const std::string startedAt = before ? parse(*before).at : std::string{};
    if (const std::string refused = transport_.stage(); !refused.empty()) {
        lucent::warn("update", "the OS image's staging did not start: {}", refused);
        set(failed(refused));
        return;
    }
    // Until the staging writes its first state, the one before it is still there.
    while (rest(stop, stagePoll)) {
        const std::optional<std::string> written = transport_.state();
        if (!written) {
            continue;
        }
        Status now = parse(*written);
        if (now.step != Step::Staging && now.at != startedAt) {
            lucent::info("update", "the OS image's staging ended: {}",
                         now.staged ? now.staged->version : now.error);
            set(std::move(now));
            return;
        }
    }
}

bool OsImage::service() {
    const std::scoped_lock lock{mutex_};
    return std::exchange(changed_, false);
}

OsImage::Status OsImage::status() const {
    const std::scoped_lock lock{mutex_};
    return status_;
}

} // namespace opensu::update
