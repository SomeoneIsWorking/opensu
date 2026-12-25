// plugin_install_job — a game of a program plugin installed, updated or uninstalled by its plugin
// (`plugin::program::Client`), off the main loop: the plugin's progress as the job's, its questions
// as the job's questions. A file it knows the SHA-256 of is looked for among the library's files
// first, and only asked of the player when it is not there.
#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "install_job.hpp"
#include "plugin/program/client.hpp"

namespace opensu::app {

class PluginInstallJob final : public InstallJob {
  public:
    enum class Task : std::uint8_t { Install, Update, Uninstall };

    PluginInstallJob() = default;
    ~PluginInstallJob();

    /// The next start()'s work, and the library's files a wanted one may be among. Call while idle.
    void set(std::shared_ptr<const plugin::program::Client> plugin, Task task,
             std::vector<std::filesystem::path> files);

  private:
    void run(const std::stop_token& stop, const std::string& appId) override;
    /// The answer to `question`: a file of the library's, else the player's.
    std::optional<std::string> answerTo(const plugin::program::Question& question,
                                        const std::stop_token& stop);
    /// The library's file that is one of those `question` knows to be right; nothing when none is.
    std::optional<std::filesystem::path> fileHere(const plugin::program::Question& question,
                                                  const std::stop_token& stop);

    std::shared_ptr<const plugin::program::Client> plugin_;
    Task task_{Task::Install};
    std::vector<std::filesystem::path> files_;
};

} // namespace opensu::app
