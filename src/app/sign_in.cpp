#include "sign_in.hpp"

#include <algorithm>
#include <cctype>
#include <exception>
#include <vector>

#include <nlohmann/json.hpp>

#include "launch/command.hpp"
#include "library/gog_token.hpp"
#include "lucent/log.h"

namespace opensu::app {
namespace {

// Legendary's own sign-in page; it redirects to Epic's login with Legendary's client, and the
// page that follows shows the authorization code as JSON.
constexpr std::string_view epicLoginUrl = "https://legendary.gl/epiclogin";

/// Epic's page after its login: JSON with the code.
constexpr std::string_view epicEnd = "https://www.epicgames.com/id/api/redirect";

std::string_view name(Store store) {
    return store == Store::Gog ? "GOG" : "Epic";
}

} // namespace

StoreSignIn::StoreSignIn(Options options)
    : options_{std::move(options)},
      gog_{library::gog::TokenStore::under(options_.dataDir), options_.gog, web_} {
}

std::optional<std::string> codeIn(Store store, std::string_view reached) {
    std::string code;
    if (store == Store::Gog) {
        constexpr std::string_view key = "code=";
        std::string_view query = reached.substr(std::min(reached.find('?'), reached.size()));
        while (!query.empty() && code.empty()) {
            query.remove_prefix(1);
            const std::string_view field = query.substr(0, query.find_first_of("&#"));
            if (field.starts_with(key)) {
                code = field.substr(key.size());
            }
            query.remove_prefix(field.size());
        }
    } else {
        const nlohmann::json answer = nlohmann::json::parse(reached, nullptr, false);
        if (answer.is_object() && answer.contains("authorizationCode") &&
            answer["authorizationCode"].is_string()) {
            code = answer["authorizationCode"].get<std::string>();
        }
    }
    return isAuthorizationCode(code) ? std::optional{std::move(code)} : std::nullopt;
}

bool isAuthorizationCode(std::string_view text) {
    constexpr std::size_t longestCode = 512;
    if (text.empty() || text.size() > longestCode || text.front() == '-') {
        return false;
    }
    return std::ranges::all_of(text, [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '-' || c == '_' ||
               c == '.' || c == '~';
    });
}

SignInPage StoreSignIn::page(Store store) const {
    if (store == Store::Gog) {
        return {.url = gog_.loginUrl(),
                .end = gog_.endpoints().embed + "/on_login_success",
                .codeInText = false};
    }
    return {.url = std::string{epicLoginUrl}, .end = std::string{epicEnd}, .codeInText = true};
}

SignInResult StoreSignIn::open(Store store) {
    const std::string url = page(store).url;
    const std::optional<int> status =
        launch::runCommand(options_.browser, {url}, options_.commandTimeout);
    if (!status || *status != 0) {
        lucent::warn("signin", "{}: the browser did not open", name(store));
        return {false, "cannot open a browser with " + options_.browser};
    }
    lucent::info("signin", "{}: sign-in page opened", name(store));
    return {true, std::string{name(store)} + " sign-in opened in the browser"};
}

SignInResult StoreSignIn::complete(Store store, std::string_view code) {
    if (store == Store::Gog) {
        try {
            // The player's own call, answered on the control channel's thread, which has no stop.
            gog_.signIn(std::stop_token{}, code);
        } catch (const std::exception& error) {
            lucent::warn("signin", "GOG: {}", error.what());
            return {false, error.what()};
        }
        return {true, "GOG signed in"};
    }
    // Legendary exits 0 even when Epic refuses the code; the catalog read that follows shows
    // whether the session took.
    const std::optional<int> status = launch::runCommand(
        options_.legendary, {"auth", "--code", std::string{code}}, options_.commandTimeout);
    if (!status || *status != 0) {
        lucent::warn("signin", "Epic: legendary auth failed");
        return {false, "legendary could not sign in"};
    }
    lucent::info("signin", "Epic: legendary auth finished");
    return {true, "Epic code given to legendary"};
}

} // namespace opensu::app
