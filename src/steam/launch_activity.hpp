// launch_activity — what Steam's client says about game launches and running games. A
// recorder installed in the SharedJSContext keeps the latest game action per app and each
// app's running state from Steam's own notifications; reading returns that record.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "devtools.hpp"
#include "launch/steam_gate.hpp"
#include "licence_agreements.hpp"

namespace opensu::steam {

/// Every app the record names, by app id.
using Activities = std::map<std::string, launch::SteamAppActivity, std::less<>>;

/// The recorder's state as `LaunchActivity::read` returns it.
[[nodiscard]] Activities parseActivities(const nlohmann::json& record);

class LaunchActivity {
  public:
    explicit LaunchActivity(DevTools& devTools);

    /// Installs the recorder if Steam has none yet, then reads it. Nothing when Steam cannot
    /// be asked; `error` says why.
    [[nodiscard]] std::optional<Activities> read(std::string& error);

    /// `SteamClient.Apps.CancelLaunch`, Steam's library Cancel while a game launches: ends the
    /// app's launch action before it runs the game. False when Steam cannot be asked.
    [[nodiscard]] bool cancel(std::string_view appId, std::string& error);

    /// Records the player's acceptance of `appId`'s licence agreements and has launch action
    /// `actionId` go on, as Steam's own dialog does. False when Steam does not take it.
    [[nodiscard]] bool acceptLicence(std::string_view appId, int actionId, std::string& error);

  private:
    DevTools& devTools_;
    LicenceAgreements licences_{devTools_};
};

} // namespace opensu::steam
