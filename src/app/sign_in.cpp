#include "sign_in.hpp"

#include <algorithm>
#include <cctype>
#include <exception>
#include <system_error>
#include <vector>

#include <nlohmann/json.hpp>

#include "launch/command.hpp"
#include "library/gog_token.hpp"
#include "lucent/log.h"
#include "secrets/secret.hpp"

namespace opensu::app {
namespace {

// Legendary's own sign-in page; it redirects to Epic's login with Legendary's client, and the
// page that follows shows the authorization code as JSON.
constexpr std::string_view epicLoginUrl = "https://legendary.gl/epiclogin";

/// Epic's page after its login: JSON with the code.
constexpr std::string_view epicEnd = "https://www.epicgames.com/id/api/redirect";

} // namespace

std::string_view name(Store store) {
    return store == Store::Gog ? "GOG" : "Epic";
}

StoreSignIn::StoreSignIn(Options options)
    : options_{std::move(options)},
      gog_{library::gog::TokenStore::under(options_.dataDir), options_.gog, web_},
      heroic_{options_.home, options_.configHome} {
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

bool StoreSignIn::awaitsCodeAt(Store store, Clock::time_point now) const {
    return now < awaitedUntil_.at(static_cast<std::size_t>(store)).load();
}

SignInResult StoreSignIn::open(Store store) {
    const std::string url = page(store).url;
    std::atomic<Clock::time_point>& awaited = awaitedUntil_.at(static_cast<std::size_t>(store));
    awaited = Clock::now() + codeWait;
    const std::optional<int> status =
        launch::runCommand(options_.browser, {url}, options_.commandTimeout);
    if (!status || *status != 0) {
        awaited = Clock::time_point{};
        lucent::warn("signin", "{}: the browser did not open", name(store));
        return {false, "cannot open a browser with " + options_.browser};
    }
    lucent::info("signin", "{}: sign-in page opened", name(store));
    return {true, std::string{name(store)} + " sign-in opened in the browser"};
}

SignInResult StoreSignIn::complete(Store store, std::string_view code) {
    std::atomic<Clock::time_point>& awaited = awaitedUntil_.at(static_cast<std::size_t>(store));
    if (store == Store::Gog) {
        try {
            // The player's own call, answered on the control channel's thread, which has no stop.
            gog_.signIn(std::stop_token{}, code);
            awaited = Clock::time_point{};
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
    awaited = Clock::time_point{};
    lucent::info("signin", "Epic: legendary auth finished");
    return {true, "Epic code given to legendary"};
}

bool StoreSignIn::kept(Store store) const {
    std::error_code error;
    const std::filesystem::path file =
        store == Store::Gog ? library::gog::TokenStore::under(options_.dataDir).file()
                            : options_.legendaryConfigDir / "user.json";
    return std::filesystem::exists(file, error);
}

std::optional<std::string> StoreSignIn::give(Store store, std::string& why) const {
    if (!kept(store)) {
        why = "it is not signed in to " + std::string{name(store)};
        return std::nullopt;
    }
    if (store == Store::Epic) {
        return epicCode({}, why);
    }
    try {
        // Refreshed first when it has run out, so what is given is good.
        static_cast<void>(gog_.accessToken(std::stop_token{}));
        if (const auto token = library::gog::TokenStore::under(options_.dataDir).load()) {
            return library::gog::write(*token);
        }
        why = "it is not signed in to GOG";
    } catch (const std::exception& error) {
        why = error.what();
    }
    return std::nullopt;
}

std::optional<std::string> StoreSignIn::epicCode(const std::filesystem::path& config,
                                                 std::string& why) const {
    std::string program = options_.legendary;
    std::vector<std::string> args{"get-token", "--json"};
    if (!config.empty()) {
        args.insert(args.begin(), {"LEGENDARY_CONFIG_PATH=" + config.string(), program});
        program = "env";
    }
    const std::optional<launch::Captured> asked = launch::runCaptured(program, args);
    const nlohmann::json token =
        asked ? nlohmann::json::parse(asked->output, nullptr, false) : nlohmann::json{};
    if (token.is_object() && token.contains("code") && token["code"].is_string()) {
        std::string code = token["code"].get<std::string>();
        if (isAuthorizationCode(code)) {
            return code;
        }
    }
    why = asked ? "Epic refused its sign-in" : "legendary is not installed there";
    return std::nullopt;
}

SignInResult StoreSignIn::take(Store store, std::string_view given) {
    if (store == Store::Gog) {
        const std::optional<library::gog::Token> token = library::gog::readToken(given);
        if (!token) {
            return {false, "The copied GOG sign-in is not one"};
        }
        try {
            library::gog::TokenStore::under(options_.dataDir).save(*token);
            static_cast<void>(gog_.accessToken(std::stop_token{}));
        } catch (const std::exception& error) {
            lucent::warn("signin", "GOG: {}", error.what());
            return {false, error.what()};
        }
        lucent::info("signin", "GOG: signed in with a copied sign-in");
        return {true, "GOG signed in"};
    }
    if (!isAuthorizationCode(given)) {
        return {false, "The copied Epic sign-in is not one"};
    }
    // `auth` keeps a session that still works, so an Epic already signed in stays as it is.
    const std::optional<int> status = launch::runCommand(
        options_.legendary, {"auth", "--token", std::string{given}}, options_.commandTimeout);
    if (!status || *status != 0 || !kept(Store::Epic)) {
        lucent::warn("signin", "Epic: legendary auth --token failed");
        return {false, "legendary could not sign in"};
    }
    lucent::info("signin", "Epic: signed in with a copied sign-in");
    return {true, "Epic signed in"};
}

bool StoreSignIn::heroicHas(Store store) const {
    return store == Store::Gog ? heroic_.gog().has_value() : heroic_.epic().has_value();
}

SignInResult StoreSignIn::takeFromHeroic(Store store) {
    std::string why = "Heroic is not signed in to " + std::string{name(store)};
    std::optional<std::string> given;
    if (store == Store::Gog) {
        if (const std::optional<library::gog::Token> token = heroic_.gog()) {
            given = library::gog::write(*token);
        }
    } else if (const std::optional<std::filesystem::path> config = heroic_.epic()) {
        given = epicCode(*config, why);
    }
    if (!given) {
        return {false, "Couldn't copy Heroic's sign-in: " + why};
    }
    SignInResult result = take(store, *given);
    secrets::wipe(*given);
    return result;
}

} // namespace opensu::app
