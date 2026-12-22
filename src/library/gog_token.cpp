#include "gog_token.hpp"

#include <fstream>
#include <iterator>
#include <stdexcept>
#include <system_error>

#include <nlohmann/json.hpp>

#include "fileio/owner_only_write.hpp"

namespace opensu::library::gog {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

/// `document`'s text at `field`, empty when it has none.
std::string textAt(const json& document, const char* field) {
    const auto found = document.find(field);
    return found != document.end() && found->is_string() ? found->get<std::string>()
                                                         : std::string{};
}

} // namespace

std::string write(const Token& token) {
    return json{{"access_token", token.accessToken},
                {"refresh_token", token.refreshToken},
                {"user_id", token.userId},
                {"expires_at", token.expiresAt}}
        .dump();
}

std::optional<Token> readToken(std::string_view text) {
    const json document = json::parse(text, nullptr, false);
    if (!document.is_object() || !document.contains("expires_at") ||
        !document["expires_at"].is_number_integer()) {
        return std::nullopt;
    }
    Token token{.accessToken = textAt(document, "access_token"),
                .refreshToken = textAt(document, "refresh_token"),
                .userId = textAt(document, "user_id"),
                .expiresAt = document["expires_at"].get<std::int64_t>()};
    if (token.accessToken.empty() || token.refreshToken.empty()) {
        return std::nullopt;
    }
    return token;
}

TokenStore::TokenStore(fs::path file) : file_{std::move(file)} {
}

TokenStore TokenStore::under(const fs::path& dataDir) {
    return TokenStore{dataDir / "gog-token.json"};
}

std::optional<Token> TokenStore::load() const {
    std::error_code ec;
    if (!fs::exists(file_, ec)) {
        return std::nullopt;
    }
    std::ifstream in{file_};
    std::optional<Token> token = readToken(
        std::string{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}});
    if (!token) {
        throw std::runtime_error{"the saved GOG sign-in is not a token"};
    }
    return token;
}

void writeOwnerOnly(const fs::path& file, const std::string& bytes) {
    std::string error;
    if (!fileio::writeOwnerOnly(file, bytes, error)) {
        throw std::runtime_error{"cannot save the GOG sign-in: " + error};
    }
}

void TokenStore::save(const Token& token) const {
    writeOwnerOnly(file_, write(token));
}

} // namespace opensu::library::gog
