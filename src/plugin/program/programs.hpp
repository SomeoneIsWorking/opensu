// programs — the program plugins that are on: each one's games as a library source, what lists
// them, and the client its installs and starts ask. A source, once made, stays for the run, as the
// games listed from it name it.
#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "client.hpp"
#include "library/game.hpp"

namespace opensu::plugin::program {

/// What openSU knows of a plugin before it runs it.
struct Plugin {
    std::string id;
    std::string name;
    /// The store whose games it has, by its key; empty for another.
    std::string store{};
    Client::Setup setup;
};

class Programs {
  public:
    Programs();
    ~Programs();
    Programs(const Programs&) = delete;
    Programs& operator=(const Programs&) = delete;
    Programs(Programs&&) = delete;
    Programs& operator=(Programs&&) = delete;

    void turnOn(Plugin plugin);
    void turnOff(const std::string& id);

    /// One for each plugin that is on and has a library; they may outlive its being on.
    [[nodiscard]] std::vector<std::unique_ptr<library::Provider>> providers() const;
    /// The sources of the plugins that are on.
    [[nodiscard]] std::vector<library::Source> sources() const;
    /// The client of the plugin `source` is; null for another source, or while it is off.
    [[nodiscard]] std::shared_ptr<const Client> clientOf(library::Source source) const;
    /// The plugin that is on and can take the player to an order in `store`; nothing without one.
    [[nodiscard]] std::optional<library::Source> claimsIn(library::Source store) const;
    /// The source of the plugin `id`; nothing for one that was never on.
    [[nodiscard]] std::optional<library::Source> sourceOf(const std::string& id) const;

  private:
    struct Named;
    /// By plugin id; an entry is never removed.
    std::map<std::string, std::unique_ptr<Named>> named_;
    std::map<std::string, std::shared_ptr<const Client>> on_;
};

} // namespace opensu::plugin::program
