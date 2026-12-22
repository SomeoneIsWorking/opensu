// licence_agreements — the licence agreements Steam wants accepted before an app installs or runs:
// listed, and the player's acceptance recorded, as Steam's own dialog does. Never accepted without
// the player.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "devtools.hpp"

namespace opensu::steam {

/// A licence agreement an app waits on.
struct Eula {
    std::string id;
    std::string url;
    int version{0};
};

class LicenceAgreements {
  public:
    explicit LicenceAgreements(DevTools& devTools) : devTools_{devTools} {
    }

    /// The agreements `appId` waits on (`SteamClient.Apps.LoadEula`); nothing, with `error`, when
    /// Steam does not say.
    [[nodiscard]] std::optional<std::vector<Eula>> pending(std::string_view appId,
                                                           std::string& error);
    /// Records that the player accepted `eulas` for `appId` (`MarkEulaAccepted`); false, with
    /// `error`, when Steam does not take it.
    [[nodiscard]] bool accept(std::string_view appId, const std::vector<Eula>& eulas,
                              std::string& error);

  private:
    DevTools& devTools_;
};

} // namespace opensu::steam
