// gog_game_client — the client a GOG game is on GOG's servers, for its achievements and its cloud
// saves: its id and secret are in the manifest of its Windows build, and the player's sign-in buys
// a token for it (`Auth::gameToken`).
#pragma once

#include <optional>
#include <stop_token>
#include <string>
#include <string_view>

#include "gog_auth.hpp"
#include "net/web_client.hpp"

namespace opensu::library::gog {

/// The client a build manifest, compressed as GOG serves it or not, names; nothing for a game
/// without one.
[[nodiscard]] std::optional<GameClient> clientIn(std::string_view manifest);

/// The client of game `id`; nothing for a game with no Windows build or none in it. Throws
/// std::runtime_error when GOG cannot be read, and RequestStopped once `stop` ends a request.
[[nodiscard]] std::optional<GameClient> askGameClient(const std::stop_token& stop,
                                                      const net::WebClient& web,
                                                      const Endpoints& endpoints,
                                                      std::string_view id);

/// GOG's answer to a request for its `what`. Throws as `askGameClient` does.
[[nodiscard]] std::string bodyOf(const net::Result<std::string>& answer, const char* what);

} // namespace opensu::library::gog
