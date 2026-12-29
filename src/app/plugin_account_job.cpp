#include "plugin_account_job.hpp"

#include <optional>
#include <stdexcept>
#include <utility>

#include "secrets/secret.hpp"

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
    offer_.reset();
    secrets::wipe(code_);
    return start(library::key(source), std::string{library::label(source)});
}

bool PluginAccountJob::signInShared(library::Source source, std::shared_ptr<const Client> plugin,
                                    std::string code) {
    if (running()) {
        secrets::wipe(code);
        return false;
    }
    plugin_ = std::move(plugin);
    task_ = Task::SignIn;
    offer_.reset();
    code_ = std::move(code);
    return start(library::key(source), std::string{library::label(source)});
}

bool PluginAccountJob::claim(library::Source source, std::shared_ptr<const Client> plugin,
                             plugin::program::Giveaway offer) {
    if (running()) {
        return false;
    }
    plugin_ = std::move(plugin);
    offer_ = std::move(offer);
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
        const std::string what = offer_                  ? "claim " + offer_->title
                                 : task_ == Task::SignIn ? "sign in to " + title()
                                                         : "sign out of " + title();
        post(Report{.finished = true, .failure = "Couldn't " + what + ". " + why});
    };
    try {
        if (offer_) {
            const auto claim = [&] {
                return plugin_->claim(*offer_, hooks, stopped);
            };
            bool owned = false;
            try {
                owned = claim();
            } catch (const plugin::program::SignedOut&) {
                static_cast<void>(plugin_->signIn(hooks, stopped));
                owned = claim();
            }
            post(Report{.line = owned ? offer_->title + " is yours. It is in your library."
                                      : offer_->title + " isn't in your " + title() + " library.",
                        .finished = true});
            return;
        }
        if (task_ == Task::SignOut) {
            plugin_->signOut(stopped);
            post(Report{.line = "Signed out of " + title(), .finished = true});
            return;
        }
        const std::string account =
            code_.empty() ? plugin_->signIn(hooks, stopped) : plugin_->signInShared(code_, stopped);
        secrets::wipe(code_);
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
