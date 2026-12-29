#include "sign_in.hpp"

#include <algorithm>
#include <cctype>
#include <exception>
#include <system_error>
#include <utility>

#include "launch/command.hpp"
#include "library/gog_token.hpp"
#include "lucent/log.h"
#include "secrets/secret.hpp"

namespace opensu::app {
namespace {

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

std::optional<std::string> codeIn(std::string_view reached) {
    constexpr std::string_view key = "code=";
    std::string code;
    std::string_view query = reached.substr(std::min(reached.find('?'), reached.size()));
    while (!query.empty() && code.empty()) {
        query.remove_prefix(1);
        const std::string_view field = query.substr(0, query.find_first_of("&#"));
        if (field.starts_with(key)) {
            code = field.substr(key.size());
        }
        query.remove_prefix(field.size());
    }
    return isAuthorizationCode(code) ? std::optional{std::move(code)} : std::nullopt;
}

std::optional<Store> handedOverAt(std::string_view end) {
    return end.starts_with(epicEnd) ? std::optional{Store::Epic} : std::nullopt;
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

SignInPage StoreSignIn::page() const {
    return {.url = gog_.loginUrl(), .end = gog_.endpoints().embed + "/on_login_success"};
}

bool StoreSignIn::awaitsCodeAt(Store store, Clock::time_point now) const {
    return now < awaitedUntil_.at(static_cast<std::size_t>(store)).load();
}

void StoreSignIn::awaitCode(Store store) {
    if (store == Store::Epic) {
        const std::scoped_lock lock{epicMutex_};
        epicCode_.reset();
    }
    awaitedUntil_.at(static_cast<std::size_t>(store)) = Clock::now() + codeWait;
}

SignInResult StoreSignIn::open(Store store, const std::string& address) {
    const std::optional<int> status =
        launch::runCommand(options_.browser, {address}, options_.commandTimeout);
    if (!status || *status != 0) {
        stopAwaiting(store);
        lucent::warn("signin", "{}: the browser did not open", name(store));
        return {false, "cannot open a browser with " + options_.browser};
    }
    lucent::info("signin", "{}: sign-in page opened", name(store));
    return {true, std::string{name(store)} + " sign-in opened in the browser"};
}

SignInResult StoreSignIn::complete(Store store, std::string_view code) {
    if (store == Store::Epic) {
        {
            const std::scoped_lock lock{epicMutex_};
            epicCode_ = std::string{code};
        }
        stopAwaiting(store);
        return {true, "Signing in to Epic Games"};
    }
    try {
        // The player's own call, answered on the control channel's thread, which has no stop.
        gog_.signIn(std::stop_token{}, code);
    } catch (const std::exception& error) {
        lucent::warn("signin", "GOG: {}", error.what());
        return {false, error.what()};
    }
    stopAwaiting(store);
    return {true, "GOG signed in"};
}

std::optional<std::string> StoreSignIn::takeEpicCode() {
    const std::scoped_lock lock{epicMutex_};
    return std::exchange(epicCode_, std::nullopt);
}

void StoreSignIn::stopAwaiting(Store store) {
    awaitedUntil_.at(static_cast<std::size_t>(store)) = Clock::time_point{};
}

bool StoreSignIn::kept() const {
    std::error_code error;
    return std::filesystem::exists(library::gog::TokenStore::under(options_.dataDir).file(), error);
}

std::optional<std::string> StoreSignIn::give(std::string& why) const {
    if (!kept()) {
        why = "it is not signed in to GOG";
        return std::nullopt;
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

SignInResult StoreSignIn::take(std::string_view given) {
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

bool StoreSignIn::heroicHas() const {
    return heroic_.gog().has_value();
}

SignInResult StoreSignIn::takeFromHeroic() {
    const std::optional<library::gog::Token> token = heroic_.gog();
    if (!token) {
        return {false, "Couldn't copy Heroic's sign-in: Heroic is not signed in to GOG"};
    }
    std::string given = library::gog::write(*token);
    SignInResult result = take(given);
    secrets::wipe(given);
    return result;
}

} // namespace opensu::app
