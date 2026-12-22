// gog_token — the GOG sign-in opensu keeps between runs.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace opensu::library::gog {

/// What GOG's token endpoint granted.
struct Token {
    std::string accessToken;
    std::string refreshToken;
    std::string userId;
    /// Unix time after which the access token is no longer accepted.
    std::int64_t expiresAt{0};
};

/// `token` as JSON, a secret.
[[nodiscard]] std::string write(const Token& token);
/// The token `text` holds; nothing when it is not one.
[[nodiscard]] std::optional<Token> readToken(std::string_view text);

/// Writes `bytes` to `file` readable by its owner only, replacing it atomically, in a directory
/// that is owner-only too. Throws when it cannot.
void writeOwnerOnly(const std::filesystem::path& file, const std::string& bytes);

/// The token as one JSON file, owner-only, replaced atomically so a reader never sees half of one.
class TokenStore {
  public:
    explicit TokenStore(std::filesystem::path file);

    /// The store in openSU's data directory, which sign-in and the library both open.
    [[nodiscard]] static TokenStore under(const std::filesystem::path& dataDir);

    /// The saved token; nothing when none was saved yet. Throws when the file is unreadable or
    /// not a token.
    [[nodiscard]] std::optional<Token> load() const;

    /// Replaces the saved token. Throws when it cannot be written.
    void save(const Token& token) const;

    [[nodiscard]] const std::filesystem::path& file() const noexcept {
        return file_;
    }

  private:
    std::filesystem::path file_;
};

} // namespace opensu::library::gog
