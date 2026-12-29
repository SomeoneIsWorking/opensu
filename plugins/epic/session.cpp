#include "session.hpp"

#include <chrono>
#include <system_error>
#include <thread>

#include <nlohmann/json.hpp>

#include "fileio/instance_lock.hpp"
#include "fileio/owner_only_write.hpp"
#include "fileio/read_whole.hpp"
#include "lucent/log.h"

namespace opensu::epic {
namespace {

using nlohmann::json;
using namespace std::chrono_literals;

/// A sign-in this close to its end is renewed.
constexpr std::int64_t margin = 300;
constexpr std::size_t largestAnswer = std::size_t{1024} * 1024;
constexpr std::chrono::milliseconds lockLook{100};

std::int64_t now() {
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

std::string textAt(const json& document, const char* field) {
    const auto found = document.find(field);
    return found != document.end() && found->is_string() ? found->get<std::string>()
                                                         : std::string{};
}

std::int64_t numberAt(const json& document, const char* field) {
    const auto found = document.find(field);
    return found != document.end() && found->is_number_integer() ? found->get<std::int64_t>() : 0;
}

} // namespace

std::string Session::page() const {
    return hosts_.web + "/id/login?redirectUrl=" +
           net::percentEncode(pageEnd() + "?clientId=" + std::string{clientId} +
                              "&responseType=code");
}

std::string Session::pageEnd() const {
    return hosts_.web + "/id/api/redirect";
}

std::optional<std::string> Session::codeIn(const std::string& text) {
    const json answer = json::parse(text, nullptr, false);
    const std::string code = answer.is_object() ? textAt(answer, "authorizationCode") : "";
    return code.empty() ? std::nullopt : std::optional{code};
}

std::optional<Session::Token> Session::kept() const {
    std::error_code ec;
    if (!std::filesystem::exists(file_, ec)) {
        return std::nullopt;
    }
    std::string error;
    const std::optional<std::string> text = fileio::readWhole(file_, error);
    if (!text) {
        throw std::runtime_error{"The Epic sign-in kept here cannot be read: " + error};
    }
    const json document = json::parse(*text, nullptr, false);
    if (!document.is_object()) {
        return std::nullopt;
    }
    Token token{.access = textAt(document, "access"),
                .refresh = textAt(document, "refresh"),
                .name = textAt(document, "name"),
                .id = textAt(document, "id"),
                .until = numberAt(document, "until"),
                .refreshUntil = numberAt(document, "refresh_until")};
    return token.access.empty() || token.refresh.empty() ? std::nullopt : std::optional{token};
}

void Session::keep(const Token& token) const {
    std::string error;
    const json document{{"access", token.access}, {"refresh", token.refresh},
                        {"name", token.name},     {"id", token.id},
                        {"until", token.until},   {"refresh_until", token.refreshUntil}};
    if (!fileio::writeOwnerOnly(file_, document.dump(), error)) {
        throw std::runtime_error{"The Epic sign-in cannot be kept: " + error};
    }
}

Session::Token Session::ask(const std::stop_token& stop, const std::string& grant) const {
    const net::Result<net::WebClient::Answer> answer =
        web_.request(stop, hosts_.account + "/account/api/oauth/token",
                     {std::string{userAgent}, "Content-Type: application/x-www-form-urlencoded"},
                     {.maxBody = largestAnswer},
                     {.method = {},
                      .body = grant + "&token_type=eg1",
                      .user = std::string{clientId},
                      .password = std::string{clientSecret}});
    if (answer.stopped()) {
        throw Stopped{};
    }
    if (!answer) {
        throw std::runtime_error{"Epic did not answer (" + answer.error() + ")."};
    }
    const json document = json::parse(answer->body, nullptr, false);
    if (answer->status >= 400 && answer->status < 500 && document.is_object() &&
        document.contains("errorCode")) {
        const std::string why = textAt(document, "errorMessage");
        throw SignedOut{"Epic refused the sign-in" + (why.empty() ? "." : ": " + why)};
    }
    if (answer->status != 200 || !document.is_object()) {
        throw std::runtime_error{"Epic did not answer (HTTP " + std::to_string(answer->status) +
                                 ")."};
    }
    Token token{.access = textAt(document, "access_token"),
                .refresh = textAt(document, "refresh_token"),
                .name = textAt(document, "displayName"),
                .id = textAt(document, "account_id"),
                .until = now() + numberAt(document, "expires_in"),
                .refreshUntil = now() + numberAt(document, "refresh_expires")};
    if (token.access.empty() || token.refresh.empty()) {
        throw std::runtime_error{"Epic's answer has no sign-in in it."};
    }
    return token;
}

std::string Session::signIn(const std::stop_token& stop, const std::string& code) const {
    const Token token = ask(stop, "grant_type=authorization_code&code=" + net::percentEncode(code));
    keep(token);
    return token.name;
}

std::string Session::signInWithGameCode(const std::stop_token& stop,
                                        const std::string& code) const {
    const Token token =
        ask(stop, "grant_type=exchange_code&exchange_code=" + net::percentEncode(code));
    keep(token);
    return token.name;
}

std::string Session::signInAs(const std::stop_token& stop, const Other& other) const {
    if (!other.access.empty()) {
        return signInWithGameCode(stop, codeFor(stop, "Authorization: bearer " + other.access));
    }
    const Token token =
        ask(stop, "grant_type=refresh_token&refresh_token=" + net::percentEncode(other.refresh));
    keep(token);
    return token.name;
}

void Session::signOut(const std::stop_token& stop) const {
    const std::optional<Token> token = kept();
    std::error_code ec;
    std::filesystem::remove(file_, ec);
    if (ec) {
        throw std::runtime_error{"The Epic sign-in cannot be deleted: " + ec.message()};
    }
    if (token) {
        static_cast<void>(
            web_.request(stop, hosts_.account + "/account/api/oauth/sessions/kill/" + token->access,
                         {std::string{userAgent}, "Authorization: bearer " + token->access},
                         {.maxBody = largestAnswer},
                         {.method = "DELETE", .body = {}, .user = {}, .password = {}}));
    }
}

Session::Player Session::player() const {
    const std::optional<Token> token = kept();
    return token ? Player{.name = token->name, .id = token->id} : Player{};
}

std::string Session::gameCode(const std::stop_token& stop) const {
    return codeFor(stop, header(stop));
}

std::string Session::codeFor(const std::stop_token& stop, const std::string& header) const {
    const net::Result<net::WebClient::Answer> answer =
        web_.request(stop, hosts_.account + "/account/api/oauth/exchange",
                     {std::string{userAgent}, header}, {.maxBody = largestAnswer});
    if (answer.stopped()) {
        throw Stopped{};
    }
    const json document = answer ? json::parse(answer->body, nullptr, false) : json{};
    const std::string code = document.is_object() ? textAt(document, "code") : "";
    if (code.empty()) {
        throw std::runtime_error{
            "Epic gave no sign-in for the game (" +
            (answer ? "HTTP " + std::to_string(answer->status) : answer.error()) + ")."};
    }
    return code;
}

std::string Session::signedInAt(const std::stop_token& stop, const std::string& page) const {
    try {
        return hosts_.web + "/id/exchange?exchangeCode=" + net::percentEncode(gameCode(stop)) +
               "&redirectUrl=" + net::percentEncode(page);
    } catch (const SignedOut&) {
        throw;
    } catch (const std::runtime_error& error) {
        lucent::warn("epic", "the order's page opens signed out: {}", error.what());
        return page;
    }
}

std::string Session::header(const std::stop_token& stop) const {
    const auto usable = [](const std::optional<Token>& token) {
        return token && token->until > now() + margin;
    };
    std::optional<Token> token = kept();
    if (!token) {
        throw NotSignedIn{"Sign in to Epic to see your games."};
    }
    if (!usable(token)) {
        std::filesystem::path lockFile = file_;
        lockFile += ".lock";
        std::optional<fileio::InstanceLock> lock;
        for (lock.emplace(lockFile); !lock->held(); lock.emplace(lockFile)) {
            if (stop.stop_requested()) {
                throw Stopped{};
            }
            std::this_thread::sleep_for(lockLook);
        }
        // Another run may have renewed it, or signed out, meanwhile.
        token = kept();
        if (!token) {
            throw NotSignedIn{"Sign in to Epic to see your games."};
        }
        if (token->refreshUntil <= now()) {
            throw SignedOut{"Epic's sign-in ran out. Sign in again."};
        }
        if (!usable(token)) {
            token = ask(stop, "grant_type=refresh_token&refresh_token=" +
                                  net::percentEncode(token->refresh));
            keep(*token);
        }
    }
    return "Authorization: bearer " + token->access;
}

} // namespace opensu::epic
