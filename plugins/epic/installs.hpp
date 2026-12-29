// installs — which of Epic's games this plugin put on the disk, each with its folder, build and
// what starts it: one file a game, so that runs at work on two games do not meet.
#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>

namespace opensu::epic {

struct Installed {
    std::string title;
    std::string build;
    std::filesystem::path folder;
    /// What starts it, inside `folder`, and the arguments its build names.
    std::string program;
    std::string arguments;
    bool windows{false};
};

class Installs {
  public:
    /// Under `data`, the plugin's own folder.
    explicit Installs(std::filesystem::path data) : data_{std::move(data)} {
    }

    /// By Epic's name for the game; a file that cannot be read is no install.
    [[nodiscard]] std::map<std::string, Installed> all() const;
    [[nodiscard]] std::optional<Installed> find(const std::string& app) const;
    /// Throws std::runtime_error when it cannot be kept.
    void keep(const std::string& app, const Installed& game) const;
    void forget(const std::string& app) const;

    /// Where `app`, called `title`, goes: a folder by its title that no other game has.
    [[nodiscard]] std::filesystem::path folderFor(const std::string& app,
                                                  const std::string& title) const;
    /// The list of its files.
    [[nodiscard]] std::filesystem::path filesOf(const std::string& app) const;

  private:
    [[nodiscard]] std::filesystem::path recordOf(const std::string& app) const;

    std::filesystem::path data_;
};

} // namespace opensu::epic
