// plugin_account_job — the player signed in to or out of a program plugin's account by the plugin
// (`plugin::program::Client`), off the main loop; the page to sign in on is the job's question.
#pragma once

#include <cstdint>
#include <memory>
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

    /// Signs in to or out of the plugin `source`. False while another is at it.
    bool begin(library::Source source, std::shared_ptr<const plugin::program::Client> plugin,
               Task task);

  private:
    void run(const std::stop_token& stop, const std::string& plugin) override;

    std::shared_ptr<const plugin::program::Client> plugin_;
    Task task_{Task::SignIn};
};

} // namespace opensu::app
