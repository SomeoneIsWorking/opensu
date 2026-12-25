// gog_auth — GOG's OAuth sign-in as every open GOG client does it.
//
// GOG offers no third-party registration, so this uses the client id and secret of GOG Galaxy's
// own client, as minigalaxy and gogdl do. The sign-in page is GOG's; the player signs in there in
// their own browser, and the authorization code it ends on is exchanged here for a token.
#pragma once

#include <stdexcept>
#include <string>
#include <string_view>

#include "game.hpp"
#include "gog_token.hpp"
#include "net/web_client.hpp"

namespace opensu::library::gog {

/// The GOG hosts, which a test points at a local server.
struct Endpoints {
    std::string auth{"https://auth.gog.com"};
    std::string embed{"https://embed.gog.com"};
    /// Builds of Windows games (gogdl's GOG_CONTENT_SYSTEM).
    std::string content{"https://content-system.gog.com"};
    /// Products and their installers (gogdl's GOG_API).
    std::string api{"https://api.gog.com"};
    /// Achievements.
    std::string gameplay{"https://gameplay.gog.com"};
    /// Where a game's saves lie on a PC (Galaxy's configuration of its clients).
    std::string remoteConfig{"https://remote-config.gog.com"};
    /// Cloud saves (gogdl's GOG_CLOUDSTORAGE).
    std::string cloudStorage{"https://cloudstorage.gog.com"};
};

/// The client a game is on GOG's servers.
struct GameClient {
    std::string id;
    std::string secret;
};

/// Thrown when no token is saved or the saved one can no longer be refreshed.
class NotSignedIn : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

class Auth {
  public:
    Auth(TokenStore store, Endpoints endpoints, const net::WebClient& web);

    /// The page the player signs in on; it ends on `embed.gog.com/on_login_success?...&code=`.
    [[nodiscard]] std::string loginUrl() const;

    /// Exchanges an authorization code for a token and saves it. Throws when GOG refuses the code,
    /// and RequestStopped once `stop` ends the exchange.
    void signIn(const std::stop_token& stop, std::string_view code) const;

    /// A valid access token, refreshed and saved first when the saved one has expired. Throws
    /// NotSignedIn when there is none to use, and RequestStopped once `stop` ends the refresh.
    [[nodiscard]] std::string accessToken(const std::stop_token& stop) const;

    /// A token of the player's for `game`, which is not saved; the saved sign-in stays as it is.
    /// Throws as `accessToken` does.
    [[nodiscard]] Token gameToken(const std::stop_token& stop, const GameClient& game) const;

    [[nodiscard]] const Endpoints& endpoints() const noexcept {
        return endpoints_;
    }

  private:
    /// What the token endpoint grants `client` for `grant` ("grant_type=...").
    [[nodiscard]] Token request(const std::stop_token& stop, const GameClient& client,
                                const std::string& grant) const;
    /// The same for Galaxy's client, saved.
    Token renew(const std::stop_token& stop, const std::string& grant) const;

    TokenStore store_;
    Endpoints endpoints_;
    const net::WebClient& web_;
};

} // namespace opensu::library::gog
