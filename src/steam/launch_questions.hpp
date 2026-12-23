// launch_questions — what Steam asks the player during a launch
// (`RegisterForGameActionUserRequest`) in openSU's words, with the answers `ContinueGameAction`
// takes, as Steam's own dialogs send them.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "launch/steam_gate.hpp"

namespace opensu::steam {

/// A launch waits on a licence agreement that was not accepted.
inline constexpr std::string_view licenceRequest = "ShowEula";
/// A launch waits for one of the game's launch options.
inline constexpr std::string_view launchOptionRequest = "ShowLaunchOption";

/// The question `request` with Steam's `details` puts; `options` are the game's launch options,
/// for the request that asks for one. Nothing for a request openSU does not know.
[[nodiscard]] std::optional<launch::SteamLaunchQuestion>
questionOf(std::string_view request, std::string_view details,
           const std::vector<launch::SteamLaunchQuestion::Answer>& options);

/// Whether `request` only shows the player a notice before the launch goes on.
[[nodiscard]] bool isNotice(std::string_view request) noexcept;

} // namespace opensu::steam
