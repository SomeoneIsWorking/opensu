#include "flatpak_updates.hpp"

#include <ranges>
#include <utility>

#include "launch/command.hpp"
#include "lucent/log.h"

namespace opensu::update {
namespace {

using Step = FlatpakUpdates::Step;

/// The last line `output` holds, for an error.
std::string lastLine(std::string_view output) {
    while (!output.empty() && output.back() == '\n') {
        output.remove_suffix(1);
    }
    const std::size_t cut = output.rfind('\n');
    return std::string{cut == std::string_view::npos ? output : output.substr(cut + 1)};
}

} // namespace

std::vector<FlatpakUpdates::App> FlatpakUpdates::parse(std::string_view listing) {
    std::vector<App> apps;
    for (const auto line : std::views::split(listing, '\n')) {
        std::vector<std::string> fields;
        for (const auto field :
             std::views::split(std::string_view{line.data(), line.size()}, '\t')) {
            fields.emplace_back(field.data(), field.size());
        }
        if (fields.empty() || fields.front().empty()) {
            continue;
        }
        fields.resize(4);
        apps.push_back(App{.id = fields[0],
                           .name = fields[1].empty() ? fields[0] : fields[1],
                           .branch = fields[2],
                           .version = fields[3]});
    }
    return apps;
}

FlatpakUpdates::~FlatpakUpdates() {
    worker_.request_stop();
}

FlatpakUpdates::Status FlatpakUpdates::listed() const {
    const std::optional<launch::Captured> run = launch::runCaptured(
        flatpak_, {"remote-ls", "--user", "--updates", "--columns=application,name,branch,version"},
        launch::CaptureErrors::Apart);
    if (!run) {
        return Status{.step = Step::Failed, .error = flatpak_ + " cannot be run"};
    }
    if (run->status != 0) {
        return Status{.step = Step::Failed, .error = lastLine(run->errors)};
    }
    std::vector<App> apps = parse(run->output);
    lucent::info("update", "{} Flatpak update(s) listed", apps.size());
    const Step step = apps.empty() ? Step::Current : Step::Available;
    return Status{.step = step, .apps = std::move(apps)};
}

void FlatpakUpdates::start(bool updating) {
    {
        const std::scoped_lock lock{mutex_};
        if (status_.step == Step::Checking || status_.step == Step::Updating) {
            updateAfter_ = updateAfter_ || (updating && status_.step == Step::Checking);
            return;
        }
        status_.step = updating ? Step::Updating : Step::Checking;
        status_.error.clear();
        changed_ = true;
    }
    if (worker_.joinable()) {
        worker_.join();
    }
    worker_ = std::jthread{[this, updating](const std::stop_token& stop) {
        bool update = updating;
        while (!stop.stop_requested()) {
            Status now = update ? updated() : listed();
            const std::scoped_lock lock{mutex_};
            update = std::exchange(updateAfter_, false) && now.step == Step::Available;
            status_ = std::move(now);
            if (update) {
                status_.step = Step::Updating;
            }
            changed_ = true;
            if (!update) {
                return;
            }
        }
    }};
}

FlatpakUpdates::Status FlatpakUpdates::updated() const {
    const std::optional<launch::Captured> run = launch::runCaptured(
        flatpak_, {"update", "--user", "--noninteractive"}, launch::CaptureErrors::Merged);
    if (!run || run->status != 0) {
        const std::string error = run ? lastLine(run->output) : flatpak_ + " cannot be run";
        lucent::warn("update", "the Flatpak update failed: {}", error);
        Status failed = listed();
        failed.step = Step::Failed;
        failed.error = error;
        return failed;
    }
    lucent::info("update", "the Flatpaks are updated");
    return listed();
}

void FlatpakUpdates::check() {
    start(false);
}

void FlatpakUpdates::update() {
    start(true);
}

bool FlatpakUpdates::service() {
    const std::scoped_lock lock{mutex_};
    return std::exchange(changed_, false);
}

FlatpakUpdates::Status FlatpakUpdates::status() const {
    const std::scoped_lock lock{mutex_};
    return status_;
}

} // namespace opensu::update
