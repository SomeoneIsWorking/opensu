// plugin_account_job — what the player does with a program plugin's account through the plugin
// (`plugin::program::Client`), off the main loop: signing in and out, and claiming a giveaway of
// its store, which signs in first where that is missing. The pages are the job's questions.
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "install_job.hpp"
#include "library/game.hpp"
#include "plugin/program/client.hpp"

namespace opensu::app {

class PluginAccountJob final : public InstallJob {
  public:
    enum class Task : std::uint8_t { SignIn, SignOut };

    PluginAccountJob() = default;
    ~PluginAccountJob();

    /// Signs in to or out of the plugin `source`. False while the job is at something.
    bool begin(library::Source source, std::shared_ptr<const plugin::program::Client> plugin,
               Task task);
    /// Signs in to the plugin `source` with `code`, a secret another openSU gave.
    bool signInShared(library::Source source, std::shared_ptr<const plugin::program::Client> plugin,
                      std::string code);
    /// Takes the player to the order of `offer`, a giveaway of the plugin's store.
    bool claim(library::Source source, std::shared_ptr<const plugin::program::Client> plugin,
               plugin::program::Giveaway offer);

  private:
    void run(const std::stop_token& stop, const std::string& plugin) override;

    std::shared_ptr<const plugin::program::Client> plugin_;
    Task task_{Task::SignIn};
    /// What is claimed; nothing for a `Task`.
    std::optional<plugin::program::Giveaway> offer_;
    /// What signs in instead of a page; empty for none.
    std::string code_;
};

} // namespace opensu::app
