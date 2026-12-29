#include "plugin_account_job.hpp"

#include <optional>
#include <stdexcept>
#include <utility>

namespace opensu::app {

using plugin::program::Client;
using plugin::program::Question;

PluginAccountJob::~PluginAccountJob() {
    halt();
}

bool PluginAccountJob::begin(library::Source source, std::shared_ptr<const Client> plugin,
                             Task task) {
    if (running()) {
        return false;
    }
    plugin_ = std::move(plugin);
    task_ = task;
    return start(library::key(source), std::string{library::label(source)});
}

void PluginAccountJob::run(const std::stop_token& stop, const std::string& /*plugin*/) {
    const plugin::program::Hooks hooks{.progress = {},
                                       .answer = [this, &stop](const Question& question) {
                                           post(Report{.question = question});
                                           return awaitAnswer(stop);
                                       }};
    const plugin::program::Stopped stopped = [&stop] {
        return stop.stop_requested();
    };
    const auto fail = [this](const std::string& why) {
        const char* what = task_ == Task::SignIn ? "Couldn't sign in to " : "Couldn't sign out of ";
        post(Report{.finished = true, .failure = what + title() + ". " + why});
    };
    try {
        if (task_ == Task::SignOut) {
            plugin_->signOut(stopped);
            post(Report{.line = "Signed out of " + title(), .finished = true});
            return;
        }
        const std::string account = plugin_->signIn(hooks, stopped);
        post(Report{.line = "Signed in to " + title() +
                            (account.empty() ? std::string{} : " as " + account),
                    .finished = true});
    } catch (const plugin::program::Cancelled&) {
        // One the player stopped is told by `InstallJob` once this returns.
        if (!stop.stop_requested()) {
            post(Report{.finished = true, .cancelled = true});
        }
    } catch (const plugin::program::Broken& error) {
        fail(std::string{"Its plugin failed: "} + error.what());
    } catch (const std::runtime_error& error) {
        fail(error.what());
    }
}

} // namespace opensu::app
