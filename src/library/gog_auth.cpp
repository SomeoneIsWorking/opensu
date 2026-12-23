#include "gog_auth.hpp"

#include <chrono>

#include <nlohmann/json.hpp>

#include "lucent/log.h"

namespace opensu::library::gog {
namespace {

using nlohmann::json;

// GOG Galaxy's client, public in every open GOG client (minigalaxy, gogdl).
constexpr std::string_view clientId = "46899977096215655";
constexpr std::string_view clientSecret =
    "9d85c43b1482497dbbce61f6e4aa173a433796eeae2ca8c5f6129f2dc4de46d9";
// Percent-encoded `https://embed.gog.com/on_login_success?origin=client`.
constexpr std::string_view redirectUri =
    "https%3A%2F%2Fembed.gog.com%2Fon_login_success%3Forigin%3Dclient";
// A token this close to expiry is refreshed rather than risked mid-request.
constexpr std::int64_t refreshMarginSeconds = 60;

std::int64_t now() {
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

} // namespace

Auth::Auth(TokenStore store, Endpoints endpoints, const net::WebClient& web)
    : store_{std::move(store)}, endpoints_{std::move(endpoints)}, web_{web} {
}

std::string Auth::loginUrl() const {
    return endpoints_.auth + "/auth?client_id=" + std::string{clientId} +
           "&redirect_uri=" + std::string{redirectUri} + "&response_type=code&layout=client2";
}

void Auth::signIn(const std::stop_token& stop, std::string_view code) const {
    renew(stop, "grant_type=authorization_code&code=" + net::percentEncode(code) +
                    "&redirect_uri=" + std::string{redirectUri});
}

std::string Auth::accessToken(const std::stop_token& stop) const {
    std::optional<Token> token = store_.load();
    if (!token) {
        throw NotSignedIn{"GOG is not signed in"};
    }
    if (token->expiresAt - refreshMarginSeconds <= now()) {
        return renew(stop, "grant_type=refresh_token&refresh_token=" +
                               net::percentEncode(token->refreshToken))
            .accessToken;
    }
    return token->accessToken;
}

Token Auth::gameToken(const std::stop_token& stop, const GameClient& game) const {
    const std::optional<Token> token = store_.load();
    if (!token) {
        throw NotSignedIn{"GOG is not signed in"};
    }
    // Without a new session the saved refresh token is not spent.
    return request(stop, game,
                   "grant_type=refresh_token&without_new_session=1&refresh_token=" +
                       net::percentEncode(token->refreshToken));
}

Token Auth::renew(const std::stop_token& stop, const std::string& grant) const {
    Token token =
        request(stop, GameClient{std::string{clientId}, std::string{clientSecret}}, grant);
    store_.save(token);
    lucent::info("gog", "token granted");
    return token;
}

Token Auth::request(const std::stop_token& stop, const GameClient& client,
                    const std::string& grant) const {
    const std::string url = endpoints_.auth + "/token?client_id=" + client.id +
                            "&client_secret=" + client.secret + "&" + grant;
    const net::Result<std::string> body = web_.get(stop, url);
    if (body.stopped()) {
        throw RequestStopped{};
    }
    if (!body) {
        // GOG answers a spent or wrong code, and a revoked refresh token, with a 4xx.
        throw NotSignedIn{"GOG sign-in failed (" + body.error() + ")"};
    }
    const json granted = json::parse(*body, nullptr, false);
    if (!granted.is_object() || !granted.contains("access_token") ||
        !granted.contains("refresh_token") || !granted.contains("expires_in")) {
        throw NotSignedIn{"GOG's answer holds no token"};
    }
    Token token;
    token.accessToken = granted.value("access_token", "");
    token.refreshToken = granted.value("refresh_token", "");
    token.userId = granted.value("user_id", "");
    token.expiresAt = now() + granted.value("expires_in", std::int64_t{0});
    return token;
}

} // namespace opensu::library::gog
