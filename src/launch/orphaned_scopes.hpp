// orphaned_scopes — finds and stops the systemd scopes an openSU that died left behind.
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace opensu::launch {

/// An openSU names its scopes `<family><pid><suffix>` (`sessionFamily`:
/// `opensu-<pid>-stage.scope`). A scope is an orphan when `<pid>` is no longer a live openSU
/// and not this process; no other family's scope is ever looked at. Without /proc, or where the
/// program of `<pid>` may not be read, nothing is known to be left behind.
class OrphanedScopes {
  public:
    explicit OrphanedScopes(std::string family);

    /// Whether `name` is `<family><pid><suffix>` for a `<pid>` that is no longer a live openSU and
    /// not this process: what an openSU that died left behind, a scope or a file.
    [[nodiscard]] bool leftBehind(std::string_view name, std::string_view suffix) const;

    /// Active orphan scopes named `<family><pid><suffix>`.
    [[nodiscard]] std::vector<std::string> find(std::string_view suffix) const;

    /// Stops every orphan `find(suffix)` names; how many there were.
    int stopAll(std::string_view suffix) const;

  private:
    std::string family_;
};

} // namespace opensu::launch
