// orphaned_scopes — finds and stops the systemd scopes a Painted Wall that died left behind.
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace paintedwall::launch {

/// A Painted Wall names its scopes `<family><pid><suffix>` (`sessionFamily`:
/// `paintedwall-<pid>-stage.scope`). A scope is an orphan when `<pid>` is no longer a live Painted
/// Wall and not this process; no other family's scope is ever looked at.
class OrphanedScopes {
  public:
    explicit OrphanedScopes(std::string family);

    /// Active orphan scopes named `<family><pid><suffix>`.
    [[nodiscard]] std::vector<std::string> find(std::string_view suffix) const;

    /// Stops `unit`; false when systemctl could not.
    static bool stop(const std::string& unit);

    /// Stops every orphan `find(suffix)` names; how many there were.
    int stopAll(std::string_view suffix) const;

  private:
    std::string family_;
};

} // namespace paintedwall::launch
