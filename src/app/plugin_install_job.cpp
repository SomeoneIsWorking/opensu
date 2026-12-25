#include "plugin_install_job.hpp"

#include <algorithm>
#include <utility>

#include "library/text_fold.hpp"
#include "lucent/log.h"
#include "secrets/crypto.hpp"

namespace opensu::app {
namespace {

using plugin::program::Client;
using plugin::program::Question;

} // namespace

PluginInstallJob::~PluginInstallJob() {
    halt();
}

void PluginInstallJob::set(std::shared_ptr<const Client> plugin, Task task,
                           std::vector<std::filesystem::path> files) {
    plugin_ = std::move(plugin);
    task_ = task;
    files_ = std::move(files);
}

void PluginInstallJob::run(const std::stop_token& stop, const std::string& appId) {
    const plugin::program::Hooks hooks{.progress =
                                           [this](const plugin::program::Progress& told) {
                                               Report report{.line = told.text};
                                               if (told.total > 0) {
                                                   report.fraction = std::min(
                                                       1.0, static_cast<double>(told.done) /
                                                                static_cast<double>(told.total));
                                               }
                                               post(std::move(report));
                                           },
                                       .answer =
                                           [this, &stop](const Question& question) {
                                               return answerTo(question, stop);
                                           }};
    const plugin::program::Stopped stopped = [&stop] {
        return stop.stop_requested();
    };
    post(Report{.line = task_ == Task::Uninstall ? "Uninstalling" : "Starting"});
    try {
        const plugin::program::ListedGame game =
            task_ == Task::Install  ? plugin_->install(appId, hooks, stopped)
            : task_ == Task::Update ? plugin_->update(appId, hooks, stopped)
                                    : plugin_->uninstall(appId, hooks, stopped);
        const bool gone = task_ == Task::Uninstall;
        Report done{.finished = true};
        if (game.installed == gone) {
            done.failure = gone ? "Its plugin says it is still installed"
                                : "Its plugin says it is not installed";
        } else if (gone) {
            done.line = title() + " is uninstalled.";
        }
        post(std::move(done));
    } catch (const plugin::program::Cancelled&) {
        // One the player stopped is told by `InstallJob` once this returns.
        if (!stop.stop_requested()) {
            post(Report{.line = "Cancelled", .finished = true, .cancelled = true});
        }
    } catch (const plugin::program::Broken& error) {
        post(
            Report{.finished = true, .failure = std::string{"Its plugin failed: "} + error.what()});
    } catch (const std::runtime_error& error) {
        post(Report{.finished = true, .failure = error.what()});
    }
}

std::optional<std::string> PluginInstallJob::answerTo(const Question& question,
                                                      const std::stop_token& stop) {
    if (question.kind == Question::Kind::File && !question.sha256.empty()) {
        if (const std::optional<std::filesystem::path> found = fileHere(question, stop)) {
            return found->string();
        }
        if (stop.stop_requested()) {
            return std::nullopt;
        }
    }
    post(Report{.line = "Waits for your answer", .question = question});
    return awaitAnswer(stop);
}

std::optional<std::filesystem::path> PluginInstallJob::fileHere(const Question& question,
                                                                const std::stop_token& stop) {
    std::vector<std::filesystem::path> likely;
    std::ranges::copy_if(
        files_, std::back_inserter(likely), [&question](const std::filesystem::path& file) {
            const std::string extension = library::foldText(file.extension().string());
            return question.extensions.empty() ||
                   (extension.starts_with('.') &&
                    std::ranges::find(question.extensions, extension.substr(1)) !=
                        question.extensions.end());
        });
    // The ones named like the game first, as reading each takes a while.
    const std::string name = library::foldText(title());
    std::ranges::stable_partition(likely, [&name](const std::filesystem::path& file) {
        return library::foldText(file.stem().string()).find(name) != std::string::npos;
    });
    for (std::size_t at = 0; at < likely.size() && !stop.stop_requested(); ++at) {
        post(Report{.line = "Looking for its file in your library",
                    .fraction = static_cast<double>(at) / static_cast<double>(likely.size())});
        const std::optional<secrets::crypto::FileDigest> digest =
            secrets::crypto::fileSha256(likely[at], stop);
        if (digest && std::ranges::find(question.sha256, digest->sha256) != question.sha256.end()) {
            lucent::info("install", "{} takes {} from the library", title(), likely[at].string());
            return likely[at];
        }
    }
    return std::nullopt;
}

} // namespace opensu::app
